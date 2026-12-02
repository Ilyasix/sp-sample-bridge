#include "inputs.h"

enum { SCL=8, SDA=9 };

/* Release = input with external pull-up. The output latch always contains zero. */
static inline void drive(unsigned pin, unsigned release)
{
    uint32_t shift=2*pin;
    MODIFY_REG(GPIOB->MODER,3u<<shift,(!release)<<shift);
}

void wire_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef idle={.Pin=GPIO_PIN_8|GPIO_PIN_9,.Mode=GPIO_MODE_INPUT};
    HAL_GPIO_Init(GPIOB,&idle);
    HAL_GPIO_WritePin(GPIOB,idle.Pin,GPIO_PIN_RESET);
    SET_BIT(GPIOB->OTYPER,idle.Pin);
}

static void half(void)
{
    for (volatile unsigned n=0;n<12;n++) __NOP();
}

static int rise(void)
{
    drive(SCL,1);
    for (unsigned i=0;i<100;i++)
        if (GPIOB->IDR & GPIO_PIN_8) return 1;
    return 0;
}

static Result start(void)
{
    drive(SDA,1); half();
    if (!rise()) return BUS_TIMEOUT;
    half();
    if (!(GPIOB->IDR & GPIO_PIN_9)) return BUS_IO;
    drive(SDA,0); half(); drive(SCL,0);
    return BUS_OK;
}

static Result octet(uint8_t *data, int rx, int last)
{
    uint8_t value=0;
    for (int bit=7;bit>=-1;bit--) {
        int release=bit<0 ? (!rx || last) : (rx || ((*data>>bit)&1));
        drive(SDA,release); half();
        if (!rise()) return BUS_TIMEOUT;
        half();
        int level=!!(GPIOB->IDR & GPIO_PIN_9);
        drive(SCL,0);
        if (bit>=0) value=(value<<1)|level;
        else if (!rx && level) return BUS_NACK;
    }
    if (rx) *data=value;
    return BUS_OK;
}

Result board_i2c(uint8_t addr, uint8_t reg, uint8_t *buf, unsigned n, int write)
{
    uint8_t address=addr<<1;
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_9,GPIO_PIN_SET);
    Result r=start();
    if (!r) r=octet(&address,0,0);
    if (!r) r=octet(&reg,0,0);
    if (!r && !write) {
        r=start();
        address|=1;
        if (!r) r=octet(&address,0,0);
    }
    for (unsigned i=0;!r && i<n;i++) r=octet(&buf[i],!write,i+1==n);
    drive(SDA,0); half();
    if (!rise()) r=BUS_TIMEOUT;
    half(); drive(SDA,1); half();
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_9,GPIO_PIN_RESET);
    return r;
}

#include "os.h"
#include <stdarg.h>
#include <string.h>

extern uint32_t _estack;
#define FLOOR ((uintptr_t)&_estack-1536)
void paint(void)
{
    uintptr_t end=__get_MSP()-64;
    for (uintptr_t p=FLOOR;p<end;p+=4) *(volatile uint32_t *)p=0xb17db17d;
}
unsigned depth(void)
{
    uintptr_t p=FLOOR;
    while(p<(uintptr_t)&_estack && *(volatile uint32_t *)p==0xb17db17d) p+=4;
    return (uintptr_t)&_estack-p;
}

uint32_t micros(void)
{
    uint32_t a,b,val;
    do {
        a=HAL_GetTick(); val=SysTick->VAL; b=HAL_GetTick();
    } while(a!=b);
    return a*1000u+(SysTick->LOAD-val)/48u;
}

static volatile uint8_t head,tail,rx[256];
static volatile uint32_t ends[256];
volatile unsigned ore,overflow,rxpeak,txerr;
static volatile unsigned lost;
void serial_init(void)
{
    GPIO_InitTypeDef probe={.Pin=GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_10|GPIO_PIN_11,
                            .Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOB,&probe);
    USART2->CR1 |= USART_CR1_RXNEIE_RXFNEIE;
    HAL_NVIC_SetPriority(USART2_IRQn,2,0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}
void USART2_IRQHandler(void)
{
    if(USART2->ISR & USART_ISR_ORE) {
        USART2->ICR=USART_ICR_ORECF;
        ore++;lost++;
    }
    while(USART2->ISR & USART_ISR_RXNE_RXFNE) {
        uint8_t b=USART2->RDR;
        uint8_t h=head;
        if((uint8_t)(h+1)==tail){overflow++;lost++;continue;}
        rx[h]=b;
        if(b=='\n') ends[h]=micros();
        head=h+1;
        if(b=='\n' && DIAG)wake_receiver();
        unsigned used=(uint8_t)(head-tail);
        if(used>rxpeak)rxpeak=used;
    }
}
int serial_line(char *line,uint32_t *received)
{
    static unsigned n,discard,seen;
    static char pending[34];
    unsigned budget=64;
    while(tail!=head && budget--){
        uint8_t i=tail,c=rx[i];
        if(seen!=lost){seen=lost;discard=1;n=0;tail=head;return 0;}
        if(c=='\n')*received=ends[i];
        tail=i+1;
        if(c=='\r')continue;
        if(c=='\n'){
            if(discard){discard=n=0;continue;}
            if(!n)continue;
            memcpy(line,pending,n);line[n]=0;n=0;
            return 1;
        }
        if(n<sizeof pending-1 && c>=32 && c<127)pending[n++]=c;
        else discard=1;
    }
    return 0;
}

static void putc_uart(char c)
{
    uint32_t start=HAL_GetTick();
    while(!(USART2->ISR&USART_ISR_TXE_TXFNF)){
        if(HAL_GetTick()-start>3 && !(USART2->ISR&USART_ISR_TXE_TXFNF)){txerr++;return;}
    }
    USART2->TDR=(uint8_t)c;
}
void send_line(const char *format,...)
{
    lock_tx();
    va_list ap;
    va_start(ap,format);
    for(;*format;format++){
        if(*format!='%'){putc_uart(*format);continue;}
        char type=*++format;
        if(type=='s'){
            const char *str=va_arg(ap,const char *);
            while(*str)putc_uart(*str++);
        }else{
            uint32_t x;
            if(type=='d'){
                int v=va_arg(ap,int);
                if(v<0)putc_uart('-');
                x=v<0?0u-(uint32_t)v:(uint32_t)v;
            }else x=va_arg(ap,unsigned);
            char digits[10];
            unsigned i=0;
            do{digits[i++]='0'+x%10;x/=10;}while(x);
            while(i)putc_uart(digits[--i]);
        }
    }
    va_end(ap);putc_uart('\r');putc_uart('\n');unlock_tx();
}

const Snapshot *const storage=(const Snapshot *)0x08007800u;
int save_snapshot(const Snapshot *s)
{
    int index=unused(storage);
    if(index<0)return -1;
    uint32_t base=(uint32_t)(storage+index);
    if(HAL_FLASH_Unlock()!=HAL_OK)return -2;
    int ok=1;
    for(unsigned i=0;i<sizeof *s;i+=8){
        uint64_t value;
        memcpy(&value,(const uint8_t*)s+i,8);
        if(HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD,base+i,value)!=HAL_OK){
            ok=0;break;
        }
    }
    HAL_FLASH_Lock();
    return ok && valid(storage+index) && !memcmp(storage+index,s,sizeof *s)?index:-3;
}
int serial_pending(void){return tail!=head;}

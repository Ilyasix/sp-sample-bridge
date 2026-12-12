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


/* Only Bridge publishes complete lines. TXE consumes the published prefix.
   The ISR is the sole writer of tail and never changes head. */
#define MASK 2047u
static uint8_t tx[MASK+1];
static volatile unsigned head,tail;
static unsigned cursor,failed,direct;
volatile unsigned ore,overflow,rxpeak,txerr;
unsigned backlog(void){return (head-tail)&MASK;}
void emergency(void){__disable_irq();USART2->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;direct=1;}
void serial_init(void)
{
    GPIO_InitTypeDef probe={.Pin=GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_10|GPIO_PIN_11,
                            .Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOB,&probe);
    USART2->CR1 |= USART_CR1_RXNEIE_RXFNEIE;
    HAL_NVIC_SetPriority(USART2_IRQn,2,0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}

/* Hardware FIFO extension. Only IRQ2 publishes a slot; only SysTick
   retires it. No kernel call can interrupt a tick-driven QP operation. */
typedef struct {unsigned end,n; char line[34];} Received;
static Received fifo[16];
static volatile unsigned producer,consumer;
void receive_tick(BaseType_t *w)
{
    for(unsigned budget=2;consumer!=producer && budget;budget--){
        Received const *r=fifo+consumer;
        Message *m;
        Q_NEW_X_FROM_ISR(m,Message,2,LINE);
        if(m){
            m->stamp=r->end;memcpy(m->text,r->line,r->n+1);
            if(!QACTIVE_POST_X_FROM_ISR(bridge,&m->super,3,w,NULL))overflow+=r->n+1;
        }else overflow+=r->n+1;
        consumer=(consumer+1)&15;
    }
}
void USART2_IRQHandler(void)
{
    static unsigned n,discard;
    uint32_t flags=USART2->ISR;
    if(flags&USART_ISR_ORE){USART2->ICR=USART_ICR_ORECF;ore++;discard=1;}
    if(flags&USART_ISR_RXNE_RXFNE){
        uint8_t c=USART2->RDR;
        Received *r=fifo+producer;
        if(c=='\n'){
            unsigned next=(producer+1)&15;
            if(!discard && n && next!=consumer){
                r->end=micros();r->line[n]=0;r->n=n;__DMB();producer=next;
            }else if(discard || n)overflow+=n+1;
            n=discard=0;
        }else if(c!='\r'){
            if(c>=32 && c<127 && n<sizeof r->line-1)r->line[n++]=c;
            else{discard=1;overflow++;}
            if(n>rxpeak)rxpeak=n;
        }
    }
    if(flags&USART_ISR_TXE_TXFNF){
        if(head!=tail){USART2->TDR=tx[tail];tail=(tail+1)&MASK;}
        else USART2->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;
    }

}
static void putc_uart(char c){
    if(direct){
        /* Only the fatal error hooks execute with IRQs disabled. */
        for(unsigned i=0;i<20000;i++){
            if(USART2->ISR&USART_ISR_TXE_TXFNF){USART2->TDR=(uint8_t)c;return;}
        }
        return;
    }
    unsigned next=(cursor+1)&MASK;
    if(next==tail){failed=1;return;}
    tx[cursor]=c;cursor=next;
}
void send_line(const char *format,...)
{
    cursor=head;failed=0;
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
    va_end(ap);putc_uart('\r');putc_uart('\n');
    if(direct)return;
    if(failed){txerr++;return;}
    __DMB();head=cursor;
    USART2->CR1 |= USART_CR1_TXEIE_TXFNFIE;
}

const Snapshot *const storage=(const Snapshot *)0x08007800u;
/* One doubleword per service event. Cancellation leaves the CRC unwritten. */
int block_write(const Snapshot *s,int pos,unsigned i)
{
    if(pos<0)return -1;
    if(i==0 && (FLASH->CR&FLASH_CR_LOCK) && HAL_FLASH_Unlock()!=HAL_OK)return -2;
    if(FLASH->SR & FLASH_SR_BSY1)return 0;
    CLEAR_BIT(FLASH->CR,FLASH_CR_PG);
    if(FLASH->SR & FLASH_FLAG_SR_ERROR){
        __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_SR_ERROR);
        HAL_FLASH_Lock(); return -3;
    }
    if(i==8){
        HAL_FLASH_Lock();
        return valid(storage+pos) && !memcmp(storage+pos,s,sizeof *s)?2:-3;
    }
    uint32_t words[2];
    memcpy(words,(const uint8_t*)s+8*i,8);
    volatile uint32_t *at=(volatile uint32_t *)(storage+pos)+2*i;
    SET_BIT(FLASH->CR,FLASH_CR_PG);
    at[0]=words[0];__ISB();at[1]=words[1];
    return 1;
}

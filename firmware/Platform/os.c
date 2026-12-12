#include "os.h"
static unsigned switches,peaks[3];
static Span contention;
volatile unsigned tick_on;
Span tick_time,irq_wake,switch_time;
void account(Span *s,unsigned dt)
{
    if(!s->n || dt<s->min)s->min=dt;
    if(dt>s->max)s->max=dt;
    s->n++;
    s->sum+=dt;
}
static volatile unsigned leaving;
void outgoing(void){leaving=micros();}
void switched(void *task)
{
    if(leaving)account(&switch_time,micros()-leaving);
    switches++;
    unsigned bits=task==bridge->thread?1:task==key->thread?2:task==archive->thread?4:0;
    GPIOB->BSRR=(bits<<12)|((7u^bits)<<28);
}
void trace_init(void){
    GPIO_InitTypeDef pins={.Pin=GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14,.Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOB,&pins);
}
void peak_rx(void const *q,unsigned used){
    unsigned i=q==bridge->eQueue?0:q==key->eQueue?1:2;
    if(used>peaks[i])peaks[i]=used;
}
void observe_row(unsigned t){account(&contention,micros()-t);}
void observe_irq(unsigned t){account(&irq_wake,micros()-t);}
void QF_onStartup(void){__disable_irq();tick_on=1;}
void QF_onCleanup(void){}
Q_NORETURN Q_onError(char const * const mod,int_t const id){
    emergency();send_line("ASSERT %s %u",mod,id);NVIC_SystemReset();
}
void receive_tick(BaseType_t *w);
void vApplicationTickHook(void){
    BaseType_t w=pdFALSE;
    QTIMEEVT_TICK_FROM_ISR(0,&w,NULL);
    receive_tick(&w);
    portYIELD_FROM_ISR(w);
}
/* On the simulator IRQ entry can be observed with PRIMASK=1.
   A switch inside a queue operation would expose a partial update.
   On ARM the pending interrupts are already held by the CPU. */
static volatile unsigned deferred,maskedTicks;
static unsigned yields,latched;
void __real_vPortExitCritical(void);
void __real_vPortYield(void);
void __wrap_vPortYield(void){
    if(!__get_IPSR() && __get_PRIMASK()){
        deferred=1;
        yields++;
    }else __real_vPortYield();
}
void __wrap_vPortExitCritical(void){
    __real_vPortExitCritical();
    if(deferred && !__get_PRIMASK()){
        deferred=0;
        __real_vPortYield();
    }
}
void kernel_tick(void);
void SysTick_Handler(void)
{
    HAL_IncTick();
    if(!tick_on)return;
    for(unsigned i=1;i<1000/HZ;i++)HAL_IncTick();
    if(__get_PRIMASK()){
        maskedTicks++;latched++;
        return;
    }
    unsigned start=micros();
    PROBE(11,1);
    unsigned due=maskedTicks+1;
    maskedTicks=0;
    for(unsigned i=0;i<due;i++)kernel_tick();
    PROBE(11,0);
    account(&tick_time,micros()-start);
}
void panic(unsigned line)
{
    __disable_irq();
    emergency();
    send_line("ASSERT %u",line);
    for(;;){}
}
void vApplicationStackOverflowHook(TaskHandle_t task,char *name)
{
    (void)task;
    emergency();
    send_line("OVERFLOW %s",name);
    for(;;){}
}
static void report(const char *name,Span s)
{
    send_line("RT %s %u %u %u %u %u",name,s.n,s.min,s.n?(unsigned)(s.sum/s.n):0,s.max,(unsigned)s.sum);
}
void os_report(void)
{
    static TaskStatus_t state[6];
    uint32_t total;
    UBaseType_t n=uxTaskGetSystemState(state,6,&total);
    unsigned count=switches;
    Span before=tick_time;
    send_line("TASKS %u %u %u %u",HZ,total,count,n);
    for(unsigned i=0;i<n;i++){
        TaskStatus_t *s=&state[i];
        send_line("TASK %s %u %u %u",s->pcTaskName,s->uxCurrentPriority,
                  s->ulRunTimeCounter,(unsigned)s->eCurrentState);
        send_line("STACK %s %u",s->pcTaskName,(unsigned)s->usStackHighWaterMark*4);
    }
    send_line("QSTAT %u %u %u %u %u",peaks[0],peaks[1],peaks[2],
              (unsigned)QF_getPoolMin(1),(unsigned)QF_getPoolFree(1));
    send_line("TRACE GUARD %u %u",yields,latched);
    report("tick",before);report("mutex",(Span){0});report("owner",contention);
    report("irq",irq_wake);report("switch",switch_time);
}

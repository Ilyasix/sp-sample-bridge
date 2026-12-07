#include "os.h"

TaskHandle_t receiver;
QueueHandle_t requests;
volatile unsigned tick_on;
static SemaphoreHandle_t uart;
static StaticSemaphore_t uart_storage;
static StaticQueue_t mailbox;
static uint8_t data[4];
static StaticTask_t tasks[3];
static StackType_t stacks[384+160+240];
static unsigned switches;
static Span contention;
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
    unsigned bits=task==tasks?1:task==tasks+1?2:task==tasks+2?4:0;
    GPIOB->BSRR=(bits<<12)|((7u^bits)<<28);
}
void vApplicationTickHook(void){}
void kernel_tick(void);
void SysTick_Handler(void)
{
    HAL_IncTick();
    if(!tick_on)return;
#if HZ==500
    HAL_IncTick();
#endif
    unsigned start=micros();
    PROBE(11,1);
    kernel_tick();
    PROBE(11,0);
    account(&tick_time,micros()-start);
}
void panic(unsigned line)
{
    __disable_irq();
    uart=NULL;
    send_line("ASSERT %u",line);
    for(;;){}
}
void vApplicationStackOverflowHook(TaskHandle_t task,char *name)
{
    (void)task;
    uart=NULL;
    send_line("OVERFLOW %s",name);
    for(;;){}
}
void lock_tx(void)
{
    if(!uart || !tick_on)return;
    unsigned t=micros();
    while(!xSemaphoreTake(uart,0)){
        configASSERT(micros()-t<100000);
        vTaskDelay(1);
    }
    account(&contention,micros()-t);
}
void unlock_tx(void)
{
    if(uart && tick_on)configASSERT(xSemaphoreGive(uart)==pdPASS);
}
void wake_receiver(void)
{
    if(!receiver || !tick_on)return;
    BaseType_t wake=pdFALSE;
    vTaskNotifyGiveFromISR(receiver,&wake);
    portYIELD_FROM_ISR(wake);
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
    report("tick",before);report("mutex",contention);
    report("irq",irq_wake);report("switch",switch_time);
}
void os_start(void (*service)(void*),void (*keys)(void*),void (*dump)(void*))
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef pins={.Pin=GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14,.Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOB,&pins);
    uart=xSemaphoreCreateMutexStatic(&uart_storage);
    requests=xQueueCreateStatic(4,1,data,&mailbox);
    configASSERT(uart && requests);
    receiver=xTaskCreateStatic(service,"bridge",384,NULL,2,stacks,tasks);
    configASSERT(receiver);
    configASSERT(xTaskCreateStatic(keys,"key",160,NULL,3,stacks+384,tasks+1));
    configASSERT(xTaskCreateStatic(dump,"archive",240,NULL,1,stacks+544,tasks+2));
    __disable_irq();
    tick_on=1;
    vTaskStartScheduler();
    panic(__LINE__);
}

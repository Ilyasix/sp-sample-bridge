/* Isolated FreeRTOS stress builds, excluded from the normal product. */
#include "os.h"

#if DIAG==6
static void unreachable(void *arg){(void)arg;for(;;){}}
void vApplicationMallocFailedHook(void)
{
    send_line("ALLOC_FAIL %u %u",configTOTAL_HEAP_SIZE,(unsigned)xPortGetFreeHeapSize());
}
void diagnostic(void)
{
    serial_init();
    TaskHandle_t h=NULL;
    BaseType_t rc=xTaskCreate(unreachable,"OOM",512,NULL,1,&h);
    send_line("DONE %d %u",(int)rc,(unsigned)(h!=NULL));
    for(;;){}
}
#else
static StaticTask_t ctl[3];
static StackType_t stack[3][384];

#if DIAG==2 || DIAG==3
__attribute__((noinline)) static void deep(void)
{
    volatile unsigned char payload[320];
    for(unsigned i=0;i<sizeof payload;i++)payload[i]=0x31;
    vTaskDelay(4);
    send_line("RESUMED %u",(unsigned)payload[10]);
}
static void small(void *arg)
{
    (void)arg;
    send_line("SMALL %u %u",DIAG,256u);
    deep();
    unsigned dirty=0;
    for(unsigned i=0;i<320;i++)dirty+=stack[0][i]!=0xeeeeeeee;
    send_line("DONE %u",dirty*4);
    for(;;)vTaskDelay(1000);
}
#elif DIAG==4
static void rx(void *arg)
{
    (void)arg;
    for(unsigned i=0;i<40;i++){
        char line[34];uint32_t stamp;
        send_line("READY %u",i);
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        unsigned end=micros();
        if(serial_line(line,&stamp))send_line("WAKE %u %u",i,end-stamp);
        else send_line("BAD_RX");
    }
    send_line("DONE");
    for(;;)vTaskDelay(1000);
}
#else
static StaticSemaphore_t locks[2];
static SemaphoreHandle_t lock[2];
static TaskHandle_t medium,high;
static volatile unsigned announced,ack,delay_us,woken,complete;
static uint8_t events[4];
static StaticQueue_t event_ctrl;
static QueueHandle_t q;
static TaskStatus_t sys[5];

static void middle(void *arg)
{
    (void)arg;
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        unsigned t=micros();
        while(micros()-t<15000)__NOP();
        complete++;
    }
}
static void urgent(void *arg)
{
    (void)arg;
    for(unsigned i=0;i<60;i++){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        unsigned t=micros();
        woken=t-announced;
        xTaskNotifyGive(medium);
        configASSERT(xSemaphoreTake(lock[i/30],pdMS_TO_TICKS(100))==pdTRUE);
        delay_us=micros()-t;
        xSemaphoreGive(lock[i/30]);
        ack++;
    }
    for(unsigned i=0;i<30;i++){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        unsigned t=micros();
        while(micros()-t<30000)__NOP();
    }
    for(unsigned i=0;i<30;i++){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        unsigned ok=0,drops=0;
        for(uint8_t j=0;j<32;j++){
            if(xQueueSend(q,&j,0)==pdTRUE)ok++;else drops++;
        }
        send_line("QUEUE %u %u %u",i,ok,drops);
    }
    vTaskSuspend(NULL);
}
static unsigned idle_runtime(void)
{
    uint32_t total;
    unsigned n=uxTaskGetSystemState(sys,5,&total);
    for(unsigned i=0;i<n;i++)if(sys[i].uxCurrentPriority==0)return sys[i].ulRunTimeCounter;
    return 0;
}
static void owner(void *arg)
{
    (void)arg;
    for(unsigned i=0;i<60;i++){
        SemaphoreHandle_t s=lock[i/30];
        configASSERT(xSemaphoreTake(s,0)==pdPASS);
        PROBE(2,1);
        announced=micros();
        xTaskNotifyGive(high);
        send_line("ROW 0 0 4294967295 4294967295 4294967295");
        send_line("ROW 1 0 4294967295 4294967295 4294967295");
        xSemaphoreGive(s);
        PROBE(2,0);
        configASSERT(ack==i+1 && complete==i+1);
        send_line("PI %u %u %u",i,woken,delay_us);
        vTaskDelay(3);
    }
    for(unsigned i=0;i<30;i++){
        unsigned idle0=idle_runtime();
        unsigned t=micros();
        xTaskNotifyGive(high);
        unsigned stall=micros()-t;
        unsigned idle1=idle_runtime();
        vTaskDelay(10);
        unsigned idle2=idle_runtime();
        send_line("STARVE %u %u %u %u",i,stall,idle1-idle0,idle2-idle1);
    }
    for(unsigned i=0;i<30;i++){
        xTaskNotifyGive(high);
        unsigned count=0;
        uint8_t b;
        while(xQueueReceive(q,&b,0)==pdTRUE){configASSERT(b==count);count++;}
        configASSERT(count==4);
    }
    os_report();
    send_line("DONE");
    for(;;)vTaskDelay(1000);
}
#endif
void diagnostic(void)
{
    serial_init();
#if DIAG==2 || DIAG==3
    /* Guarded backing area makes out-of-bounds use measurable. */
    for(unsigned i=0;i<320;i++)stack[0][i]=0xeeeeeeee;
    xTaskCreateStatic(small,"small",64,NULL,1,stack[0]+320,ctl);
#elif DIAG==4
    receiver=xTaskCreateStatic(rx,"response",384,NULL,1,stack[0],ctl);
#else
    q=xQueueCreateStatic(4,1,events,&event_ctrl);
    lock[0]=xSemaphoreCreateMutexStatic(&locks[0]);
    lock[1]=xSemaphoreCreateBinaryStatic(&locks[1]);
    xSemaphoreGive(lock[1]);
    high=xTaskCreateStatic(urgent,"urgent",384,NULL,3,stack[0],ctl);
    medium=xTaskCreateStatic(middle,"middle",384,NULL,2,stack[1],ctl+1);
    xTaskCreateStatic(owner,"owner",384,NULL,1,stack[2],ctl+2);
#endif
    __disable_irq();
    tick_on=1;
    vTaskStartScheduler();
    panic(10000);
}
#endif

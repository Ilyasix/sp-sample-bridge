#pragma once
#include <stdint.h>
#define configCPU_CLOCK_HZ 48000000UL
#define configTICK_RATE_HZ HZ
#define configUSE_PREEMPTION 1
#define configUSE_TIME_SLICING 1
#define configENABLE_MPU 0
#define configTICK_TYPE_WIDTH_IN_BITS TICK_TYPE_WIDTH_32_BITS
#define configMAX_PRIORITIES 7
#define configMINIMAL_STACK_SIZE 128
#define configMAX_TASK_NAME_LEN 10
#define configSUPPORT_STATIC_ALLOCATION 1
#define configKERNEL_PROVIDED_STATIC_MEMORY 1
#define configSUPPORT_DYNAMIC_ALLOCATION 0
#define configTOTAL_HEAP_SIZE 256
#define configUSE_MALLOC_FAILED_HOOK 0
#define configCHECK_FOR_STACK_OVERFLOW 2
#define configUSE_MUTEXES 1
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 1
#define configUSE_TRACE_FACILITY 1
#define configGENERATE_RUN_TIME_STATS 1
#define configUSE_TIMERS 0
#define configTIMER_TASK_STACK_DEPTH configMINIMAL_STACK_SIZE
#define INCLUDE_vTaskSuspend 1
#define INCLUDE_xTaskDelayUntil 1
#define INCLUDE_vTaskDelay 1
#define INCLUDE_xTaskGetSchedulerState 1
#define INCLUDE_uxTaskGetStackHighWaterMark 1
uint32_t micros(void);
void panic(unsigned line);
void switched(void *task);
void outgoing(void);
#define configASSERT(x) do{if(!(x))panic(__LINE__);}while(0)
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() ((void)0)
#define portGET_RUN_TIME_COUNTER_VALUE() micros()
#define traceTASK_SWITCHED_IN() switched(pxCurrentTCB)
#define traceTASK_SWITCHED_OUT() outgoing()

void peak_rx(void const *q,unsigned used);
#define traceQUEUE_RECEIVE(q) peak_rx(q,(q)->uxMessagesWaiting)

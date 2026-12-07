#pragma once
#include "bench.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
typedef struct {unsigned n,min,max; uint64_t sum;} Span;
void account(Span *s,unsigned dt);
void os_report(void);
void lock_tx(void);
void unlock_tx(void);
void wake_receiver(void);
void os_start(void (*service)(void*),void (*keys)(void*),void (*dump)(void*));
extern TaskHandle_t receiver;
extern QueueHandle_t requests;
extern volatile unsigned tick_on;
extern Span tick_time,irq_wake,switch_time;
void diagnostic(void);

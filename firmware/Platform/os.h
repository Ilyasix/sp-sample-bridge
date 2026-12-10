#pragma once
#include "actors.h"
typedef struct {unsigned n,min,max; uint64_t sum;} Span;
void account(Span *s,unsigned dt);
extern Span tick_time,irq_wake,switch_time;
extern volatile unsigned tick_on;
void emergency(void);

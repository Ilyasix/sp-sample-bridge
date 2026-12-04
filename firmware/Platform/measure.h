#pragma once
#include "bench.h"
enum Job {KEY,RATE,SAMPLE,RETRY,COMMAND,STORE,HEART,LOOP,JOB_COUNT};
typedef struct {
    unsigned n,lo,hi,prev,due,miss,gap,period;
    int jmin,jmax;
    uint64_t sum;
} Metric;
extern Metric stats[JOB_COUNT];
void elapsed(enum Job j,unsigned start);
int due(enum Job j,unsigned period);
void metrics(void);

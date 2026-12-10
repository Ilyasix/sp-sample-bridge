#pragma once
#include "qpc.h"
#include "measure.h"

enum Signals {
    SCAN=Q_USER_SIG, EDGE, SERVICE, LINE, DUMP, ROW_REQ, ROW_OK,
    ROW_FAIL, NEXT, ABORT, DONE, TEST, DELAYED
};
typedef struct {
    QEvt super;
    unsigned stamp;
    union {char text[34]; struct {unsigned id,index;} row;};
} Message;
#define MS(t) (((t)*HZ+999)/1000)
extern QActive *const bridge,*const archive,*const key;
void actors(void);
void observe_row(unsigned t);
void observe_irq(unsigned t);
void os_report(void);
unsigned backlog(void);
void convert_start(void);
unsigned convert_read(void);
int block_write(const Snapshot *s,int pos,unsigned i);
void trace_init(void);

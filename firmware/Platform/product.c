#include "actors.h"
static QEvtPtr inbox[16],keys[5],rows[5];
static StackType_t protocol[352],input[176],journal[184];
static QF_MPOOL_EL(Message) messages[14];

static void start(QActive *ao,char const *name,unsigned priority,QEvtPtr *q,
                  unsigned len,StackType_t *stack,unsigned size){
    QActive_setAttr(ao,TASK_NAME_ATTR,name);
    QActive_start(ao,priority,q,len,stack,size,NULL);
}
void product(void)
{
    unsigned adc=inputs_init();
    serial_init();trace_init();
    QF_init();
    QF_poolInit(messages,sizeof messages,sizeof messages[0]);
    actors();
    start(archive,"Archive",1,rows,Q_DIM(rows),journal,sizeof journal);
    start(bridge,"Bridge",2,inbox,Q_DIM(inbox),protocol,sizeof protocol);
    start(key,"Key",3,keys,Q_DIM(keys),input,sizeof input);
    int last=latest(storage);
    send_line("BOOT %s %u %u %u %u %d",BUILD_ID,micros(),adc,
              last<0?0:storage[last].generation,last<0?0:storage[last].counts.seq,unused(storage));
    QF_run();
}

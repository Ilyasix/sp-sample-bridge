/* Deliberate violations for individual images. Never linked to the product. */
#include "os.h"
#include "semphr.h"
enum { GO=Q_USER_SIG+30, WORK, ANSWER, TRIGGER, STOP, ONE, LATE, BURST, STARVE, FREE };
typedef struct {QActive super; QTimeEvt timer;} Node;
static Node low,middle,high,owner;
QActive *const archive=&low.super,*const key=&high.super,*const bridge=&owner.super;
static StackType_t stacks[4][260];
static QEvtPtr q[4][12];
static QF_MPOOL_EL(Message) pool[DIAG==13||DIAG==14?1:8];
static const QEvt events[]={
    QEVT_INITIALIZER(GO),QEVT_INITIALIZER(WORK),QEVT_INITIALIZER(ANSWER),
    QEVT_INITIALIZER(TRIGGER),QEVT_INITIALIZER(STOP),QEVT_INITIALIZER(ONE),
    QEVT_INITIALIZER(LATE),QEVT_INITIALIZER(BURST),QEVT_INITIALIZER(STARVE),
    QEVT_INITIALIZER(FREE)
};
static void post(Node *to,unsigned sig){QACTIVE_POST(&to->super,&events[sig-GO],NULL);}
static void spend(unsigned us){
    unsigned start=micros();
    while(micros()-start<us)__NOP();
}
static unsigned iteration,t0,missed,highest,waiting,awaited;
extern unsigned diag_peak;
static unsigned delay(unsigned from,unsigned period){
    int error=(int)(micros()-from)-(int)period;
    return error<0?0:(unsigned)error;
}
static StaticSemaphore_t control;
static SemaphoreHandle_t lock;
static unsigned lost,received;
void burst(BaseType_t *w){
    static unsigned count;
    if(++count!=350)return;
    if(DIAG==11 || DIAG==12){
        for(int i=0;i<50;i++){
            if(DIAG==11)QACTIVE_POST_FROM_ISR(archive,&events[BURST-GO],w,NULL);
            else if(!QACTIVE_POST_X_FROM_ISR(archive,&events[BURST-GO],1,w,NULL))lost++;
        }
    }else if(DIAG==14){
        for(int i=0;i<50;i++){
            Message *m;
            Q_NEW_X_FROM_ISR(m,Message,0,BURST);
            if(m)QACTIVE_POST_FROM_ISR(archive,&m->super,w,NULL);
            else lost++;
        }
    }
}
static void row(unsigned i){
    send_line("ROW %u 0 4294967295 4294967295 4294967295",i);
}
static void next(Node *me){
    if(++iteration==30){
        os_report();send_line("DONE %u",iteration);
    }else QTimeEvt_armX(&me->timer,50,0);
}
static unsigned idle_us(void){
    static TaskStatus_t state[5];uint32_t total;
    unsigned n=uxTaskGetSystemState(state,5,&total);
    for(unsigned i=0;i<n;i++)if(!state[i].uxCurrentPriority)return state[i].ulRunTimeCounter;
    return 0;
}
__attribute__((noinline)) static void deep(void){
    volatile unsigned char data[320];
    for(unsigned i=0;i<sizeof data;i++)data[i]=0x31;
    vTaskDelay(4);
    send_line("RESUMED %u",(unsigned)data[10]);
}
static unsigned cycle,free_before,free_after,alarmAt,stopAt,stopped,began;
static unsigned active,late,prior,accepted;
static Snapshot data;
static unsigned word,last,finish;
static int pos;
static void save_step(void){
    if(HAL_GetTick()-last<5)return;
    last=HAL_GetTick();
    int rc=block_write(&data,pos,word);
    if(rc==1)word++;
    if(rc==2 || rc<0){active=0;finish=micros()-began;}
}
static void batch(Node *me,unsigned size){
    if(++iteration==size){os_report();send_line("DONE");}
    else QTimeEvt_armX(&me->timer,30,0);
}
static QState probe(Node *me,QEvt const *e){
    unsigned sig=e->sig;
    if(sig<Q_USER_SIG)return Q_SUPER(&QHsm_top);
    if(sig==BURST){
        if(++received+lost==50){
            send_line("BURST %u %u %u",received,lost,(unsigned)QF_getPoolMin(1));
            send_line("DONE");
        }
        return Q_HANDLED();
    }
    if(DIAG==10)deep();
    if(DIAG==13){
        Message *m=Q_NEW(Message,ROW_REQ);
        post(&middle,WORK);
        (void)Q_NEW(Message,ROW_REQ);
        QF_gc(&m->super);
    }
    if(DIAG==15){
        if(sig==GO){
            free_before=idle_us();cycle=micros();received=0;
            post(&high,STARVE);
        }else if(sig==STARVE){
            received++;
            if(micros()-cycle<30000)post(&high,STARVE);
            else post(&low,FREE);
        }else if(sig==FREE){
            free_after=idle_us();
            send_line("STARVE %u %u %u %u",iteration,received,micros()-cycle,free_after-free_before);
            next(me);
        }
    }
    if(DIAG==16){
        /* The middle actor competes with a low-priority two-row transfer.
           The sensor is released immediately after the resource is claimed. */
        if(sig==GO){
            diag_peak=0;highest=missed=0;
            PROBE(2,1);
            if(iteration<30){
                configASSERT(xSemaphoreTake(lock,0)==pdPASS);
                post(&high,TRIGGER);
                row(0);row(1);
                while(backlog())__NOP();
                xSemaphoreGive(lock);
            }else{
                post(&owner,WORK);post(&high,TRIGGER);
            }
            PROBE(2,0);
            send_line("PI %u %u %u %u %u",iteration,waiting,highest,missed,awaited);
            if(++iteration==60){os_report();send_line("DONE");}
            else QTimeEvt_armX(&me->timer,30,0);
        }else if(sig==TRIGGER && me==&high){
            t0=micros();
            QTimeEvt_armX(&high.timer,5,0);
            post(&middle,WORK);
            if(iteration<30){
                configASSERT(xSemaphoreTake(lock,100)==pdPASS);
                waiting=micros()-t0;
                xSemaphoreGive(lock);
            }else post(&owner,TRIGGER);
        }else if(sig==WORK){
            if(me==&middle)spend(15000);
            else{row(0);row(1);}
        }else if(sig==TRIGGER && me==&owner){
            post(&high,ANSWER);
        }else if(sig==ONE){
            highest=delay(t0,5000);
            missed=highest/5000;awaited=diag_peak;
        }else if(sig==ANSWER){
            waiting=micros()-t0;
        }
    }
    if(DIAG==17){
        if(sig==GO){
            diag_peak=0;began=micros();active=1;
            QTimeEvt_armX(&high.timer,3,0);
            if(iteration<30){
                data=checkpoint(&(Totals){0},0,iteration+1,HAL_GetTick());
                word=0;last=HAL_GetTick();pos=unused(storage);
                if(iteration<15)QTimeEvt_armX(&middle.timer,5,0);
                else while(active){save_step();vTaskDelay(1);}
            }else{
                if(iteration>=45)vTaskDelay(5);
                finish=micros()-began;active=0;
            }
        }else if(sig==ONE){
            alarmAt=micros();post(&low,TRIGGER);
        }else if(sig==TRIGGER){
            waiting=micros()-alarmAt;
            if(!active)post(&low,ANSWER);
        }else if(sig==WORK){
            post(&low,FREE);
        }else if(sig==FREE){
            save_step();
            if(active)QTimeEvt_armX(&middle.timer,5,0);
            else post(&low,ANSWER);
        }else if(sig==ANSWER){
            send_line("BLOCK %u %u %u %u %u",iteration,finish,waiting,diag_peak,word);
            batch(&low,60);
        }
    }
    if(DIAG==18){
        if(sig==GO){
            active=1;began=micros();QTimeEvt_armX(&high.timer,8,0);
            if(iteration<30)post(&low,WORK);
            else spend(iteration<60?32000:30000);
        }else if(sig==WORK && active){
            spend(1000);post(&low,WORK);
        }else if(sig==ONE){
            stopAt=micros();post(&low,STOP);
        }else if(sig==STOP){
            active=0;stopped=micros();
            send_line("RTC %u %u %u",iteration,stopAt-began,stopped-stopAt);
            batch(&low,90);
        }
    }
    if(DIAG==19){
        if(sig==GO){
            active=1;prior=iteration*2+1;began=micros();
            QTimeEvt_armX(&high.timer,5,0);
            QTimeEvt_armX(&middle.timer,12,0);
        }else if(sig==ONE){
            post(&low,STOP);
        }else if(sig==STOP){
            active=0;stopAt=micros();
        }else if(sig==WORK)post(&low,LATE);
        else if(sig==LATE){
            if(!active)late++;
            active=iteration*2+2;
            post(&low,ANSWER);
        }else if(sig==ANSWER){
            if(prior!=active)late++;
            else accepted++;
            send_line("LATE %u %u %u %u %u",iteration,stopAt-began,micros()-began,late,accepted);
            active=0;
            batch(&low,30);
        }
    }
    return Q_HANDLED();
}
static QState init(Node *me,QEvt const *e){
    (void)e;
    if(me==&low && DIAG!=11 && DIAG!=12 && DIAG!=14)
        QTimeEvt_armX(&me->timer,350,0);
    return Q_TRAN(&probe);
}
void product(void){
    inputs_init();serial_init();trace_init();
    QF_init();QF_poolInit(pool,sizeof pool,sizeof pool[0]);
    lock=xSemaphoreCreateMutexStatic(&control);
    Node *a[]={&low,&middle,&high,&owner};
    const char *names[]={"Archive","Middle","Key","Bridge"};
    const unsigned signals[]={GO,WORK,ONE,FREE};
    for(unsigned i=0;i<4;i++){
        Node *p=a[i];
        QActive_ctor(&p->super,Q_STATE_CAST(&init));
        QTimeEvt_ctorX(&p->timer,&p->super,signals[i],0);
        QActive_setAttr(&p->super,TASK_NAME_ATTR,names[i]);
        unsigned words=(DIAG==10 && i==0)?80:260;
        QActive_start(&p->super,i+1,q[i],i==0?4:12,
                      &stacks[i][260-words],words*4,NULL);
    }
    send_line("TEST %u",DIAG);
    QF_run();
}

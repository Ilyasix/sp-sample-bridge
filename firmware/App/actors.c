#include "actors.h"
#include <string.h>

typedef struct {
    QActive super;
    QTimeEvt timer;
    Window packets;
    Controls rate;
    Snapshot record;
    unsigned raw,generation,first,fail_start,failures,cmdmax,ackmax;
    unsigned writing,part,saveTime,requested,exportWord;
    int slot;
    uint8_t id,imu_ok;
} Bridge;
typedef struct {QActive super; QTimeEvt timer; Controls pin;} Key;
typedef struct {QActive super; QTimeEvt timer; unsigned start,index,session,ready;} Archive;
static Bridge link;
static Key contact;
static Archive history;
QActive *const bridge=&link.super,*const key=&contact.super,*const archive=&history.super;

static QState up(Key *me,QEvt const *e);
static QState down(Key *me,QEvt const *e);
static QState idle(Archive *me,QEvt const *e);
static QState waiting(Archive *me,QEvt const *e);
static QState running(Bridge *me,QEvt const *e);
static QState paused(Bridge *me,QEvt const *e);
static QState online(Bridge *me,QEvt const *e);
static QState fault(Bridge *me,QEvt const *e);

static QState key_init(Key *me,QEvt const *e){
    (void)e;QTimeEvt_armX(&me->timer,MS(2),MS(2));
    return Q_TRAN(&up);
}
static QState scan(Key *me){
    unsigned t=micros();
    due(KEY,1000/HZ>2?1000/HZ:2);
    bool old=me->pin.down;
    if(mark_edge(&me->pin,button(),HAL_GetTick())){
        static QEvt const edge=QEVT_INITIALIZER(EDGE);
        HAL_GPIO_TogglePin(Led_GPIO_Port,Led_Pin);
        QACTIVE_POST(bridge,&edge,key);
    }
    elapsed(KEY,t);
    if(old==me->pin.down)return Q_HANDLED();
    if(old)return Q_TRAN(&up);
    return Q_TRAN(&down);
}
static QState up(Key *me,QEvt const *e){
    if(e->sig==SCAN)return scan(me);
    return Q_SUPER(&QHsm_top);
}
static QState down(Key *me,QEvt const *e){
    if(e->sig==SCAN)return scan(me);
    return Q_SUPER(&QHsm_top);
}
static QState archive_init(Archive *me,QEvt const *e){
    (void)e;QTimeEvt_armX(&me->timer,MS(20),MS(20));return Q_TRAN(&idle);
}
static void request(Archive *me){
    me->ready=0;
    Message *m=Q_NEW(Message,ROW_REQ);
    m->row.id=me->session;m->row.index=me->index;
    m->stamp=me->start=micros();
    QACTIVE_POST(bridge,&m->super,archive);
}
static QState idle(Archive *me,QEvt const *e){
    if(e->sig==DUMP){
        PROBE(2,1);me->index=0;me->session++;
        request(me);
        return Q_TRAN(&waiting);
    }
    if(e->sig==ROW_OK || e->sig==ROW_FAIL || e->sig==NEXT)return Q_HANDLED();
    return Q_SUPER(&QHsm_top);
}
static QState waiting(Archive *me,QEvt const *e){
    switch(e->sig){
    case ROW_OK:
    case ROW_FAIL:
        if(Q_EVT_CAST(Message)->row.id!=me->session)return Q_HANDLED();
        observe_row(me->start);
        if(e->sig==ROW_FAIL || ++me->index==32)return Q_TRAN(&idle);
        me->ready=1;
        return Q_HANDLED();
    case NEXT:if(me->ready)request(me);return Q_HANDLED();
    case DUMP:return Q_HANDLED();
    case Q_EXIT_SIG:PROBE(2,0);return Q_HANDLED();
    default:return Q_SUPER(&QHsm_top);
    }
}
static void notify(Action a,const Packet *p,uint32_t now)
{
    static const char *const event[]={"DATA","DATA","TIMEOUT","FULL","OK","DUP","STRAY"};
    if(a==SENT || a==AGAIN)
        send_line("D %u %u %d %u %u %u %u",p->seq,p->stamp,p->mg,(unsigned)p->flag,
                  (unsigned)p->crc,(unsigned)p->attempt,now);
    else send_line("%s %u %u %u",event[a],p->seq,now,a==ACCEPTED?now-p->first:0u);
}

static void status(Bridge *me)
{
    Totals *c=&me->packets.total;
    send_line("H %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u",
        HAL_GetTick(),c->seq,c->accepted,c->expired,c->full,occupied(&me->packets),c->retries,
        c->invalid,c->duplicate,c->stray,c->marks,c->merged,ore,overflow,depth(),me->raw,
        (unsigned)me->rate.hz,me->cmdmax,me->ackmax,me->generation,txerr);
}
static void read_sample(Bridge *me)
{
    unsigned start=HAL_GetTick();
    int16_t z=0;
    Result r=BUS_OK;
    if(!me->imu_ok) r=motion_init(board_i2c,&me->id);
    if(!r)r=motion_z(board_i2c,&z);
    if(r){
        me->packets.total.invalid++;
        if(!me->failures++){me->fail_start=start;send_line("FAULT %u %u",start,(unsigned)r);}
        me->imu_ok=0;
        return;
    }
    me->imu_ok=1;
    if(me->failures){
        send_line("RECOVER %u %u %u",start,start-me->fail_start,me->failures);
        me->failures=0;
    }
    if(!me->first){me->first=micros();send_line("FIRST %u %u %d",me->first,(unsigned)me->id,z);}
    offer(&me->packets,start,HAL_GetTick(),z,notify);
}
static void command(Bridge *me,char const *line,unsigned stamp){
    unsigned latency;
    if(!strncmp(line,"ACK ",4) && line[4]){
        unsigned seq=0;
        for(const char *p=line+4;*p;p++){
            if(*p<'0'||*p>'9'||seq>(UINT32_MAX-(unsigned)(*p-'0'))/10){
                send_line("ERR");return;
            }
            seq=seq*10+(*p-'0');
        }
        latency=micros()-stamp;
        if(latency>me->ackmax)me->ackmax=latency;
        confirm(&me->packets,seq,HAL_GetTick(),notify);
        return;
    }
    if(!strcmp(line,"STATUS")){
        if(backlog()>1300)txerr++;
        else status(me);
    }else if(!strcmp(line,"SAVE") && !me->writing){
        me->requested=stamp;
        me->saveTime=micros();
        PROBE(1,1);
        me->record=checkpoint(&me->packets.total,occupied(&me->packets),me->generation+1,HAL_GetTick());
        me->slot=unused(storage);me->part=0;me->writing=1;
        return;
    }else if(!strcmp(line,"STATS")){metrics();return;}
    else if(!strcmp(line,"TASKS")||!strcmp(line,"STACK")||!strcmp(line,"QSTAT")){os_report();return;}
    else if(!strcmp(line,"IMAGE")){me->exportWord=1;return;}
    else if(!strcmp(line,"DUMP")){
        static QEvt const dump=QEVT_INITIALIZER(DUMP);
        if(!QACTIVE_POST_X(archive,&dump,1,bridge))send_line("ERR");
        return;
    }else send_line("ERR");
    latency=micros()-stamp;
    if(latency>me->cmdmax)me->cmdmax=latency;
}
static void journal(Bridge *me){
    if(me->writing){
        int rc=block_write(&me->record,me->slot,me->part);
        if(rc==1)me->part++;
        if(rc==2 || rc<0 || micros()-me->saveTime>500000){
            if(rc==2){me->generation++;rc=me->slot;}
            else if(rc>=0){HAL_FLASH_Lock();rc=-4;}
            me->writing=0;PROBE(1,0);elapsed(STORE,me->saveTime);
            send_line("SAVE %d %u %u %u",rc,me->generation,micros()-me->saveTime,HAL_GetTick());
            unsigned latency=micros()-me->requested;
            if(latency>me->cmdmax)me->cmdmax=latency;
        }
    }
    if(me->exportWord && backlog()<512){
        unsigned n=me->exportWord-1;
        if(n>=512){send_line("END");me->exportWord=0;}
        else if(storage[n/16].magic==UINT32_MAX)me->exportWord+=16;
        else{
            uint32_t w;memcpy(&w,(uint8_t const *)storage+n*4,4);
            send_line("WORD %u %u %u",n/16,n%16,w);me->exportWord++;
        }
    }
}
static void service(Bridge *me,bool sampling){
    unsigned loop=micros(),begin;
    if(due(RATE,20)){
        begin=micros();me->raw=convert_read();select_rate(&me->rate,me->raw);
        convert_start();elapsed(RATE,begin);
    }
    if(due(RETRY,5)){
        begin=micros();overdue(&me->packets,HAL_GetTick(),notify);elapsed(RETRY,begin);
    }
    if(due(SAMPLE,me->rate.hz?1000/me->rate.hz:100)){
        begin=micros();PROBE(0,1);
        if(sampling)read_sample(me);
        PROBE(0,0);elapsed(SAMPLE,begin);
    }
    journal(me);
    if(due(HEART,1000)){
        begin=micros();status(me);elapsed(HEART,begin);
    }
    elapsed(LOOP,loop);
}
static QState bridge_init(Bridge *me,QEvt const *e){
    (void)e;int i=latest(storage);
    if(i>=0)me->generation=storage[i].generation;
    QTimeEvt_armX(&me->timer,MS(5),MS(5));
    return Q_TRAN(&online);
}
static QState running(Bridge *me,QEvt const *e){
    switch(e->sig){
    case LINE:{
        Message const *m=Q_EVT_CAST(Message);
        unsigned t=micros();observe_irq(m->stamp);PROBE(10,1);
        bool pause=!strcmp(m->text,"PAUSE"),resume=!strcmp(m->text,"RESUME");
        if(pause || resume){
            send_line(pause?"PAUSED %u":"RESUMED %u",HAL_GetTick());
            unsigned latency=micros()-m->stamp;
            if(latency>me->cmdmax)me->cmdmax=latency;
        }else command(me,m->text,m->stamp);
        PROBE(10,0);elapsed(COMMAND,t);
        if(pause)return Q_TRAN(&paused);
        if(resume)return Q_TRAN(&online);
        return Q_HANDLED();
    }
    case EDGE:
        mark(&me->packets);
        send_line("MARK %u %u %u",micros(),me->packets.total.marks,me->packets.total.merged);
        return Q_HANDLED();
    case ROW_REQ:{
        Message const *m=Q_EVT_CAST(Message);
        unsigned i=m->row.index;
        bool ok=i<32 && backlog()<1300;
        if(ok){
            Snapshot const *s=storage+i;
            send_line("ROW %u %u %u %u %u",i,(unsigned)valid(s),s->generation,s->counts.seq,s->check);
        }else send_line("ERR");
        Message *reply=Q_NEW(Message,ok?ROW_OK:ROW_FAIL);
        reply->row=m->row;
        QACTIVE_POST(archive,&reply->super,bridge);
        return Q_HANDLED();
    }
    default:return Q_SUPER(&QHsm_top);
    }
}
static QState paused(Bridge *me,QEvt const *e){
    if(e->sig==SERVICE){service(me,false);return Q_HANDLED();}
    return Q_SUPER(&running);
}
static QState online(Bridge *me,QEvt const *e){
    if(e->sig==SERVICE){
        service(me,true);
        if(me->failures>=3){send_line("TRACE FAULT %u",HAL_GetTick());return Q_TRAN(&fault);}
        return Q_HANDLED();
    }
    return Q_SUPER(&running);
}
static QState fault(Bridge *me,QEvt const *e){
    if(e->sig==SERVICE){
        service(me,true);
        if(!me->failures)return Q_TRAN(&online);
        return Q_HANDLED();
    }
    return Q_SUPER(&running);
}
void actors(void){
    QActive_ctor(bridge,Q_STATE_CAST(&bridge_init));
    QActive_ctor(archive,Q_STATE_CAST(&archive_init));
    QActive_ctor(key,Q_STATE_CAST(&key_init));
    QTimeEvt_ctorX(&link.timer,bridge,SERVICE,0);
    QTimeEvt_ctorX(&contact.timer,key,SCAN,0);
    QTimeEvt_ctorX(&history.timer,archive,NEXT,0);
}

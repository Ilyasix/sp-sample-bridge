"""Generate an isolated, deliberately non-production experiment in a new directory."""
import shutil
import sys
from pathlib import Path

root = Path(sys.argv[1])/'firmware'
case = int(sys.argv[2])
shutil.copytree('firmware',root,ignore=shutil.ignore_patterns('build'))
(root/'build').mkdir()
def replace(name,a,b):
    path=root/name
    src=path.read_text()
    assert src.count(a)==1,a
    path.write_text(src.replace(a,b))

if case==9:
    # Diagnostic direct access. Hold the lock until TX has drained.
    replace('App/actors.c','#include "actors.h"', '''#include "actors.h"
#include "semphr.h"
static StaticSemaphore_t resource;
static SemaphoreHandle_t lock;
static unsigned start;
static void lock_uart(void){
    start=micros();
    configASSERT(xSemaphoreTake(lock,200)==pdPASS);
    observe_row(start);
}''')
    replace('App/actors.c','    QActive_ctor(bridge,','    lock=xSemaphoreCreateMutexStatic(&resource);\n    QActive_ctor(bridge,')
    replace('App/actors.c','    me->ready=0;', '''    me->ready=0;
    unsigned i=me->index;
    Snapshot const *s=storage+i;
    configASSERT(xSemaphoreTake(lock,200)==pdPASS);
    send_line("ROW %u %u %u %u %u",i,(unsigned)valid(s),s->generation,s->counts.seq,s->check);
    while(backlog())vTaskDelay(1);
    xSemaphoreGive(lock);
    static QEvt const ok=QEVT_INITIALIZER(ROW_OK);
    QACTIVE_POST(archive,&ok,archive);
    return;''')
    replace('App/actors.c','        if(Q_EVT_CAST(Message)->row.id!=me->session)return Q_HANDLED();','')
    replace('App/actors.c','        observe_row(me->start);','')
    # All Bridge events which can produce TX must respect the mutex.
    for before,after in [('    unsigned loop=micros(),begin;','    elapsed(LOOP,loop);'),
                         ('        unsigned t=micros();observe_irq(m->stamp);','        PROBE(10,0);elapsed(COMMAND,t);'),
                         ('        mark(&me->packets);','        send_line("MARK %u %u %u",micros(),me->packets.total.marks,me->packets.total.merged);')]:
        replace('App/actors.c',before,'    lock_uart();\n'+before)
        replace('App/actors.c',after,after+'\n    xSemaphoreGive(lock);')
elif 10<=case<=19:
    replace('Platform/os.c','void peak_rx(void const *q,unsigned used){','''unsigned diag_peak;
void peak_rx(void const *q,unsigned used){
    if(q==(DIAG==16?key:archive)->eQueue && used>diag_peak)diag_peak=used;''')
    shutil.copy(root/'Experiments/qp.c',root/'App/actors.c')
    (root/'Platform/product.c').write_text('/* Startup is part of the diagnostic image. */\n')
    replace('Platform/os.c','    receive_tick(&w);','    extern void burst(BaseType_t *);\n    burst(&w);')
elif case==20:
    # A missing first reply triggers the Archive deadline on NEXT.
    # An old success is injected first in idle, then during a new request.
    replace('App/actors.c','static QState idle(Archive *me,QEvt const *e){','''static unsigned expired,ignoredIdle,ignoredBusy,failedRows,goodRows;
static void inject(unsigned id){
    Message *m=Q_NEW(Message,ROW_OK);
    m->row.id=id;m->row.index=0;
    QACTIVE_POST(archive,&m->super,NULL);
}
static QState idle(Archive *me,QEvt const *e){
    if(e->sig==ROW_OK)ignoredIdle++;
    if(e->sig==NEXT){
        static QEvt const dump=QEVT_INITIALIZER(DUMP);
        if(me->session==90){
            static QEvt const done=QEVT_INITIALIZER(TEST);
            QACTIVE_POST(bridge,&done,archive);
        }else{
            if(me->session%3==1)inject(me->session);
            QACTIVE_POST(archive,&dump,archive);
        }
        return Q_HANDLED();
    }''')
    replace('App/actors.c','case NEXT:if(me->ready)request(me);return Q_HANDLED();','''case NEXT:
        if(me->session%3==1){expired++;return Q_TRAN(&idle);}
        if(me->ready)request(me);
        return Q_HANDLED();''')
    replace('App/actors.c','        if(Q_EVT_CAST(Message)->row.id!=me->session)return Q_HANDLED();','''        if(Q_EVT_CAST(Message)->row.id!=me->session){ignoredBusy++;return Q_HANDLED();}
        if(e->sig==ROW_FAIL)failedRows++;else goodRows++;''')
    replace('App/actors.c','    case ROW_REQ:{','''    case TEST:
        send_line("DONE %u %u %u %u %u",expired,ignoredIdle,ignoredBusy,failedRows,goodRows);
        return Q_HANDLED();
    case ROW_REQ:{''')
    replace('App/actors.c','        bool ok=i<32 && backlog()<1300;', '''        if(m->row.id%3==1){
            send_line("TRACE DEFER %u %u",m->row.id,HAL_GetTick());
            return Q_HANDLED();
        }
        if(m->row.id%3==2)inject(m->row.id-1);
        bool ok=m->row.id%3==0 && i<32 && backlog()<1300;''')
elif case!=0:
    raise ValueError(case)

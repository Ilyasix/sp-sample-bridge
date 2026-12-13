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
elif case!=0:
    raise ValueError(case)

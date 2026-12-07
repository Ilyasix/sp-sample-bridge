#include "measure.h"
#include "os.h"
Metric stats[JOB_COUNT];
void elapsed(enum Job j,unsigned start)
{
    unsigned dt=micros()-start;
    Metric *s=&stats[j];
    if(!s->n || dt<s->lo)s->lo=dt;
    if(dt>s->hi)s->hi=dt;
    s->n++;s->sum+=dt;
}
int due(enum Job j,unsigned period)
{
    Metric *s=&stats[j];
    unsigned now=HAL_GetTick(),us=micros();
    if(!s->period)s->due=now;
    if((int32_t)(now-s->due)<0)return 0;
    if(s->prev && s->period==period){
        int error=(int)(us-s->prev)-1000*(int)period;
        if(!s->gap || error<s->jmin)s->jmin=error;
        if(!s->gap || error>s->jmax)s->jmax=error;
        s->gap++;
    }
    s->prev=us;s->period=period;
    unsigned skips=(now-s->due)/period;
    s->miss+=skips;
    s->due+=(skips+1)*period;
    return 1;
}
void metrics(void)
{
    static const char *const names[]={"key","rate","sample","retry","command","store","heart","loop"};
    uint64_t work=0;
    unsigned duration=micros();
    for(unsigned i=0;i<JOB_COUNT;i++){
        Metric m=stats[i];
        if(i!=LOOP && i!=STORE)work+=m.sum;
        send_line("STAT %s %u %u %u %u %d %d %u %u",names[i],m.n,m.lo,
            m.n?(unsigned)(m.sum/m.n):0,m.hi,m.jmin,m.jmax,m.miss,m.gap);
    }
    os_report();
    send_line("LOAD %u %u %u %u %u %u %u",duration,(unsigned)work,depth(),ore,overflow,rxpeak,txerr);
}

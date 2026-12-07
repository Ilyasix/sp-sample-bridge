#include "measure.h"
#include "os.h"
#include <string.h>

#if !DIAG
static Window window;
static Controls control;
static unsigned paused,raw,generation,seq_boot,imu_ok;
static unsigned first,fail_start,failures,cmdmax,ackmax;
static uint8_t id;

static void notify(Action a,const Packet *p,uint32_t now)
{
    static const char *const event[]={"DATA","DATA","TIMEOUT","FULL","OK","DUP","STRAY"};
    if(a==SENT || a==AGAIN)
        send_line("D %u %u %d %u %u %u %u",p->seq,p->stamp,p->mg,(unsigned)p->flag,
                  (unsigned)p->crc,(unsigned)p->attempt,now);
    else send_line("%s %u %u %u",event[a],p->seq,now,a==ACCEPTED?now-p->first:0u);
}

static void status(void)
{
    Totals *c=&window.total;
    send_line("H %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u",
        HAL_GetTick(),c->seq,c->accepted,c->expired,c->full,occupied(&window),c->retries,
        c->invalid,c->duplicate,c->stray,c->marks,c->merged,ore,overflow,depth(),raw,
        (unsigned)control.hz,cmdmax,ackmax,generation,txerr);
}
static void save(void)
{
    unsigned start=micros();
    PROBE(1,1);
    Snapshot s=checkpoint(&window.total,occupied(&window),generation+1,HAL_GetTick());
    int rc=save_snapshot(&s);
    if(rc>=0)generation++;
    PROBE(1,0);
    elapsed(STORE,start);
    send_line("SAVE %d %u %u %u",rc,generation,micros()-start,HAL_GetTick());
}
static void image(void)
{
    for(int i=0;i<32;i++){
        const uint32_t *v=(const uint32_t *)&storage[i];
        if(v[0]==UINT32_MAX)continue;
        for(int j=0;j<16;j++)send_line("WORD %d %d %u",i,j,v[j]);
    }
    send_line("END");
}
static void command(char *line,unsigned stamp)
{
    unsigned latency=micros()-stamp;
    if(!strncmp(line,"ACK ",4) && line[4]){
        unsigned seq=0;
        for(const char *p=line+4;*p;p++){
            if(*p<'0'||*p>'9'||seq>(UINT32_MAX-(unsigned)(*p-'0'))/10){
                send_line("ERR");return;
            }
            seq=seq*10+(*p-'0');
        }
        latency=micros()-stamp;
        if(latency>ackmax)ackmax=latency;
        confirm(&window,seq,HAL_GetTick(),notify);
        return;
    }
    if(!strcmp(line,"STATUS"))status();
    else if(!strcmp(line,"PAUSE")){paused=1;send_line("PAUSED %u",HAL_GetTick());}
    else if(!strcmp(line,"RESUME")){paused=0;send_line("RESUMED %u",HAL_GetTick());}
    else if(!strcmp(line,"SAVE"))save();
    else if(!strcmp(line,"STATS")){metrics();return;}
    else if(!strcmp(line,"TASKS")||!strcmp(line,"STACK")){os_report();return;}
    else if(!strcmp(line,"IMAGE")){image();return;}
    else if(!strcmp(line,"DUMP")){
        uint8_t token=1;
        if(!xQueueSend(requests,&token,0))send_line("ERR");
        return;
    }
    else send_line("ERR");
    latency=micros()-stamp;
    if(latency>cmdmax)cmdmax=latency;
}
static void read_sample(void)
{
    unsigned start=HAL_GetTick();
    int16_t z=0;
    Result r=BUS_OK;
    if(!imu_ok) r=motion_init(board_i2c,&id);
    if(!r)r=motion_z(board_i2c,&z);
    if(r){
        window.total.invalid++;
        if(!failures++){fail_start=start;send_line("FAULT %u %u",start,(unsigned)r);}
        imu_ok=0;
        return;
    }
    imu_ok=1;
    if(failures){
        send_line("RECOVER %u %u %u",start,start-fail_start,failures);
        failures=0;
    }
    if(!first){first=micros();send_line("FIRST %u %u %d",first,(unsigned)id,z);}
    offer(&window,start,HAL_GetTick(),z,notify);
}
static volatile unsigned edges;
static void keys(void *arg)
{
    (void)arg;
    TickType_t next=xTaskGetTickCount();
    for(;;){
        if(due(KEY,2)){
            unsigned start=micros();
            if(mark_edge(&control,button(),HAL_GetTick())){
                HAL_GPIO_TogglePin(Led_GPIO_Port,Led_Pin);
                edges++;
                xTaskNotifyGive(receiver);
            }
            elapsed(KEY,start);
        }
        xTaskDelayUntil(&next,pdMS_TO_TICKS(2));
    }
}
static void archive(void *arg)
{
    (void)arg;
    for(;;){
        uint8_t token;
        xQueueReceive(requests,&token,portMAX_DELAY);
        PROBE(2,1);
        for(unsigned i=0;i<32;i++){
            const Snapshot *s=storage+i;
            send_line("ROW %u %u %u %u %u",i,(unsigned)valid(s),s->generation,s->counts.seq,s->check);
            vTaskDelay(1);
        }
        PROBE(2,0);
    }
}
static void service(void *arg)
{
    (void)arg;
    unsigned adc=inputs_init();
    serial_init();
    int last=latest(storage);
    if(last>=0){generation=storage[last].generation;seq_boot=storage[last].counts.seq;}
    send_line("BOOT %s %u %u %u %u %d",BUILD_ID,micros(),adc,generation,seq_boot,unused(storage));
    imu_ok=motion_init(board_i2c,&id)==BUS_OK;
    for(;;){
        unsigned loop=micros(),begin; uint32_t stamp;
        char line[34];
        if(edges!=window.total.marks){
            mark(&window);
            send_line("MARK %u %u %u",micros(),window.total.marks,window.total.merged);
        }
        if(due(RATE,20)){
            begin=micros();raw=knob();select_rate(&control,raw);elapsed(RATE,begin);
        }
        if(serial_line(line,&stamp)){
            begin=micros();account(&irq_wake,begin-stamp);PROBE(10,1);
            command(line,stamp);
            PROBE(10,0);elapsed(COMMAND,begin);
        }
        if(due(RETRY,5)){
            begin=micros();overdue(&window,HAL_GetTick(),notify);elapsed(RETRY,begin);
        }
        if(due(SAMPLE,control.hz?1000/control.hz:100)){
            begin=micros();PROBE(0,1);
            if(!paused)read_sample();
            PROBE(0,0);elapsed(SAMPLE,begin);
        }
        if(due(HEART,1000)){
            begin=micros();status();elapsed(HEART,begin);
        }
        elapsed(LOOP,loop);
        if(!serial_pending())ulTaskNotifyTake(pdTRUE,1);
    }
}
#endif
void product(void)
{
#if DIAG
    diagnostic();
#else
    os_start(service,keys,archive);
#endif
}

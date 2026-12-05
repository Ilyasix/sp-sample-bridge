#include "wokwi-api.h"

#ifndef PRESS_US
#define PRESS_US 180000
#endif

static pin_t key, bus, rate;
static timer_t release, delay;
static unsigned mode, count;
static void up(void *p){pin_mode(key, INPUT);}
static void down(void *p){
    pin_mode(key, OUTPUT_LOW);
    timer_start(release,PRESS_US,false);
}
static void dumping(void *p,pin_t pin,uint32_t value){
    timer_start(delay,1000+(count++*7919)%24000,false);
}
static void step(void *p){
    count++;
#ifdef ADC_SWEEP
    /* The simulator maps 0..5 DAC units onto the full ADC code span. */
    pin_dac_write(rate,count%3==1?0.0f:count%3==2?2.5f:5.0f);
#else
    pin_mode(bus,(count%3==2)?OUTPUT_LOW:INPUT);
    pin_dac_write(rate,count%3==1?0.0f:count%3==2?1.65f:3.3f);
#endif
    down(p);
}
void chip_init(void){
    key=pin_init("KEY",INPUT);
    mode=attr_read(attr_init("mode",1));
    release=timer_init(&(timer_config_t){.callback=up});
    delay=timer_init(&(timer_config_t){.callback=down});
    if(mode==3){
        pin_t pin=pin_init("BUSY",INPUT);
        pin_watch(pin,&(pin_watch_config_t){.edge=RISING,.pin_change=dumping});
    }else if(mode==4){
        bus=pin_init("FAULT",OUTPUT_LOW);
        rate=pin_init("RATE",ANALOG);
        timer_start(timer_init(&(timer_config_t){.callback=step}),1000000,true);
    }else timer_start(delay,mode==2?30000000:1000000,true);
}

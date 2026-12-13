/* Gate the MPU clock on the sensor side while leaving the MCU pullup intact. */
#include "wokwi-api.h"
static pin_t source,device,gate,key;
static unsigned step;
static void forward(void *data,pin_t pin,uint32_t level){
    if(step%4!=3)pin_write(device,level);
}
static void change(void *data){
    step++;
    int disconnected=step%4==3;
    pin_write(gate,disconnected);
    pin_write(device,disconnected?1:pin_read(source));
    pin_mode(key,disconnected?OUTPUT_LOW:INPUT);
}
void chip_init(void){
    source=pin_init("SCL",INPUT);
    device=pin_init("OUT",OUTPUT_HIGH);
    gate=pin_init("CUT",OUTPUT_LOW);
    key=pin_init("MARK",INPUT);
    pin_watch(source,&(pin_watch_config_t){.edge=BOTH,.pin_change=forward});
    timer_start(timer_init(&(timer_config_t){.callback=change}),500000,true);
}

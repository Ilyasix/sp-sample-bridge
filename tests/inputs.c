#include <assert.h>
#include <stdio.h>
#include "motion.h"
#include "controls.h"

static unsigned step, fail_at;
static uint8_t chip;
static Result fake(uint8_t addr,uint8_t reg,uint8_t *buf,unsigned n,int write)
{
    static const uint8_t sequence[]={0x75,0x6b,0x1c,0x3f};
    assert(addr==0x68 && step<4 && sequence[step]==reg);
    assert(n==(step==3?2u:1u));
    assert(write==(step==1 || step==2));
    if (write) assert(*buf==0);
    if (step++==fail_at) return fail_at==0 ? BUS_NACK : BUS_TIMEOUT;
    if (reg==0x75) *buf=chip;
    if (reg==0x3f) {buf[0]=0x40;buf[1]=0;}
    return BUS_OK;
}

static void bus_checks(void)
{
    uint8_t id=0;
    chip=0x68;
    for (fail_at=0;fail_at<=4;fail_at++) {
        step=0;
        Result r=motion_init(fake,&id);
        if (fail_at<3) {
            assert(r==(fail_at==0 ? BUS_NACK : BUS_TIMEOUT));
            assert(step==fail_at+1);
        } else {
            assert(id==0x68 && r==BUS_OK);
            int16_t z=-99;
            assert(motion_z(fake,&z)==(fail_at==3 ? BUS_TIMEOUT : BUS_OK));
            assert(z==(fail_at==3 ? -99 : 1000));
        }
    }
    chip=0x70;step=0;
    assert(motion_init(fake,&id)==BAD_ID && step==1);
    assert(to_mg(0xc0,0)==-1000 && to_mg(0x80,0)==-2000);
    assert(to_mg(0x7f,0xff)==2000 && to_mg(0,0)==0);
    puts("PASS WHO/sequence, NACK, timeout at each stage, bad ID, signed mg, 40 00 => 1000 mg");
}

static void control_checks(void)
{
    Controls c={0};
    assert(select_rate(&c,0)==5);
    assert(select_rate(&c,1400)==5);
    assert(select_rate(&c,4095)==5);
    assert(select_rate(&c,2048)==10);
    assert(select_rate(&c,4095)==20);
    assert(select_rate(&c,2700)==20);
    assert(select_rate(&c,2600)==20);
    assert(select_rate(&c,2048)==10);
    assert(select_rate(&c,4096)==10);
    assert(select_rate(&c,0)==10 && select_rate(&c,0)==5);
    unsigned events=0;
    for (uint32_t t=0;t<30000;t++) {
        uint32_t phase=t%1000;
        bool low=phase<5 ? (phase%2)==0 : phase<300;
        if (mark_edge(&c,low,t)) { assert(phase==24);events++; }
    }
    assert(events==30 && !c.down);
    assert(!mark_edge(&c,true,UINT32_MAX-10) && mark_edge(&c,true,9));
    puts("PASS 30 debounced edges, hold, wrap, ADC median, hysteresis and bad sample");
}
int main(void) { bus_checks();control_checks(); }

#include "window.h"

uint16_t crc16(const void *src,size_t length)
{
    const uint8_t *data=src;
    uint16_t crc=0xffff;
    while (length--) {
        crc ^= (uint16_t)*data++ << 8;
        for (unsigned i=0;i<8;i++)
            crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    }
    return crc;
}

static uint16_t checksum(const Packet *p)
{
    uint8_t b[11];
    for (unsigned i=0;i<4;i++) {
        b[i]=p->seq>>(8*i);
        b[i+4]=p->stamp>>(8*i);
    }
    b[8]=(uint16_t)p->mg;
    b[9]=(uint16_t)p->mg>>8;
    b[10]=p->flag;
    return crc16(b,sizeof b);
}

unsigned occupied(const Window *w)
{
    unsigned count=0;
    for (unsigned i=0;i<3;i++) count+=!!w->slot[i].attempt;
    return count;
}

void mark(Window *w)
{
    w->total.marks++;
    w->total.merged+=w->pending;
    w->pending=1;
}

void offer(Window *w,uint32_t sample,uint32_t now,int16_t mg,Notify notify)
{
    Packet p={.seq=++w->total.seq,.stamp=sample,.sent=now,.first=now,.mg=mg,.attempt=1,.flag=w->pending};
    for (unsigned i=0;i<3;i++) {
        if (w->slot[i].attempt) continue;
        w->pending=0;
        p.crc=checksum(&p);
        w->slot[i]=p;
        notify(SENT,&p,now);
        return;
    }
    w->total.full++;
    notify(FULL,&p,now);
}

void overdue(Window *w,uint32_t now,Notify notify)
{
    for (unsigned i=0;i<3;i++) {
        Packet *p=&w->slot[i];
        if (!p->attempt || now-p->sent<180) continue;
        if (p->attempt<3) {
            p->attempt++;
            p->sent=now;
            w->total.retries++;
            notify(AGAIN,p,now);
        } else {
            w->total.expired++;
            notify(EXPIRED,p,now);
            p->attempt=0;
        }
    }
}

void confirm(Window *w,uint32_t seq,uint32_t now,Notify notify)
{
    for (unsigned i=0;i<3;i++) {
        Packet *p=&w->slot[i];
        if (p->attempt && p->seq==seq) {
            w->recent[w->pos++%8]=seq;
            w->total.accepted++;
            notify(ACCEPTED,p,now);
            p->attempt=0;
            return;
        }
    }
    Packet p={.seq=seq};
    for (unsigned i=0;i<8;i++) {
        if (seq && w->recent[i]==seq) {
            w->total.duplicate++;
            notify(DUPLICATE,&p,now);
            return;
        }
    }
    w->total.stray++;
    notify(STRAY,&p,now);
}

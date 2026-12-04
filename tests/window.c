#include "journal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Packet sent[3];
static int count[7];
static void record(Action a,const Packet *p,uint32_t t){
    count[a]++;
    if(a==SENT)sent[p->seq%3]=*p;
    if(a==AGAIN) {
        Packet prev=sent[p->seq%3];
        assert(prev.crc==p->crc && prev.mg==p->mg && prev.stamp==p->stamp && prev.flag==p->flag);
        assert(t-prev.sent==180);
        sent[p->seq%3]=*p;
    }
}
int main(void){
    assert(crc16("123456789",9)==0x29b1);
    Window w={0};uint32_t base=UINT32_MAX-130;
    for(unsigned i=0;i<3;i++)offer(&w,base-3,base,1000,record);
    mark(&w);mark(&w);offer(&w,base,base,-50,record);
    assert(occupied(&w)==3 && w.pending && w.total.merged==1);
    confirm(&w,3,base+100,record);confirm(&w,3,base+100,record);
    confirm(&w,500,base+102,record);
    overdue(&w,base+179,record);assert(!count[AGAIN]);
    overdue(&w,base+180,record);confirm(&w,2,base+181,record);
    overdue(&w,base+360,record);overdue(&w,base+540,record);
    assert(!occupied(&w) && count[AGAIN]==3 && count[EXPIRED]==1);
    confirm(&w,1,base+541,record);offer(&w,base+550,base+553,500,record);
    assert(w.slot[0].flag && !w.pending && w.total.stray==2 && w.total.duplicate==1);
    assert(w.total.seq==w.total.accepted+w.total.expired+w.total.full+occupied(&w));
    Snapshot page[32];memset(page,0xff,sizeof page);
    assert(latest(page)==-1 && unused(page)==0);
    page[0]=checkpoint(&w.total,1,1,8);
    page[1]=checkpoint(&w.total,1,2,17);
    Snapshot s=checkpoint(&w.total,1,3,30);
    for(unsigned i=0;i<64;i++){
        memset(&page[2],0xff,64);memcpy(&page[2],&s,i);
        assert(latest(page)==1 && unused(page)==(i?3:2));
    }
    page[2]=s;assert(latest(page)==2);page[2].counts.seq^=1;assert(latest(page)==1);
    for(int i=3;i<32;i++)page[i]=s;
    assert(unused(page)<0);
    puts("PASS CRC, ACK reorder, duplicates, timeout, backpressure, coalescing, tick wrap, all 64 cut offsets and full journal");
}

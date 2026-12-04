#include "journal.h"
#define MAGIC 0x53424A31u
#define SEAL 0x554c4253u
int valid(const Snapshot *s)
{
    return s->magic==MAGIC && s->seal==SEAL && s->check==crc16(s,offsetof(Snapshot,check));
}
int latest(const Snapshot *page)
{
    int found=-1;
    for(int i=0;i<32;i++)
        if(valid(page+i) && (found<0 || page[i].generation>page[found].generation)) found=i;
    return found;
}
int unused(const Snapshot *page)
{
    for(int i=0;i<32;i++){
        const unsigned char *bytes=(const unsigned char *)(page+i);
        unsigned j=0;
        while(j<sizeof(*page) && bytes[j]==0xff) j++;
        if(j==sizeof(*page))return i;
    }
    return -1;
}
Snapshot checkpoint(const Totals *counts,unsigned live,unsigned gen,unsigned now)
{
    Snapshot s={.magic=MAGIC,.generation=gen,.counts=*counts,.ms=now,.live=live,.seal=SEAL};
    s.check=crc16(&s,offsetof(Snapshot,check));
    return s;
}

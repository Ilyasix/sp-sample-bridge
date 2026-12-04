#pragma once
#include <stdint.h>
#include <stddef.h>
typedef struct {
    uint32_t seq, stamp, sent, first;
    int16_t mg;
    uint16_t crc;
    uint8_t attempt, flag;
} Packet;
typedef struct {
    uint32_t seq, accepted, expired, full, retries, invalid, duplicate, stray, marks, merged;
} Totals;
typedef struct {
    Packet slot[3];
    Totals total;
    uint32_t recent[8];
    uint8_t pos, pending;
} Window;
typedef enum { SENT, AGAIN, EXPIRED, FULL, ACCEPTED, DUPLICATE, STRAY } Action;
typedef void (*Notify)(Action,const Packet*,uint32_t);
uint16_t crc16(const void *src, size_t length);
unsigned occupied(const Window *w);
void mark(Window *w);
void offer(Window *w,uint32_t sample,uint32_t now,int16_t mg,Notify notify);
void overdue(Window *w,uint32_t now,Notify notify);
void confirm(Window *w,uint32_t seq,uint32_t now,Notify notify);

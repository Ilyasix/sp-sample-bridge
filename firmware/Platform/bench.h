#pragma once
#include "main.h"
#include "journal.h"
#include "controls.h"
#include "inputs.h"
uint32_t micros(void);
void paint(void);
unsigned depth(void);
void send_line(const char *format,...);
void serial_init(void);
int serial_line(char *line,uint32_t *received);
extern volatile unsigned ore,overflow,rxpeak,txerr;
extern const Snapshot *const storage;
int save_snapshot(const Snapshot *s);
#define PROBE(pin,on) (GPIOB->BSRR=(1u<<((pin)+((on)?0:16))))
int serial_pending(void);

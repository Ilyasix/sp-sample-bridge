#pragma once
#include <stdint.h>
typedef enum { BUS_OK, BUS_NACK, BUS_TIMEOUT, BUS_IO, BAD_ID } Result;
typedef Result (*Transfer)(uint8_t addr, uint8_t reg, uint8_t *buf, unsigned n, int write);
Result motion_init(Transfer transfer, uint8_t *identity);
Result motion_z(Transfer transfer, int16_t *mg);
int16_t to_mg(uint8_t msb, uint8_t lsb);

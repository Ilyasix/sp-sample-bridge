#pragma once
#include "main.h"
extern ADC_HandleTypeDef rate_adc;
HAL_StatusTypeDef inputs_init(void);
#include "motion.h"
Result board_i2c(uint8_t addr, uint8_t reg, uint8_t *buf, unsigned n, int write);
unsigned knob(void);
int button(void);
void wire_init(void);

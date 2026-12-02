#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint16_t last[3];
    uint8_t cursor, count, hz;
    uint32_t transition;
    bool candidate, down;
} Controls;
bool mark_edge(Controls *c, bool pressed, uint32_t now);
uint8_t select_rate(Controls *c, unsigned code);

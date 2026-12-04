#pragma once
#include "window.h"
typedef struct {
    uint32_t magic, generation;
    Totals counts;
    uint32_t ms, live, seal, check;
} Snapshot;
_Static_assert(sizeof(Snapshot)==64,"32 records per flash page");
int valid(const Snapshot *s);
int latest(const Snapshot *page);
int unused(const Snapshot *page);
Snapshot checkpoint(const Totals *counts,unsigned live,unsigned gen,unsigned now);

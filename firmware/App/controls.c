#include "controls.h"

bool mark_edge(Controls *c, bool pressed, uint32_t now)
{
    if (pressed != c->candidate) {
        c->candidate = pressed;
        c->transition = now;
    }
    if (pressed == c->down || now - c->transition < 20) return false;
    c->down = pressed;
    return pressed;
}

uint8_t select_rate(Controls *c, unsigned code)
{
    if (code > 4095) return c->hz;
    c->last[c->cursor] = code;
    c->cursor = (c->cursor + 1) % 3;
    if (c->count < 3) c->count++;
    if (c->count == 3) {
        unsigned x=c->last[0], y=c->last[1], z=c->last[2];
        if (x>y) { unsigned tmp=x; x=y; y=tmp; }
        code = z<x ? x : z>y ? y : z;
    }
    if (code < 1301 || (c->hz==5 && code<1429)) c->hz=5;
    else if (code >= 2794 || (c->hz==20 && code>=2666)) c->hz=20;
    else c->hz=10;
    return c->hz;
}

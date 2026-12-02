#include "motion.h"

Result motion_init(Transfer transfer, uint8_t *identity)
{
    Result r = transfer(0x68, 0x75, identity, 1, 0);
    if (r != BUS_OK) return r;
    if (*identity != 0x68) return BAD_ID;
    uint8_t zero = 0;
    r = transfer(0x68, 0x6b, &zero, 1, 1);
    if (r != BUS_OK) return r;
    return transfer(0x68, 0x1c, &zero, 1, 1);
}

int16_t to_mg(uint8_t msb, uint8_t lsb)
{
    int32_t code = (int16_t)((msb << 8) | lsb);
    return (code * 1000 + (code < 0 ? -8192 : 8192)) / 16384;
}

Result motion_z(Transfer transfer, int16_t *mg)
{
    uint8_t z[2];
    Result r = transfer(0x68, 0x3f, z, sizeof z, 0);
    if (r == BUS_OK) *mg = to_mg(z[0], z[1]);
    return r;
}

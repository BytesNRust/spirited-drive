/* port (pursuit): the race's mix gives way while somebody speaks over it (the police radio), and comes back after: down in 50 ms, up in 300 ms, no click. */
#ifndef TNFS_GIVE_WAY_H
#define TNFS_GIVE_WAY_H

#include <stdint.h>

enum { GIVE_WAY_WHOLE = 0x10000, GIVE_WAY_LOW = GIVE_WAY_WHOLE * 3 / 10 };   /* 10 dB lower */

typedef struct {
    int32_t given;   /* how much of the mix is taken away now, 0 (as it is) .. GIVE_WAY_WHOLE - GIVE_WAY_LOW */
} GiveWay;

/* The next `frames` stereo frames of the mix (interleaved) at `rate`, `speaking` or not. Untouched while nobody has spoken. */
void give_way(GiveWay *g, int speaking, int16_t *mix, uint32_t frames, uint32_t rate);

#endif

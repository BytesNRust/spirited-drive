/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The loop taken from a made-up Gran Turismo 2 engine sound. */
#include "formats/gt2_sound.h"
#include "test.h"

#include <string.h>

static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

/* zone `k`: its revs, pitch and where its loop starts after the header */
static void zone(uint8_t *es, int k, unsigned rpm, unsigned pitch, unsigned at)
{
    uint8_t *z = es + 0x30 + 16 * k;
    w16(z, rpm), w16(z + 4, rpm), w16(z + 8, pitch), w16(z + 12, at);
}

int main(void)
{
    static uint8_t es[0x60 + 96];
    memcpy(es, "ENGN", 4);
    w16(es + 8, 0x60), w16(es + 0x10, 96), w16(es + 0x18, 3);
    zone(es, 0, 1000, 1024, 0), zone(es, 1, 3800, 2048, 32), zone(es, 2, 8000, 4096, 64);
    Gt2Loop loop;
    CHECK(gt2_sound_loop(es, sizeof es, &loop) == 3);
    CHECK(loop.rpm == 3800 && loop.rate == 22050 && loop.data == es + 0x60 + 32 && loop.size == 32);
    zone(es, 1, 3800, 2048, 1000);   /* starts past the end */
    CHECK(gt2_sound_loop(es, sizeof es, &loop) == 0);
    zone(es, 1, 3800, 100, 32);      /* too slow to be a sound */
    CHECK(gt2_sound_loop(es, sizeof es, &loop) == 0);
    w16(es + 0x18, 40);
    CHECK(gt2_sound_loop(es, sizeof es, &loop) == 0);
    CHECK(gt2_sound_loop(es, 16, &loop) == 0);
    return TEST_REPORT();
}

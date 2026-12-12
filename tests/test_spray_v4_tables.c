/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The spray's tint tables (viewer/spray_v4_draw.h) across frames: a frame whose colours changed for one kind only (the rally's ground colour, sampled every frame) makes that kind's tables again, not every
 * kind's, and the tables are the ones a full make gives. */
#include "game/viewer/spray_v4_draw.h"
#include "tests/test.h"

#include <string.h>

enum { SIDE = 16, KINDS = SPRAY_V4_KINDS + 1, LEVELS = 8 };

static uint8_t pixels[SIDE * SIDE], palette[768];
static uint8_t tables[KINDS][LEVELS + 1][256];

static void frame(const uint8_t rgb[SPRAY_V4_KINDS][3])
{
    const QuadTarget target = { pixels, SIDE, 0, 0, SIDE, SIDE };
    const SprayV4Host host = { &target, palette, NULL, NULL, NULL, NULL, 0 };
    spray_v4_draw_frame(&host, rgb);
}

static void keep(uint8_t out[KINDS][LEVELS + 1][256])
{
    for (int k = 0; k < KINDS; k++)
        for (int l = 0; l <= LEVELS; l++) memcpy(out[k][l], spray_v4_draw_table(k, l), 256);
}

int main(void)
{
    for (int i = 0; i < 256; i++) palette[i * 3] = (uint8_t)i, palette[i * 3 + 1] = (uint8_t)(i * 7), palette[i * 3 + 2] = (uint8_t)(i * 13);
    uint8_t a[SPRAY_V4_KINDS][3], b[SPRAY_V4_KINDS][3], other[SPRAY_V4_KINDS][3];
    for (int k = 0; k < SPRAY_V4_KINDS; k++) a[k][0] = (uint8_t)(40 + 20 * k), a[k][1] = 120, a[k][2] = (uint8_t)(200 - 15 * k), other[k][0] = other[k][1] = other[k][2] = (uint8_t)(10 + k);
    memcpy(b, a, sizeof b);
    b[SPRAY_V4_EARTH][0] = 220, b[SPRAY_V4_EARTH][1] = 30;

    frame(a);
    CHECK_EQ_INT(spray_v4_stats()->tables_made, KINDS);
    frame(a);
    CHECK_EQ_INT(spray_v4_stats()->tables_made, 0);
    frame(b);
    CHECK_EQ_INT(spray_v4_stats()->tables_made, 1);
    keep(tables);
    static uint8_t full[KINDS][LEVELS + 1][256];
    frame(other);
    frame(b);
    CHECK_EQ_INT(spray_v4_stats()->tables_made, KINDS);
    keep(full);
    CHECK(memcmp(tables, full, sizeof tables) == 0);

    /* the dust's colour is the stones' glint's too: two kinds */
    memcpy(a, b, sizeof a);
    a[SPRAY_V4_DUST][1] = 7;
    frame(a);
    CHECK_EQ_INT(spray_v4_stats()->tables_made, 2);

    /* a few palette entries moved and one colour changed at once: the other kinds are patched, the changed one made */
    palette[3 * 5] = 251, palette[3 * 5 + 1] = 2;
    frame(b);
    CHECK_EQ_INT(spray_v4_stats()->tables_made, 2);
    keep(tables);
    frame(other);
    frame(b);
    keep(full);
    CHECK(memcmp(tables, full, sizeof tables) == 0);
    return TEST_REPORT();
}

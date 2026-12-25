/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up donor's dashboard bank, for the tests of the cockpits made from another game's art. */
#ifndef TNFS_TEST_COCKPIT_DONOR_H
#define TNFS_TEST_COCKPIT_DONOR_H

#include "formats/shpi_build.h"
#include "test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = 640, SCREEN_H = 480, GATE_X = 500, GATE_Y = 400 };

/* a points record: its header, the count, then the places */
static inline size_t points_record(uint8_t *at, int count)
{
    memset(at, 0, 8 + 8 * (size_t)count);
    at[0] = 0x7c, at[4] = (uint8_t)count;
    for (int i = 0; i < count; i++) at[8 + 8 * i] = (uint8_t)(10 + i), at[12 + 8 * i] = 20;
    return 8 + 8 * (size_t)count;
}

/* a donor: dash (with its ten points, the palette after it in a !pal), the gate with nine, and the small shapes, one pixel each of colour 7 and 100 */
static inline uint8_t *donor_bank(size_t *size)
{
    static const char *const names[] = { "!pal", "dash", "gate", "gbak", "smlt", "smdk", "bglt", "bgdk", "lth1" };
    static uint8_t pal[768], screen[SCREEN_W * SCREEN_H], two[2] = { 7, 100 }, dash_pts[96], gate_pts[96];
    for (int i = 0; i < 256; i++) pal[3 * i] = (uint8_t)(i / 4), pal[3 * i + 1] = 1, pal[3 * i + 2] = 2;
    ShpiDescEntry e[9];
    memset(e, 0, sizeof e);
    for (int i = 0; i < 9; i++) {
        memcpy(e[i].name, names[i], 4);
        e[i].type = 0x7b, e[i].width = 2, e[i].height = 1, e[i].data = two, e[i].block_size = SHPI_BLOCK_AUTO, e[i].dir_index = (uint32_t)i;
    }
    e[0].type = 0x22, e[0].width = 256, e[0].height = 3, e[0].data = pal;
    e[1].width = SCREEN_W, e[1].height = SCREEN_H, e[1].data = screen, e[1].tail = dash_pts, e[1].tail_len = points_record(dash_pts, 10);
    e[2].tail = gate_pts, e[2].tail_len = points_record(gate_pts, 9);
    for (int i = 2; i <= 3; i++) e[i].misc[2] = GATE_X, e[i].misc[3] = GATE_Y;   /* the lever's place and the patch that puts it back */
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(shpi_build(e, 9, &out, size, &err), 1);
    return out;
}

static inline const ShpiDescEntry *named(const ShpiDescEntry *e, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (memcmp(e[i].name, name, 4) == 0) return &e[i];
    return NULL;
}

#endif

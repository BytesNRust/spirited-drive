/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up NFS III dash.qfs, unpacked, for the tests that read one. */
#ifndef TNFS_TEST_NFS3_DASH_BUILD_H
#define TNFS_TEST_NFS3_DASH_BUILD_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { DASH_BOARD_AT = 48, DASH_BOARD_SIZE = 16 + 640 * 480 * 4, DASH_WHEEL = 101, DASH_BLOCK = 8 + 8 * 12 };

/* the needles' places: the speedometer at (260, 404) with tips down left and down right of it, the rev counter at (380, 404) */
static const int32_t DASH_PAIRS[12][2] = { { 321, 429 }, { 3, 0 }, { 260, 404 }, { 4, 0 }, { 0, 200 }, { 240, 424 }, { 280, 424 },
                                      { 380, 404 }, { 4, 0 }, { 0, 8 },   { 360, 424 }, { 400, 424 } };

static inline void put32le(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

/* a 32-bit picture's header, then its pixels; `next` is where the block after it starts */
static inline void picture_head(uint8_t *at, uint32_t next, int w, int h, int m0, int m1, int m2, int m3)
{
    const int misc[4] = { m0, m1, m2, m3 };
    put32le(at, 0x7d | next << 8);
    at[4] = (uint8_t)w, at[5] = (uint8_t)(w >> 8), at[6] = (uint8_t)h, at[7] = (uint8_t)(h >> 8);
    for (int i = 0; i < 4; i++) at[8 + 2 * i] = (uint8_t)misc[i], at[9 + 2 * i] = (uint8_t)(misc[i] >> 8);
}

/* "0000": a 640x480 board whose lower half is red and whose upper half is see-through, with its points; "0001": a green disc, the wheel */
static inline uint8_t *dash_bank(const int32_t pairs[12][2], size_t *size)
{
    const size_t wheel_at = DASH_BOARD_AT + DASH_BOARD_SIZE + DASH_BLOCK;
    *size = wheel_at + 16 + DASH_WHEEL * DASH_WHEEL * 4;
    uint8_t *b = calloc(1, *size);
    memcpy(b, "SHPI", 4), put32le(b + 4, (uint32_t)*size), put32le(b + 8, 2), memcpy(b + 12, "GIMX", 4);
    memcpy(b + 16, "0000", 4), put32le(b + 20, DASH_BOARD_AT);
    memcpy(b + 24, "0001", 4), put32le(b + 28, (uint32_t)wheel_at);
    picture_head(b + DASH_BOARD_AT, DASH_BOARD_SIZE, 640, 480, 0, 0, 0, 0);
    uint8_t *px = b + DASH_BOARD_AT + 16;
    for (int i = 640 * 480 / 2; i < 640 * 480; i++) px[4 * i + 2] = 200, px[4 * i + 3] = 255;   /* BGRA */
    uint8_t *block = b + DASH_BOARD_AT + DASH_BOARD_SIZE;
    put32le(block, 0x7c), put32le(block + 4, 12);
    for (int i = 0; i < 12; i++) put32le(block + 8 + 8 * i, (uint32_t)pairs[i][0]), put32le(block + 12 + 8 * i, (uint32_t)pairs[i][1]);
    picture_head(b + wheel_at, 0, DASH_WHEEL, DASH_WHEEL, 50, 50, 320, 482);   /* the centre lies under the screen, as the F355's does */
    px = b + wheel_at + 16;
    for (int i = 0; i < DASH_WHEEL * DASH_WHEEL; i++) {
        const int dx = i % DASH_WHEEL - 50, dy = i / DASH_WHEEL - 50;
        if (dx * dx + dy * dy <= 50 * 50) px[4 * i + 1] = 220, px[4 * i + 3] = 255;
    }
    return b;
}

#endif

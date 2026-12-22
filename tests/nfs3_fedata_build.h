/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up car's fedata.eng and showroom slide, for the tests: no byte comes from a disc. */
#ifndef TNFS_TEST_NFS3_FEDATA_BUILD_H
#define TNFS_TEST_NFS3_FEDATA_BUILD_H

#include <stdint.h>
#include <string.h>

enum { SLIDE_W = 400, SLIDE_H = 300, SLIDE_BAR = 40, SLIDE_MAX = 16 + 8 + 16 + SLIDE_W * SLIDE_H * 2 };

static inline void build_le(uint8_t *p, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; i++) p[i] = (uint8_t)(v >> (8 * i));
}

/* 40 strings as the disc's: the car's full name at 2, its colours' names from 30 on; returns the size (under 1024 with short names) */
static inline size_t build_fedata(uint8_t *out, const char *name, const char *const *colours, int count)
{
    enum { COUNT_AT = 45, TABLE = 47, STRINGS = 40, NAME = 2, COLOUR = 30 };
    memset(out, 0, TABLE);
    build_le(out + COUNT_AT, STRINGS, 2);
    size_t at = TABLE + 4 * STRINGS;
    for (int i = 0; i < STRINGS; i++) {
        const char *s = i == NAME ? name : i < COLOUR ? "x" : i - COLOUR < count ? colours[i - COLOUR] : "";
        build_le(out + TABLE + 4 * i, (uint32_t)at, 4);
        memcpy(out + at, s, strlen(s) + 1);
        at += strlen(s) + 1;
    }
    return at;
}

/* High Stakes' fedata: a version word, zeros, the car's code at 274 and 41 string offsets at 960; the name at 2, a history caption at 30,
 * the colours' names from 31. Returns the size (under 2048 with short names) */
static inline size_t build_fedata_hs(uint8_t *out, const char *name, const char *const *colours, int count)
{
    enum { CODE_AT = 274, TABLE = 960, STRINGS = 41, NAME = 2, COLOUR = 31 };
    memset(out, 0, TABLE);
    build_le(out, 4, 4), memcpy(out + CODE_AT, "Code", 4);
    size_t at = TABLE + 4 * STRINGS;
    for (int i = 0; i < STRINGS; i++) {
        const char *s = i == NAME ? name : i < COLOUR ? "x" : i - COLOUR < count ? colours[i - COLOUR] : "";
        build_le(out + TABLE + 4 * i, (uint32_t)at, 4);
        memcpy(out + at, s, strlen(s) + 1);
        at += strlen(s) + 1;
    }
    return at;
}

/* SHPI with the shape "back": black bars above and below a picture red on the left and blue on the right; returns SLIDE_MAX */
static inline size_t build_slide(uint8_t *out)
{
    memset(out, 0, SLIDE_MAX);
    memcpy(out, "SHPI", 4), build_le(out + 4, SLIDE_MAX, 4), build_le(out + 8, 1, 4), memcpy(out + 12, "GIMX", 4);
    memcpy(out + 16, "back", 4), build_le(out + 20, 24, 4);
    uint8_t *entry = out + 24;
    entry[0] = 0x78, build_le(entry + 4, SLIDE_W, 2), build_le(entry + 6, SLIDE_H, 2);
    for (int y = SLIDE_BAR; y < SLIDE_H - SLIDE_BAR; y++)
        for (int x = 0; x < SLIDE_W; x++) build_le(entry + 16 + 2 * (y * SLIDE_W + x), x < SLIDE_W / 2 ? 0xF800 : 0x001F, 2);
    return SLIDE_MAX;
}

#endif

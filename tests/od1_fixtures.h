/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Test-only, made-up Over Drivin' PS1 meshes and pictures (formats/od1_mesh.h, formats/od1_bank.h): the tests never use a real disc's files. */
#ifndef TNFS_TEST_OD1_FIXTURES_H
#define TNFS_TEST_OD1_FIXTURES_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static inline void od1_put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static inline void od1_put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

enum { POLY_AT = 0x90, UV_AT = POLY_AT + 2 * 16, TEX_AT = UV_AT + 3 * 8, VERT_AT = TEX_AT + 2 * 24, MAP_AT = VERT_AT + 4 * 12, END = MAP_AT + 8 * 4 };

/* 2 polygons (a quad with uvs, a triangle without), 3 uvs, 2 textures, 4 vertices, 8 map slots, and 0x20 bytes of the PS1's own after the header */
static inline void od1_build_orix(uint8_t *f)
{
    memset(f, 0, END);
    memcpy(f, "ORIX", 4);
    od1_put32(f + 4, END), od1_put32(f + 8, 0x320), memcpy(f + 0x0C, "R33", 3);
    od1_put32(f + 0x10, 4), od1_put32(f + 0x14, 4), od1_put32(f + 0x18, VERT_AT);
    od1_put32(f + 0x1C, 3), od1_put32(f + 0x20, UV_AT);
    od1_put32(f + 0x24, 2), od1_put32(f + 0x28, POLY_AT);
    memcpy(f + 0x2C, "_R33", 4);
    od1_put32(f + 0x38, 2), od1_put32(f + 0x3C, TEX_AT);
    for (int i = 0; i < 2; i++) od1_put32(f + 0x44 + 8 * i, VERT_AT);   /* no sections */
    od1_put32(f + 0x58, VERT_AT), od1_put32(f + 0x60, VERT_AT);
    od1_put32(f + 0x50, MAP_AT), od1_put32(f + 0x68, POLY_AT), od1_put32(f + 0x6C, 1), od1_put32(f + 0x70, 0x78);
    od1_put32(f + 0x78, 1), memcpy(f + 0x7C, "J007", 4);
    for (int i = 0; i < 2; i++) {
        uint8_t *p = f + POLY_AT + 16 * i;
        p[0] = i == 0 ? 0x84 : 0x83, p[2] = (uint8_t)i;
        od1_put32(p + 4, 12), od1_put32(p + 8, i == 0 ? 0 : 4), od1_put32(p + 12, i == 0 ? 4 : 4);
    }
    for (int i = 0; i < 2; i++) {
        uint8_t *t = f + TEX_AT + 24 * i;
        memcpy(t, "side", 4), memcpy(t + 8, i == 0 ? "Side" : "Frnt", 4);
        od1_put32(t + 12, 0x111111u * (unsigned)(i + 1)), od1_put32(t + 16, 0x272727), od1_put32(t + 20, 99);
    }
    for (int i = 0; i < 4; i++) od1_put32(f + VERT_AT + 12 * i, (uint32_t)(i + 1)), od1_put32(f + VERT_AT + 12 * i + 8, (uint32_t)(10 * i));
    for (int i = 0; i < 8; i++) od1_put32(f + MAP_AT + 4 * i, (uint32_t)(i % 3));
}

/* a 4bpp picture at `at`: `w` x `h`, its pixels, then a CLUT block with `clut`; returns its length */
static inline size_t od1_build_picture(uint8_t *at, int w, int h, const uint8_t *pixels, const uint16_t clut[16])
{
    const size_t stride = (size_t)((w + 3) / 4) * 2, len = 16 + stride * (size_t)h;
    at[0] = 0x40, at[1] = (uint8_t)len, at[2] = (uint8_t)(len >> 8);
    od1_put16(at + 4, (unsigned)w), od1_put16(at + 6, (unsigned)h);
    memcpy(at + 16, pixels, stride * (size_t)h);
    at[len] = 0x23;
    for (int i = 0; i < 16; i++) od1_put16(at + len + 16 + 2 * i, clut[i]);
    return len + 16 + 32;
}

/* two pictures: "Shad" 4x1 with the indexes 0 1 2 1 and "Circ" 2x1 with 1 2 */
static inline size_t od1_build_psh(uint8_t *f)
{
    memset(f, 0, 512);
    memcpy(f, "SHPP", 4);
    od1_put32(f + 8, 2);
    memcpy(f + 16, "Shad", 4), memcpy(f + 24, "Circ", 4);
    const uint16_t a[16] = { 0, 0x001F, 0x02E0 }, b[16] = { 0, 0x02E0, 0x7C00 };   /* see-through, red, green / green, blue */
    const uint8_t pa[] = { 0x10, 0x12 }, pb[] = { 0x21, 0x00 };
    size_t at = 32;
    od1_put32(f + 20, (uint32_t)at);
    at += od1_build_picture(f + at, 4, 1, pa, a);
    od1_put32(f + 28, (uint32_t)at);
    at += od1_build_picture(f + at, 2, 1, pb, b);
    od1_put32(f + 4, (uint32_t)at);
    return at;
}

/* a loading screen: "load", 640 x 240 at 16 bits; red where the photo is clean (x 81-558, lines 46-182), green around it (where "LOADING..." is) */
enum { OD1_LOAD_SIZE = 32 + 16 + 640 * 240 * 2 };
static inline size_t od1_build_load(uint8_t *f)
{
    memset(f, 0, 32 + 16);
    memcpy(f, "SHPP", 4), od1_put32(f + 4, OD1_LOAD_SIZE), od1_put32(f + 8, 1);
    memcpy(f + 16, "load", 4), od1_put32(f + 20, 32);
    uint8_t *at = f + 32;
    at[0] = 0x42;
    od1_put16(at + 4, 640), od1_put16(at + 6, 240);
    for (int y = 0; y < 240; y++)
        for (int x = 0; x < 640; x++)
            od1_put16(at + 16 + 2 * (y * 640 + x), x >= 81 && x < 559 && y >= 46 && y < 183 ? 0x001F : 0x02E0);
    return OD1_LOAD_SIZE;
}

#endif

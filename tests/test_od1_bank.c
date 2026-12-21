/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Over Drivin' PS1 pictures made into a car's bank (core/formats/od1_bank.c), on bytes the test builds. */
#include "formats/od1_bank.h"
#include "formats/shpi_build.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

/* a 4bpp picture at `at`: `w` x `h`, its pixels, then a CLUT block with `clut`; returns its length */
static size_t picture(uint8_t *at, int w, int h, const uint8_t *pixels, const uint16_t clut[16])
{
    const size_t stride = (size_t)((w + 3) / 4) * 2, len = 16 + stride * (size_t)h;
    at[0] = 0x40, at[1] = (uint8_t)len, at[2] = (uint8_t)(len >> 8);
    put16(at + 4, (unsigned)w), put16(at + 6, (unsigned)h);
    memcpy(at + 16, pixels, stride * (size_t)h);
    at[len] = 0x23;
    for (int i = 0; i < 16; i++) put16(at + len + 16 + 2 * i, clut[i]);
    return len + 16 + 32;
}

/* two pictures: "Shad" 4x1 with the indexes 0 1 2 1 and "Circ" 2x1 with 1 2 */
static size_t build(uint8_t *f)
{
    memset(f, 0, 512);
    memcpy(f, "SHPP", 4);
    put32(f + 8, 2);
    memcpy(f + 16, "Shad", 4), memcpy(f + 24, "Circ", 4);
    const uint16_t a[16] = { 0, 0x001F, 0x03E0 }, b[16] = { 0, 0x03E0, 0x7C00 };   /* see-through, red, green / green, blue */
    const uint8_t pa[] = { 0x10, 0x12 }, pb[] = { 0x21, 0x00 };
    size_t at = 32;
    put32(f + 20, (uint32_t)at);
    at += picture(f + at, 4, 1, pa, a);
    put32(f + 28, (uint32_t)at);
    at += picture(f + at, 2, 1, pb, b);
    put32(f + 4, (uint32_t)at);
    return at;
}

static void converts_the_pictures(void)
{
    uint8_t f[512], *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    const size_t size = build(f);
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 1);
    if (bank == NULL) return;
    ShpiDescEntry e[8];
    size_t count = 0;
    CHECK_EQ_INT(shpi_describe(bank, n, e, 8, &count, &err), 1);
    CHECK_EQ_INT(count, 3);
    CHECK(memcmp(e[0].name, "!PAL", 4) == 0);
    CHECK_EQ_INT(e[0].type, 0x24);
    CHECK(memcmp(e[1].name, "Shad", 4) == 0);
    CHECK_EQ_INT(e[1].width, 4);
    /* red is index 0, green 1; see-through 0xFF */
    CHECK_EQ_INT(e[1].data[0], 0xFF);
    CHECK_EQ_INT(e[1].data[1], 0);
    CHECK_EQ_INT(e[1].data[2], 1);
    CHECK_EQ_INT(e[1].data[3], 0);
    CHECK_EQ_INT(e[2].data[0], 1);   /* the same green as the other picture's */
    CHECK_EQ_INT(e[2].data[1], 2);
    CHECK_EQ_INT(e[0].data[0], 248);
    CHECK_EQ_INT(e[0].data[4], 248);
    CHECK_EQ_INT(e[0].data[8], 248);
    free(bank);
}

/* the disc has an empty picture (0x0) that polygons still name: it becomes one see-through pixel under that name */
static void an_empty_picture_is_see_through(void)
{
    uint8_t f[512] = { 0 }, *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    const uint16_t clut[16] = { 0, 0x001F };
    const uint8_t pixels[] = { 0x11, 0x11 };
    const char *names[3] = { "Shad", "J018", "Circ" };
    memcpy(f, "SHPP", 4);
    put32(f + 8, 3);
    size_t at = 40;
    for (int i = 0; i < 3; i++) {
        memcpy(f + 16 + 8 * i, names[i], 4), put32(f + 20 + 8 * i, (uint32_t)at);
        at += picture(f + at, i == 1 ? 0 : 4, i == 1 ? 0 : 1, pixels, clut);
    }
    CHECK_EQ_INT(od1_bank(f, at, &bank, &n, &err), 1);
    if (bank == NULL) return;
    ShpiDescEntry e[8];
    size_t count = 0;
    CHECK_EQ_INT(shpi_describe(bank, n, e, 8, &count, &err), 1);
    CHECK_EQ_INT(count, 4);
    CHECK(memcmp(e[2].name, "J018", 4) == 0);
    CHECK_EQ_INT(e[2].width, 1);
    CHECK_EQ_INT(e[2].height, 1);
    CHECK_EQ_INT(e[2].data[0], 0xFF);
    CHECK_EQ_INT(e[3].data[0], 0);   /* the pictures around it are as ever */
    free(bank);
}

static void refuses_what_is_not_a_bank(void)
{
    uint8_t f[512], *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    size_t size = build(f);
    CHECK_EQ_INT(od1_bank(f, 12, &bank, &n, &err), 0);
    f[0] = 'X';
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    build(f), put32(f + 8, 1000);
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    build(f), put32(f + 20, 9999);
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    build(f), f[32] = 0x41;                          /* 8bpp */
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    build(f);
    CHECK_EQ_INT(od1_bank(f, size - 10, &bank, &n, &err), 0);   /* the last picture's colours are cut */
    CHECK(bank == NULL);
}

int main(void)
{
    converts_the_pictures();
    an_empty_picture_is_see_through();
    refuses_what_is_not_a_bank();
    return TEST_REPORT();
}

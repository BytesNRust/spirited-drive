/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Over Drivin' PS1 dashboard put back together from its pieces (core/formats/od1_dash.c), on bytes the test builds. */
#include "formats/od1_dash.h"
#include "od1_fixtures.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* sh01 (2x1: red, see-through) at 0,0; sh02 (2x1: green, black) at 2,1; ster (2x1: blue, red): the wheel's left half */
static size_t build_dash(uint8_t *f)
{
    const uint16_t a[16] = { 0, 0x001F }, b[16] = { 0, 0x02E0, 0x8000 }, c[16] = { 0, 0x7C00, 0x001F };
    const uint8_t pa[] = { 0x01, 0x00 }, pb[] = { 0x21, 0x00 }, pc[] = { 0x21, 0x00 };
    const struct { const char *name; const uint8_t *pixels; const uint16_t *clut; int x, y; } in[] = {
        { "sh01", pa, a, 0, 0 }, { "sh02", pb, b, 2, 1 }, { "ster", pc, c, 0, 0 } };
    memset(f, 0, 1024);
    memcpy(f, "SHPP", 4);
    od1_put32(f + 8, 3);
    size_t at = 40;
    for (int i = 0; i < 3; i++) {
        memcpy(f + 16 + 8 * i, in[i].name, 4), od1_put32(f + 20 + 8 * i, (uint32_t)at);
        const size_t n = od1_build_picture(f + at, 2, 1, in[i].pixels, in[i].clut);
        od1_put16(f + at + 8, (unsigned)in[i].x), od1_put16(f + at + 10, (unsigned)in[i].y);
        at += n;
    }
    od1_put32(f + 4, (uint32_t)at);
    return at;
}

static void puts_the_pieces_in_their_places(void)
{
    uint8_t f[1024];
    const size_t size = build_dash(f);
    ExchangeError err = { { 0 } };
    Od1Dash *d = malloc(sizeof *d);
    CHECK_EQ_INT(od1_dash_compose(f, size, d, &err), 1);
    CHECK_EQ_INT(d->board[0], 0x801F);
    CHECK_EQ_INT(d->board[1], 0);                       /* see-through */
    CHECK_EQ_INT(d->board[OD1_BOARD_W + 2], 0x82E0);
    CHECK_EQ_INT(d->board[OD1_BOARD_W + 3], 0x8000);    /* black that is not see-through */
    CHECK_EQ_INT(d->board[2], 0);
    free(d);
}

static void the_wheel_is_its_half_and_its_mirror(void)
{
    uint8_t f[1024];
    const size_t size = build_dash(f);
    ExchangeError err = { { 0 } };
    Od1Dash *d = malloc(sizeof *d);
    CHECK_EQ_INT(od1_dash_compose(f, size, d, &err), 1);
    CHECK_EQ_INT(d->wheel_w, 4);
    CHECK_EQ_INT(d->wheel_h, 1);
    CHECK_EQ_INT(d->wheel[0], 0xFC00);
    CHECK_EQ_INT(d->wheel[1], 0x801F);
    CHECK_EQ_INT(d->wheel[2], 0x801F);
    CHECK_EQ_INT(d->wheel[3], 0xFC00);
    free(d);
}

/* the disc keeps the wheel in 8 bits a pixel, with 256 colours */
static void an_8bpp_wheel_is_read(void)
{
    uint8_t f[2048];
    size_t at = build_dash(f);
    od1_put32(f + 36, (uint32_t)at);   /* 'ster', the third entry, now this one */
    uint8_t *t = f + at;
    memset(t, 0, 16 + 2 + 16 + 512);
    t[0] = 0x41, t[1] = 18;
    od1_put16(t + 4, 2), od1_put16(t + 6, 1);
    t[16] = 200, t[17] = 0;
    t[18] = 0x23;
    od1_put16(t + 22, 256);
    od1_put16(t + 34 + 2 * 200, 0x02E0);
    at += 16 + 2 + 16 + 512;
    od1_put32(f + 4, (uint32_t)at);
    ExchangeError err = { { 0 } };
    Od1Dash *d = malloc(sizeof *d);
    CHECK_EQ_INT(od1_dash_compose(f, at, d, &err), 1);
    CHECK_EQ_INT(d->wheel_w, 4);
    CHECK_EQ_INT(d->wheel[0], 0x82E0);
    CHECK_EQ_INT(d->wheel[1], 0);
    free(d);
}

static void a_bank_without_the_pieces_is_refused(void)
{
    uint8_t f[512];
    const size_t size = od1_build_psh(f);
    ExchangeError err = { { 0 } };
    Od1Dash *d = malloc(sizeof *d);
    CHECK_EQ_INT(od1_dash_compose(f, size, d, &err), 0);
    CHECK(strstr(err.message, "dashboard") != NULL);
    free(d);
}

int main(void)
{
    puts_the_pieces_in_their_places();
    the_wheel_is_its_half_and_its_mirror();
    an_8bpp_wheel_is_read();
    a_bank_without_the_pieces_is_refused();
    return TEST_REPORT();
}

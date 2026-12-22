/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Over Drivin' PS1 dashboard put back together from its pieces (core/formats/od1_dash.c), on bytes the test builds. */
#include "formats/od1_dash.h"
#include "od1_fixtures.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* sh01 (2x1: red, see-through) at 0,0; sh02 (2x1: green, black) at 2,1; ster (2x1: blue, red): the wheel's left half */
static size_t build_dash_with(uint8_t *f, int pillar_w, int pillar_h, const uint8_t *pd)
{
    const uint16_t a[16] = { 0, 0x001F }, b[16] = { 0, 0x02E0, 0x8000 }, c[16] = { 0, 0x7C00, 0x001F };
    const uint8_t pa[] = { 0x01, 0x00 }, pb[] = { 0x21, 0x00 }, pc[] = { 0x21, 0x00 };
    const struct { const char *name; const uint8_t *pixels; const uint16_t *clut; int x, y; } in[] = {
        { "sh01", pa, a, 0, 0 }, { "sh02", pb, b, 2, 1 }, { "ster", pc, c, 0, 0 },
        { "pila", pd, a, 265, 32 }, { "topp", pb, b, 0, 0 }, { "mirr", pa, a, -8, 31 } };
    memset(f, 0, 1024);
    memcpy(f, "SHPP", 4);
    od1_put32(f + 8, 6);
    size_t at = 64;
    for (int i = 0; i < 6; i++) {
        memcpy(f + 16 + 8 * i, in[i].name, 4), od1_put32(f + 20 + 8 * i, (uint32_t)at);
        const int pillar = i == 3;
        const size_t n = od1_build_picture(f + at, pillar ? pillar_w : 2, pillar ? pillar_h : 1, in[i].pixels, in[i].clut);
        od1_put16(f + at + 8, (unsigned)in[i].x), od1_put16(f + at + 10, (unsigned)in[i].y);
        at += n;
    }
    od1_put32(f + 4, (uint32_t)at);
    return at;
}

/* the same with an upright pillar, 1x2 */
static size_t build_dash(uint8_t *f)
{
    static const uint8_t upright[] = { 0x01, 0x00, 0x01, 0x00 };
    return build_dash_with(f, 1, 2, upright);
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

/* a place is signed: what falls left of the board or above it is left out */
static void a_piece_left_of_or_above_the_board_is_cut(void)
{
    uint8_t f[1024];
    const size_t size = build_dash(f);
    uint8_t *second = f + f[28] + 256 * f[29];          /* sh02's picture, from the bank's table */
    ExchangeError err = { { 0 } };
    Od1Dash *d = malloc(sizeof *d);
    od1_put16(second + 8, 0xFFFF), od1_put16(second + 10, 0);        /* -1, 0 */
    CHECK_EQ_INT(od1_dash_compose(f, size, d, &err), 1);
    CHECK_EQ_INT(d->board[0], 0x8000);                  /* its second pixel; the first is off the board */
    od1_put16(second + 8, 0), od1_put16(second + 10, 0xFFFF);        /* 0, -1 */
    CHECK_EQ_INT(od1_dash_compose(f, size, d, &err), 1);
    CHECK_EQ_INT(d->board[0], 0x801F);                  /* sh01 alone */
    CHECK_EQ_INT(d->board[1], 0);
    free(d);
}

/* the pillar, the roof's tile and the mirror's frame have their places on the screen, not on the board; a place may be left of it */
static void the_pieces_of_the_windscreen_are_read(void)
{
    uint8_t f[1024];
    const size_t size = build_dash(f);
    ExchangeError err = { { 0 } };
    Od1Dash *d = malloc(sizeof *d);
    CHECK_EQ_INT(od1_dash_compose(f, size, d, &err), 1);
    CHECK(d->pillar.w == 1 && d->pillar.h == 2 && d->pillar.x == 265 && d->pillar.y == 32 && d->pillar.pixels[0] == 0x801F);
    CHECK(d->roof.w == 2 && d->roof.x == 0 && d->roof.y == 0 && d->roof.pixels[1] == 0x8000);
    CHECK(d->mirror.w == 2 && d->mirror.x == -8 && d->mirror.y == 31);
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

/* 2 x 1: red, green, drawn at twice the size */
static void a_piece_is_drawn_twice_the_size(void)
{
    const uint16_t src[2] = { 0x801F, 0x83E0 };
    uint8_t rgba[6 * 3 * 4] = { 0 };
    od1_dash_draw(rgba, 6, 3, src, 2, 1, 2, 1, 1);
    const uint8_t red[4] = { 248, 0, 0, 255 }, green[4] = { 0, 248, 0, 255 };
    CHECK_MEM(rgba + 4 * (6 + 1), red, 4);
    CHECK_MEM(rgba + 4 * (12 + 2), red, 4);
    CHECK_MEM(rgba + 4 * (6 + 3), green, 4);
    CHECK_EQ_INT(rgba[3], 0);
    CHECK_EQ_INT(rgba[4 * (6 + 5) + 3], 0);
}

/* a half turn swaps the ends; a quarter turn to the right puts the left end on top; a see-through pixel leaves what is under it */
static void a_wheel_is_turned_about_its_centre(void)
{
    const uint16_t src[3] = { 0x801F, 0, 0x83E0 };
    uint8_t rgba[5 * 5 * 4] = { 0 };
    od1_dash_draw_turned(rgba, 5, 5, src, 3, 1, 1, 2, 2, 180);
    CHECK_EQ_INT(rgba[4 * (10 + 1) + 1], 248);   /* green on the left */
    CHECK_EQ_INT(rgba[4 * (10 + 3)], 248);       /* red on the right */
    CHECK_EQ_INT(rgba[4 * (10 + 2) + 3], 0);
    memset(rgba, 0, sizeof rgba);
    od1_dash_draw_turned(rgba, 5, 5, src, 3, 1, 1, 2, 2, 90);
    CHECK_EQ_INT(rgba[4 * (5 + 2)], 248);        /* red on top */
    CHECK_EQ_INT(rgba[4 * (15 + 2) + 1], 248);   /* green below */
}

/* one car's pillar is stored with its rows as columns: wider than it is tall, unlike any pillar */
static void a_pillar_stored_on_its_side_is_stood_up(void)
{
    static const uint8_t lying[] = { 0x01, 0x00, 0x11, 0x00 };   /* 3x2: red, -, - / red, red, - */
    uint8_t f[1024];
    const size_t size = build_dash_with(f, 3, 2, lying);
    ExchangeError err = { { 0 } };
    Od1Dash *d = malloc(sizeof *d);
    CHECK_EQ_INT(od1_dash_compose(f, size, d, &err), 1);
    CHECK_EQ_INT(d->pillar.w, 2);
    CHECK_EQ_INT(d->pillar.h, 3);
    CHECK_EQ_INT(d->pillar.pixels[0], 0x801F);
    CHECK_EQ_INT(d->pillar.pixels[1], 0x801F);
    CHECK_EQ_INT(d->pillar.pixels[2], 0);
    CHECK_EQ_INT(d->pillar.pixels[3], 0x801F);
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
    a_piece_left_of_or_above_the_board_is_cut();
    the_wheel_is_its_half_and_its_mirror();
    the_pieces_of_the_windscreen_are_read();
    an_8bpp_wheel_is_read();
    a_pillar_stored_on_its_side_is_stood_up();
    a_piece_is_drawn_twice_the_size();
    a_wheel_is_turned_about_its_centre();
    a_bank_without_the_pieces_is_refused();
    return TEST_REPORT();
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/od1_dash.h"

#include "formats/od1_bank.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PIECES_MOST = 99 };

static void place(const Od1Picture *p, uint16_t *board)
{
    for (int y = p->y < 0 ? -p->y : 0; y < p->h && p->y + y < OD1_BOARD_H; y++)
        for (int x = p->x < 0 ? -p->x : 0; x < p->w && p->x + x < OD1_BOARD_W; x++)
            board[(p->y + y) * OD1_BOARD_W + p->x + x] = p->pixels[y * p->w + x];
}

static int wheel_of(const Od1Picture *half, Od1Dash *out)
{
    if (2 * half->w > OD1_WHEEL_MOST || half->h > OD1_WHEEL_MOST) return 0;
    out->wheel_w = 2 * half->w, out->wheel_h = half->h;
    for (int y = 0; y < half->h; y++)
        for (int x = 0; x < half->w; x++) {
            const uint16_t colour = half->pixels[y * half->w + x];
            out->wheel[y * out->wheel_w + x] = out->wheel[y * out->wheel_w + out->wheel_w - 1 - x] = colour;
        }
    return 1;
}

/* rows as columns: the S54B's pillar is stored so, wider than it is tall (rows and columns swapped, it meets the pillar on its board) */
static void stand_up(Od1Part *part, const uint16_t *pixels, int w, int h)
{
    part->w = h, part->h = w;
    for (int y = 0; y < w; y++)
        for (int x = 0; x < h; x++) part->pixels[y * h + x] = pixels[x * w + y];
}

/* a piece the bank may lack; one too big is left out */
static void part_of(const uint8_t *psh, size_t size, const char name[4], Od1Part *out)
{
    ExchangeError why = { { 0 } };
    Od1Picture p;
    if (!od1_picture(psh, size, name, &p, &why)) return;
    if ((size_t)p.w * (size_t)p.h <= OD1_PART_MOST) {
        out->w = p.w, out->h = p.h, out->x = p.x, out->y = p.y;
        memcpy(out->pixels, p.pixels, (size_t)p.w * (size_t)p.h * sizeof out->pixels[0]);
    }
    free(p.pixels);
}

int od1_dash_compose(const uint8_t *psh, size_t size, Od1Dash *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    ExchangeError why = { { 0 } };
    Od1Picture p;
    int pieces = 0;
    for (int i = 1; i <= PIECES_MOST; i++) {
        char name[8];
        snprintf(name, sizeof name, "sh%02d", i);
        if (!od1_picture(psh, size, name, &p, &why)) break;
        place(&p, out->board), pieces++;
        free(p.pixels);
    }
    if (pieces == 0 || !od1_picture(psh, size, "ster", &p, &why)) return exchange_fail(err, "not a dashboard: it lacks its pieces or its wheel"), 0;
    const int fits = wheel_of(&p, out);
    free(p.pixels);
    part_of(psh, size, "pila", &out->pillar);
    if (out->pillar.w > out->pillar.h) {
        const Od1Part lying = out->pillar;
        stand_up(&out->pillar, lying.pixels, lying.w, lying.h);
    }
    part_of(psh, size, "topp", &out->roof);
    part_of(psh, size, "mirr", &out->mirror);
    return fits ? 1 : (exchange_fail(err, "a dashboard whose wheel is too big"), 0);
}

/* one pixel of BGR555 as opaque RGBA */
static void put(uint8_t *rgba, uint16_t colour)
{
    for (int c = 0; c < 3; c++) rgba[c] = (uint8_t)(((colour >> (5 * c)) & 31) << 3);
    rgba[3] = 255;
}

void od1_dash_draw(uint8_t *rgba, int w, int h, const uint16_t *src, int sw, int sh, int scale, int x, int y)
{
    for (int row = y < 0 ? -y : 0; row < sh * scale && y + row < h; row++)
        for (int col = x < 0 ? -x : 0; col < sw * scale && x + col < w; col++) {
            const uint16_t colour = src[row / scale * sw + col / scale];
            if (colour != 0) put(rgba + 4 * ((size_t)(y + row) * (size_t)w + (size_t)(x + col)), colour);
        }
}

void od1_dash_draw_turned(uint8_t *rgba, int w, int h, const uint16_t *src, int sw, int sh, double scale, int cx, int cy, int degrees)
{
    const double angle = degrees * 3.14159265358979323846 / 180.0, cosine = cos(angle), sine = sin(angle);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            /* from the middle of the drawn pixel, turned back to the piece */
            const double dx = x - cx, dy = y - cy;
            const double u = (dx * cosine + dy * sine) / scale + (sw - 1) / 2.0, v = (dy * cosine - dx * sine) / scale + (sh - 1) / 2.0;
            const long col = lround(u), row = lround(v);
            if (col < 0 || col >= sw || row < 0 || row >= sh || src[row * sw + col] == 0) continue;
            put(rgba + 4 * ((size_t)y * (size_t)w + (size_t)x), src[row * sw + col]);
        }
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/od1_dash.h"

#include "formats/od1_bank.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PIECES_MOST = 99 };

static void place(const Od1Picture *p, uint16_t *board)
{
    for (int y = 0; y < p->h && p->y + y < OD1_BOARD_H; y++)
        for (int x = 0; x < p->w && p->x + x < OD1_BOARD_W; x++)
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
    return fits ? 1 : (exchange_fail(err, "a dashboard whose wheel is too big"), 0);
}

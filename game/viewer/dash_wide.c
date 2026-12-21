#include "game/viewer/dash_wide.h"

#include "game/sys/palette.h"

#include <stdlib.h>
#include <string.h>

enum { ART_BYTES = DASH_WIDE_W * DASH_WIDE_H * 4, SEE_NOTHING = 6, SEE_ALL = 250 };

int dash_wide_take(DashWide *d, const uint8_t *rgba)
{
    dash_wide_free(d);
    d->rgba = malloc(ART_BYTES);
    d->index = malloc(DASH_WIDE_W * DASH_WIDE_H);
    if (d->rgba == NULL || d->index == NULL) {
        dash_wide_free(d);
        return 0;
    }
    memcpy(d->rgba, rgba, ART_BYTES);
    return 1;
}

void dash_wide_free(DashWide *d)
{
    free(d->rgba);
    free(d->index);
    d->rgba = d->index = NULL;
    d->made = 0;
}

static int cube_at(int r, int g, int b) { return ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3); }

void dash_wide_colours(DashWide *d, const uint8_t palette[768], const uint8_t usable[256])
{
    if (d->rgba == NULL || (d->made && memcmp(d->palette, palette, sizeof d->palette) == 0)) return;
    memcpy(d->palette, palette, sizeof d->palette);
    for (int i = 0; i < 32 * 32 * 32; i++) {
        const int r = i >> 10, g = (i >> 5) & 31, b = i & 31;
        d->cube[i] = (uint8_t)palette_nearest(palette, usable, (r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2));
    }
    for (int i = 0; i < DASH_WIDE_W * DASH_WIDE_H; i++) {
        const uint8_t *p = d->rgba + (size_t)i * 4;
        d->index[i] = d->cube[cube_at(p[0], p[1], p[2])];
    }
    d->made = 1;
}

/* the art's pixel under the frame's (x, y); -1 outside the art */
static int under(int x, int y, int width, int drop)
{
    const int ax = x + (DASH_WIDE_W - width) / 2, ay = y + DASH_WIDE_Y - drop;
    return ax >= 0 && ax < DASH_WIDE_W && ay >= 0 && ay < DASH_WIDE_H ? ay * DASH_WIDE_W + ax : -1;
}

void dash_wide_rows(const DashWide *d, uint8_t *canvas, int width, int drop, uint8_t key, int top, int bottom)
{
    if (!d->made) return;
    for (int y = top; y < bottom; y++) {
        uint8_t *const row = canvas + (size_t)y * (size_t)width;
        for (int x = 0; x < width; x++) {
            const int at = under(x, y, width, drop);
            if (at < 0) continue;
            const uint8_t *q = d->rgba + (size_t)at * 4;
            const int a = q[3];
            if (a < SEE_NOTHING) continue;
            if (a >= SEE_ALL) row[x] = d->index[at];
            else if (row[x] == key) {
                if (a >= 128) row[x] = d->index[at];
            } else {
                const uint8_t *p = d->palette + 3 * row[x];
                row[x] = d->cube[cube_at((q[0] * a + p[0] * (255 - a)) / 255, (q[1] * a + p[1] * (255 - a)) / 255, (q[2] * a + p[2] * (255 - a)) / 255)];
            }
        }
    }
}

void dash_wide_class_rows(const DashWide *d, uint8_t *classes, int width, int drop, uint8_t cls, int top, int bottom)
{
    if (d->rgba == NULL) return;
    for (int y = top; y < bottom; y++)
        for (int x = 0; x < width; x++) {
            const int at = under(x, y, width, drop);
            if (at >= 0 && d->rgba[(size_t)at * 4 + 3] >= 128) classes[(size_t)y * (size_t)width + x] = cls;
        }
}

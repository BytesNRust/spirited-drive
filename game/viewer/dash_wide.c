#include "game/viewer/dash_wide.h"

#include "game/sys/palette.h"

#include <stdio.h>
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

/* the art's pixel `at` over *px; `clear` (the frame shows the 3D there) is not blended: covered from half the alpha up */
static void over(const DashWide *d, uint8_t *px, int at, int clear)
{
    const uint8_t *q = d->rgba + (size_t)at * 4;
    const int a = q[3];
    if (a < SEE_NOTHING) return;
    if (a >= SEE_ALL || clear) {
        if (a >= 128) *px = d->index[at];
        return;
    }
    const uint8_t *p = d->palette + 3 * *px;
    *px = d->cube[cube_at((q[0] * a + p[0] * (255 - a)) / 255, (q[1] * a + p[1] * (255 - a)) / 255, (q[2] * a + p[2] * (255 - a)) / 255)];
}

void dash_wide_rows(const DashWide *d, uint8_t *canvas, int width, int drop, uint8_t key, int top, int bottom)
{
    if (!d->made) return;
    for (int y = top; y < bottom; y++) {
        uint8_t *const row = canvas + (size_t)y * (size_t)width;
        for (int x = 0; x < width; x++) {
            const int at = under(x, y, width, drop);
            if (at >= 0) over(d, row + x, at, row[x] == key);
        }
    }
}

void dash_wide_grab(const DashWide *d, uint8_t *out, int x, int y, int w, int h, int width, int drop)
{
    if (!d->made) return;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const int at = under(x + i, y + j, width, drop);
            if (at >= 0) over(d, out + j * w + i, at, 0);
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

int dash_wide_mirror_read(const char *text, size_t size, int *x, int *top, int *w)
{
    for (size_t i = 0; i < size; i++) {
        if (i != 0 && text[i - 1] != '\n') continue;
        char line[64];
        const size_t n = size - i < sizeof line - 1 ? size - i : sizeof line - 1;
        memcpy(line, text + i, n);
        line[n] = '\0';
        line[strcspn(line, "\r\n")] = '\0';
        int a = 0, b = 0, c = 0;
        if (sscanf(line, "mirror=%d %d %d", &a, &b, &c) >= 2) {
            *x = a, *top = b, *w = c > 0 && c <= DASH_WIDE_W ? c : 0;
            return 1;
        }
    }
    return 0;
}

static int kept(int v, int most) { return v > most ? (most > 0 ? most : 0) : v < 0 ? 0 : v; }

void dash_wide_mirror_at(int x, int top, int width, int drop, int mirror_w, int *out_x, int *out_y)
{
    *out_x = kept(x - (DASH_WIDE_W - width) / 2 - mirror_w / 2, width - mirror_w);
    *out_y = kept(top - DASH_WIDE_Y + drop, DASH_WIDE_H);
}

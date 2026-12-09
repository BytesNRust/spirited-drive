/* port (owner 2026-12-06): see card_overlay.h. */
#include "game/frontend/card_overlay.h"

#include "game/sys/palette.h"

#include <string.h>

/* the strip's colour at the edge: the dark grey of the multiplayer tiles' band (net_tile_art.c) */
enum { EDGE_R = 18, EDGE_G = 14, EDGE_B = 10 };

/* the tables (one per level: each colour mixed toward the edge's grey and moved to the usable one nearest it) are made for a palette once, and
 * again when the palette changes: a card is drawn every frame it is up */
static struct {
    int ready;
    uint8_t pal[768], usable[256];
    uint8_t lut[CARD_ALPHA_STEPS + 1][256];
} cache;

static void tables(const uint8_t pal[768], const uint8_t usable[256])
{
    if (cache.ready && memcmp(cache.pal, pal, 768) == 0 && memcmp(cache.usable, usable, 256) == 0) return;
    for (int s = 0; s <= CARD_ALPHA_STEPS; s++)
        for (int c = 0; c < 256; c++)
            cache.lut[s][c] = (uint8_t)palette_nearest(pal, usable, (pal[3 * c] * (CARD_ALPHA_STEPS - s) + EDGE_R * s) / CARD_ALPHA_STEPS,
                                                       (pal[3 * c + 1] * (CARD_ALPHA_STEPS - s) + EDGE_G * s) / CARD_ALPHA_STEPS,
                                                       (pal[3 * c + 2] * (CARD_ALPHA_STEPS - s) + EDGE_B * s) / CARD_ALPHA_STEPS);
    memcpy(cache.pal, pal, 768);
    memcpy(cache.usable, usable, 256);
    cache.ready = 1;
}

int card_overlay_below(int is_car) { return is_car ? CARD_BELOW_CAR : CARD_BELOW_OTHER; }
int card_overlay_base(int y, int h, int below) { return y + h - 1 - below; }
int card_overlay_floor(int y, int h, int below, int cap) { return card_overlay_base(y, h, below) - cap; }
int card_strip_height(int lines) { return lines <= 0 ? 0 : lines * CARD_LINE + 2 * CARD_EDGE_GAP; }

static int ink_row(const uint8_t *px, int stride, const uint8_t pal[768], int x0, int x1, int row)
{
    int n = 0;
    for (int i = x0; i < x1; i++) {
        const uint8_t p = px[(size_t)row * stride + i];
        n += pal[3 * p] >= 222 && pal[3 * p + 1] <= 24 && pal[3 * p + 2] <= 24;
    }
    return n;
}

int card_overlay_find_below(const uint8_t *px, int stride, int rows, const uint8_t pal[768], int x, int y, int w, int h, int fallback, int *cap)
{
    *cap = CARD_CAP_H;
    if (px == NULL || w <= 0 || h <= 0) return fallback;
    const int x0 = x < 0 ? 0 : x, x1 = x + w > stride ? stride : x + w;
    for (int below = 0; below < CARD_FIND_H; below++) {
        const int row = y + h - 1 - below;
        if (row < 0 || row >= rows) continue;
        if (ink_row(px, stride, pal, x0, x1, row) >= 3) {
            int top = row;   /* the capitals' first row: the last above with red, the picture's own reds apart */
            while (top - 1 >= y && top - 1 > row - CARD_CAP_H - 3 && ink_row(px, stride, pal, x0, x1, top - 1) >= 3) top--;
            *cap = row - top + 1;
            return below;
        }
    }
    return fallback;
}

int card_overlay_below_of(int is_car, int baked, const uint8_t *px, int stride, int rows, const uint8_t pal[768], int x, int y, int w, int h, int *cap)
{
    const int fallback = card_overlay_below(is_car);
    *cap = CARD_CAP_H;
    return !is_car && baked ? card_overlay_find_below(px, stride, rows, pal, x, y, w, h, fallback, cap) : fallback;
}

/* the strip's level at column `i` of a card from `x`, `w` wide: all of it at either edge, none at the centre */
static int across(int i, int x, int w)
{
    const int edge = i - x < x + w - 1 - i ? i - x : x + w - 1 - i, half = (w - 1) / 2;
    return half <= 0 || edge >= half ? 0 : CARD_ALPHA_STEPS * (half - edge) / half;
}

void card_overlay_paint(uint8_t *px, int stride, int rows, const uint8_t pal[768], const uint8_t usable[256], int x, int y, int w, int h, int below, int cap, int left_lines, int right_lines)
{
    const int strips[2] = { card_strip_height(left_lines), card_strip_height(right_lines) };
    if (px == NULL || w <= 0 || h <= 0 || (strips[0] == 0 && strips[1] == 0)) return;
    tables(pal, usable);
    const int x0 = x < 0 ? 0 : x, x1 = x + w > stride ? stride : x + w;
    const int floor_row = card_overlay_floor(y, h, below, cap);
    const int mid = x + w / 2;   /* the columns before it are the left side's */
    for (int side = 0; side < 2; side++) {   /* each side has its own strip, drawn only where that side has a badge line */
        const int strip = strips[side], from = side == 0 ? x0 : (mid > x0 ? mid : x0), to = side == 0 ? (mid < x1 ? mid : x1) : x1;
        for (int up = 0; up < strip; up++) {   /* 0 on the floor row, strip - 1 on the top one */
            const int row = floor_row - up;
            if (row < 0 || row >= rows || row < y) continue;
            const int near = up < strip - 1 - up ? up : strip - 1 - up;   /* rows from the strip's nearer end */
            const int fade = near >= CARD_FEATHER ? CARD_FEATHER + 1 : near + 1;
            uint8_t *const line = px + (size_t)row * stride;
            for (int i = from; i < to; i++) {
                const int level = across(i, x, w) * fade / (CARD_FEATHER + 1);
                if (level > 0) line[i] = cache.lut[level][line[i]];
            }
        }
    }
}

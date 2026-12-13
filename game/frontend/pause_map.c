#include "game/frontend/pause_map.h"

#include "formats/shape_bank.h"
#include "formats/shpi_build.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MARGIN = 20, ROAD_RADIUS = 1, DOT_RADIUS = 4, STAGE_TAIL = 45,   /* a stage ends 181 nodes before its last */
       PALETTE_TYPE_8_BIT = 0x24, PALETTE_AT = 0x10, TRANSPARENT = 255 };

int pause_map_layout(PauseMap *out, const Tri *tri, int mirrored)
{
    static int32_t x[RACE_MENU_POINTS], z[RACE_MENU_POINTS];
    int count = (int)(tri->node_count / 4);
    if (count > RACE_MENU_POINTS) count = RACE_MENU_POINTS;
    if (count < 2) return 0;
    int32_t left = INT32_MAX, right = INT32_MIN, bottom = INT32_MAX, top = INT32_MIN;
    for (int i = 0; i < count; i++) {
        TriNode n;
        if (tri_node(tri, (uint32_t)i * 4, &n) != TRI_OK) return 0;
        x[i] = mirrored ? -n.position.x : n.position.x, z[i] = n.position.z;
        if (x[i] < left) left = x[i];
        if (x[i] > right) right = x[i];
        if (z[i] < bottom) bottom = z[i];
        if (z[i] > top) top = z[i];
    }
    const double width = (double)right - left, height = (double)top - bottom;
    if (width <= 0 && height <= 0) return 0;
    const double sx = width > 0 ? (PAUSE_MAP_W - 2 * MARGIN) / width : HUGE_VAL,
                 sz = height > 0 ? (PAUSE_MAP_H - 2 * MARGIN) / height : HUGE_VAL, scale = sx < sz ? sx : sz;
    const double mid_x = ((double)right + left) / 2, mid_z = ((double)top + bottom) / 2;
    for (int i = 0; i < count; i++) {
        const long px = lround(PAUSE_MAP_X + PAUSE_MAP_W / 2 + (x[i] - mid_x) * scale);
        const long py = lround(PAUSE_MAP_Y + PAUSE_MAP_H / 2 - (z[i] - mid_z) * scale);
        out->points[i][0] = (int16_t)px, out->points[i][1] = (int16_t)-py;
    }
    out->map = (RaceMenuMap){ (const int16_t (*)[2])out->points, (int16_t)count, 1 };
    return 1;
}

/* the palette's nearest index to r, g, b (8-bit); TRANSPARENT is not taken */
static uint8_t nearest(const uint8_t *pal, int eight_bit, int r, int g, int b)
{
    int best = 0;
    long least = -1;
    for (int i = 0; i < TRANSPARENT; i++) {
        const int shift = eight_bit ? 0 : 2;
        const long dr = (pal[3 * i] << shift) - r, dg = (pal[3 * i + 1] << shift) - g, db = (pal[3 * i + 2] << shift) - b;
        const long d = dr * dr + dg * dg + db * db;
        if (least < 0 || d < least) least = d, best = i;
    }
    return (uint8_t)best;
}

static void disc(uint8_t *pixels, int cx, int cy, int radius, uint8_t colour)
{
    for (int y = cy - radius; y <= cy + radius; y++)
        for (int x = cx - radius; x <= cx + radius; x++)
            if (x >= 0 && x < PAUSE_MAP_W && y >= 0 && y < PAUSE_MAP_H
                && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= radius * radius + radius / 2)
                pixels[y * PAUSE_MAP_W + x] = colour;
}

static void road(uint8_t *pixels, const PauseMap *m, int from, int to, uint8_t colour)
{
    const int ax = m->points[from][0] - PAUSE_MAP_X, ay = -m->points[from][1] - PAUSE_MAP_Y;
    const int bx = m->points[to][0] - PAUSE_MAP_X, by = -m->points[to][1] - PAUSE_MAP_Y;
    const int steps = abs(bx - ax) > abs(by - ay) ? abs(bx - ax) : abs(by - ay);
    for (int i = 0; i <= steps; i++)
        disc(pixels, ax + (steps ? (bx - ax) * i / steps : 0), ay + (steps ? (by - ay) * i / steps : 0), ROAD_RADIUS, colour);
}

static void dot(uint8_t *pixels, const PauseMap *m, int at, uint8_t colour)
{
    disc(pixels, m->points[at][0] - PAUSE_MAP_X, -m->points[at][1] - PAUSE_MAP_Y, DOT_RADIUS, colour);
}

int pause_map_bank(const PauseMap *map, int circuit, const uint8_t *art, size_t art_size, uint8_t **bank, size_t *size)
{
    if (art == NULL || !shape_bank_valid(art, art_size) || map->map.count < 2) return 0;
    const uint8_t *pal = shape_bank_find((uint8_t *)art, (const uint8_t *)"!pal");
    if (pal == NULL) return 0;
    const int eight_bit = pal[0] == PALETTE_TYPE_8_BIT;
    uint8_t *pixels = malloc((size_t)PAUSE_MAP_W * PAUSE_MAP_H);
    if (pixels == NULL) return 0;
    const uint8_t *colours = pal + PALETTE_AT;
    const uint8_t black = nearest(colours, eight_bit, 0, 0, 0), ground = nearest(colours, eight_bit, 24, 40, 40),
                  red = nearest(colours, eight_bit, 230, 0, 0), white = nearest(colours, eight_bit, 255, 255, 255);
    memset(pixels, black, (size_t)PAUSE_MAP_W * PAUSE_MAP_H);
    for (int y = 2; y < PAUSE_MAP_H - 2; y++) memset(pixels + (size_t)y * PAUSE_MAP_W + 2, ground, PAUSE_MAP_W - 4);
    const int count = map->map.count;
    for (int i = 0; i + 1 < count; i++) road(pixels, map, i, i + 1, red);
    if (circuit) road(pixels, map, count - 1, 0, red);
    dot(pixels, map, 0, white);
    if (!circuit && count > STAGE_TAIL + 1) dot(pixels, map, count - 1 - STAGE_TAIL, white);

    static uint8_t own[SHPI_PALETTE_BYTES];
    memcpy(own, colours, SHPI_PALETTE_BYTES);
    ShpiDescEntry e[2] = { { { 0 }, 0, 0, 0, { 0 }, NULL, NULL, 0, 0, 0, NULL, 0 } };
    memcpy(e[0].name, "!pal", 4);
    e[0].type = pal[0], e[0].width = 256, e[0].height = 3, e[0].data = own, e[0].block_size = SHPI_BLOCK_AUTO;
    memcpy(e[1].name, "0000", 4);
    e[1].type = 0x7b, e[1].width = PAUSE_MAP_W, e[1].height = PAUSE_MAP_H, e[1].data = pixels, e[1].block_size = SHPI_BLOCK_AUTO;
    e[1].misc[2] = PAUSE_MAP_X, e[1].misc[3] = PAUSE_MAP_Y, e[1].dir_index = 1;
    ExchangeError err;
    const int ok = shpi_build(e, 2, bank, size, &err);
    free(pixels);
    return ok;
}

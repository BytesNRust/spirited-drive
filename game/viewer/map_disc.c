#include "game/viewer/map_disc.h"

#include "game/race/hud_map.h"
#include "game/viewer/layer_compose.h"

#include <math.h>
#include <stdlib.h>

enum { FEATHER = 6, ALPHA = 19661 };   /* the edge's softness in the layer's pixels; 30 % in 1/65536 */

typedef struct {
    uint16_t alpha;          /* 1/65536 */
    uint8_t r, g, b;         /* the dark blue at the centre, black at the rim */
} DiscPixel;

typedef struct {
    const uint8_t *map;
    int map_w, map_h, map_x, map_y, scale;
    int size, left, top;     /* the table's side in frame pixels, and where it lies in the frame */
    const DiscPixel *table;
} Disc;

/* the circle's alpha and colour for one scale, made once */
static const DiscPixel *disc_table(int scale, int size)
{
    static DiscPixel *table;
    static int made;
    if (made == scale) return table;
    DiscPixel *next = realloc(table, (size_t)size * (size_t)size * sizeof *next);
    if (next == NULL) return NULL;
    table = next, made = scale;
    const float radius = (float)(HUD_MAP_DISC_R * scale), feather = (float)(FEATHER * scale), centre = (float)(size / 2);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            const float dx = (float)x - centre, dy = (float)y - centre, r = sqrtf(dx * dx + dy * dy);
            const float edge = (radius - r) / feather + 0.5f, cover = edge < 0 ? 0 : edge > 1 ? 1 : edge;
            const float k = r < radius ? 1 - r * r / (radius * radius) : 0;
            table[y * size + x] = (DiscPixel){ (uint16_t)(ALPHA * cover + 0.5f), (uint8_t)(60 * k + 0.5f), (uint8_t)(70 * k + 0.5f),
                                               (uint8_t)(92 * k + 0.5f) };
        }
    return table;
}

static void disc_blend(const void *ctx, uint32_t *px, int x, int y, int n)
{
    const Disc *d = ctx;
    if (d->table == NULL || y < d->top || y >= d->top + d->size) return;
    const DiscPixel *row = d->table + (size_t)(y - d->top) * (size_t)d->size;
    const int ly = y / d->scale - d->map_y;
    const uint8_t *drawn = ly >= 0 && ly < d->map_h ? d->map + (size_t)ly * (size_t)d->map_w : NULL;
    const int from = x < d->left ? d->left - x : 0, to = x + n > d->left + d->size ? d->left + d->size - x : n;
    for (int i = from; i < to; i++) {
        const DiscPixel p = row[x + i - d->left];
        if (p.alpha == 0) continue;
        const int lx = (x + i) / d->scale - d->map_x;
        if (drawn != NULL && lx >= 0 && lx < d->map_w && drawn[lx] != LAYER_KEY) continue;
        const uint32_t in = px[i], keep = 65536u - p.alpha;
        const uint32_t r = ((in >> 16 & 255) * keep + p.r * (uint32_t)p.alpha + 32768) >> 16;
        const uint32_t g = ((in >> 8 & 255) * keep + p.g * (uint32_t)p.alpha + 32768) >> 16;
        const uint32_t b = ((in & 255) * keep + p.b * (uint32_t)p.alpha + 32768) >> 16;
        px[i] = r << 16 | g << 8 | b;
    }
}

const PlatformOverlay *map_disc_overlay(const uint8_t *map, int map_w, int map_h, int map_x, int map_y, int scale)
{
    static Disc disc;
    static PlatformOverlay overlay;
    const int half = (HUD_MAP_DISC_R + FEATHER / 2) * scale, size = 2 * half + 1;
    const int left = (map_x + HUD_MAP_DISC_X) * scale - half, top = (map_y + HUD_MAP_DISC_Y) * scale - half;
    disc = (Disc){ map, map_w, map_h, map_x, map_y, scale, size, left, top, disc_table(scale, size) };
    overlay = (PlatformOverlay){ left, top, size, size, disc_blend, &disc, NULL };
    return &overlay;
}

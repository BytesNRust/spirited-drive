#include "game/race/street_lamp.h"

#include <string.h>

int street_lamps_by_day(StreetLamp *lamps, int count)
{
    int n = 0;
    for (int i = 0; lamps != NULL && i < count; i++)
        if (lamps[i].day) lamps[n++] = lamps[i];
    return n;
}

size_t street_lamp_nodes(const StreetLamp *lamp, const TriDescriptor *descriptors, uint32_t descriptor_count, const TriScenery *scenery, uint32_t scenery_count, uint32_t *out,
                         size_t max)
{
    size_t n = 0;
    if (lamp == NULL || descriptors == NULL || scenery == NULL || out == NULL) return 0;
    for (uint32_t i = 0; i < scenery_count && n < max; i++) {
        if (scenery[i].descriptor >= descriptor_count || scenery[i].node < 0) continue;
        const TriDescriptor *d = &descriptors[scenery[i].descriptor];
        if ((d->type == 4 || d->type == 6) && d->resource_id / 4 == lamp->scenery) out[n++] = (uint32_t)scenery[i].node;
    }
    return n;
}

size_t street_lamps_nodes(const StreetLamp *lamps, int lamp_count, const TriDescriptor *descriptors, uint32_t descriptor_count, const TriScenery *scenery,
                          uint32_t scenery_count, uint32_t *out, size_t max)
{
    size_t n = 0;
    if (lamps == NULL || out == NULL) return 0;
    for (int i = 0; i < lamp_count && n < max; i++) {
        int seen = 0;
        for (int j = 0; j < i; j++) seen |= lamps[j].scenery == lamps[i].scenery;
        if (!seen) n += street_lamp_nodes(&lamps[i], descriptors, descriptor_count, scenery, scenery_count, out + n, max - n);
    }
    return n;
}

static StreetLampPaint paint(const StreetLamp *lamp, uint8_t *pixels, int width, int height, const uint8_t entry[STREET_LAMP_ENTRIES], int rim_on)
{
    StreetLampPaint done = { 0, 0 };
    if (lamp == NULL || pixels == NULL || entry == NULL || width != lamp->width || height != lamp->height) return done;
    const int below = lamp->lens_rect[3];
    for (int y = lamp->lens_rect[1]; y <= below; y++)
        for (int x = lamp->lens_rect[0]; x <= lamp->lens_rect[2] && x < width; x++) {
            uint8_t *t = &pixels[y * width + x];
            if (*t == lamp->transparent || *t == entry[0] || (lamp->lens != NULL && !lamp->lens[y * width + x])) continue;
            *t = entry[0];
            done.lens++;
        }
    for (int y = lamp->halo_around ? (lamp->halo_y - lamp->rim > 0 ? lamp->halo_y - lamp->rim : 0) : below + 1; y < height && y <= lamp->halo_y + lamp->rim; y++)
        for (int x = lamp->halo_x - lamp->rim; x <= lamp->halo_x + lamp->rim; x++) {
            if (x < 0 || x >= width) continue;
            uint8_t *t = &pixels[y * width + x];
            if (*t != lamp->transparent) continue;
            const int dx = x - lamp->halo_x, dy = y - lamp->halo_y, d2 = dx * dx + dy * dy;
            if (d2 <= lamp->core * lamp->core && (x + y) % 2 == 0) *t = entry[1], done.halo++;                       /* the core: a checker */
            else if (rim_on && d2 > lamp->core * lamp->core && d2 <= lamp->rim * lamp->rim && x % 2 == 0 && y % 2 == 0) *t = entry[2], done.halo++;   /* the rim: one in four */
        }
    return done;
}

StreetLampPaint street_lamp_paint(const StreetLamp *lamp, uint8_t *pixels, int width, int height, const uint8_t entry[STREET_LAMP_ENTRIES])
{
    return paint(lamp, pixels, width, height, entry, 1);
}

StreetLampPaint street_lamp_paint_day(const StreetLamp *lamp, uint8_t *pixels, int width, int height, const uint8_t entry[STREET_LAMP_ENTRIES])
{
    return paint(lamp, pixels, width, height, entry, 0);
}

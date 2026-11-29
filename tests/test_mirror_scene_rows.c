/* The exe's rear mirror (follow camera off, mirror_scene.h) on a reversed circuit with reverse_rows: a record with its chains and texture slots swapped
 * (tri_reverse.h) gives the same points and the same textures as the forward one, as the view ahead does. It read them raw: a tunnel's roof was a slab
 * across the road in the mirror. Needs the exe's tables. */
#include "game/race/mirror_scene.h"
#include "game/race/track_tables.h"
#include "game/race/track_wall.h"
#include "tests/exe_tables_install.h"
#include "test.h"

#include <stdint.h>
#include <string.h>

enum { POINTS_AT = 0xc, POINT_BYTES = 12, TEXTURES_AT = 2, STRIPS = 10, SEEN = 256 };

typedef struct {
    uint8_t property;
    int32_t flats[SEEN];
    int count;
} Seen;

static int turned(int point) { return point == 0 ? 0 : point <= 5 ? point + 5 : point - 5; }

/* a record whose point p lies at x = 100 + p and whose strip s has texture s + 1; `swapped`: as tri_reverse leaves it */
static void record_make(uint8_t *record, int swapped)
{
    for (int p = 0; p < MIRROR_ROW_POINTS; p++) record[POINTS_AT + POINT_BYTES * p] = (uint8_t)(100 + (swapped ? turned(p) : p));
    for (int s = 0; s < STRIPS; s++) record[TEXTURES_AT + s] = (uint8_t)((swapped ? (s + 5) % STRIPS : s) + 1);
}

static uint8_t property_of(void *ctx, int32_t node) { (void)node; return ((Seen *)ctx)->property; }

static const FshEntry *texture_of(void *ctx, int32_t flat)
{
    Seen *seen = ctx;
    if (seen->count < SEEN) seen->flats[seen->count++] = flat;
    return NULL;
}

static void no_cars(void *ctx, int32_t node) { (void)ctx, (void)node; }

static void draw(uint8_t property, int reversed, int32_t world[MIRROR_POINTS][3], int32_t *points, Seen *seen)
{
    static uint8_t cache[MIRROR_SEGMENT_CACHE];
    static int32_t vertices[MIRROR_SCREEN_WORDS_AT + 2 * MIRROR_POINTS];
    uint8_t segments[6] = { 0 };
    memset(cache, 0, sizeof cache);
    record_make(cache, reversed);
    track_wall_set_inner(reversed), track_wall_set_rows(1);
    memset(seen, 0, sizeof *seen);
    seen->property = property;
    *points = 0;
    const MirrorRowOps row_ops = { seen, property_of, NULL };
    mirror_row(&row_ops, cache, 0, 0, world, points, segments);
    ViewLayout layout;
    memset(&layout, 0, sizeof layout);
    layout.unknown_20 = 100, layout.unknown_24 = 100;
    const MirrorSceneInputs in = { 0, &layout, 0, 0, 0, 1, 3, segments, cache, vertices, 0 };
    const MirrorSceneOps ops = { seen, texture_of, NULL, no_cars };
    mirror_scene(&ops, &in, 1);
}

int main(void)
{
    exe_tables_for_test();
    static int32_t forward[MIRROR_POINTS][3], back[MIRROR_POINTS][3];
    int textures = 0;
    for (int property = 0; property < TRACK_PROPERTIES; property++) {
        static Seen a, b;
        int32_t na, nb;
        memset(forward, 0, sizeof forward), memset(back, 0, sizeof back);
        draw((uint8_t)property, 0, forward, &na, &a);
        draw((uint8_t)property, 1, back, &nb, &b);
        CHECK_EQ_INT(nb, na);
        CHECK_MEM(back, forward, sizeof forward);
        CHECK_EQ_INT(b.count, a.count);
        CHECK_MEM(b.flats, a.flats, sizeof a.flats);
        textures += a.count;
    }
    CHECK(textures > 0);
    track_wall_set_inner(0), track_wall_set_rows(0);
    return TEST_REPORT();
}

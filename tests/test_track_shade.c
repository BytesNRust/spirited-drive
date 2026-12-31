/* The tunnels' textures without their painted shade (track_shade.h): the copy in a slot of its own, lighter with its hue, on the tunnel's segments only. */
#include "game/race/track_shade.h"
#include "tests/test.h"

#include <stdlib.h>
#include <string.h>

enum { SEGMENTS = 4, NODES = SEGMENTS * 4 };

static uint8_t segments[SEGMENTS][10];
static uint8_t *segment_of(void *ctx, uint32_t s) { (void)ctx; return segments[s % SEGMENTS]; }

static TrackArt art;
static uint8_t pixels[4] = { 1, 3, 5, 0xFF };
static uint8_t others[4] = { 2, 6, 4, 0 };   /* another texture of the track: the colours it shows are the track's too */

/* palette: 1 a dark brown, 2 it four times lighter, 3 a mid grey, 4 white, 5 a bright orange, 6 the grey of equal parts */
static void set_up(void)
{
    static const uint8_t colours[][3] = { { 0, 0, 0 }, { 40, 25, 5 }, { 160, 100, 20 }, { 100, 100, 100 }, { 255, 255, 255 }, { 200, 120, 0 }, { 255, 153, 0 } };
    track_shade_free(&art);
    memset(&art, 0, sizeof art);
    memcpy(art.palette, colours, sizeof colours);
    art.has_palette = 1;
    for (int v = 0; v < TRACK_TEXTURE_VARIANTS; v++) {
        TrackTexture *t = &art.slots[6][v];
        t->present = 1, t->transparent = 1;
        t->bitmap.width = 2, t->bitmap.height = 2, t->bitmap.payload = pixels;
    }
    others[0] = 2;
    art.slots[9][0] = art.slots[6][0];
    art.slots[9][0].bitmap.payload = others;
    for (int s = 0; s < SEGMENTS; s++) memset(segments[s], 6, sizeof segments[s]), segments[s][1] = 7;
}

int main(void)
{
    uint8_t tunnel[NODES] = { 0 };
    memset(tunnel + 4, 1, 12);   /* segments 1, 2 and 3 */
    TrackLightArt lines = { 0 };
    lines.texture_gain[6] = 4.0f;
    
    set_up();
    CHECK_EQ_INT(track_shade_apply(&art, &lines, tunnel, NODES, NULL, NULL, 0, segment_of, NULL), 1);
    CHECK_EQ_INT(segments[0][0], 6);   /* open road */
    CHECK_EQ_INT(segments[1][0], TRACK_TEXTURE_SLOTS);
    CHECK_EQ_INT(segments[1][9], TRACK_TEXTURE_SLOTS);
    CHECK_EQ_INT(segments[1][1], 7);   /* a texture with no gain */
    CHECK_EQ_INT(segments[2][0], TRACK_TEXTURE_SLOTS);   /* every tunnel stretch, one path */
    CHECK_EQ_INT(segments[3][0], TRACK_TEXTURE_SLOTS);

    const TrackTexture *copy = track_art_texture(&art, TRACK_TEXTURE_SLOTS * TRACK_TEXTURE_VARIANTS + 3);
    CHECK(copy != NULL && copy->transparent);
    if (copy != NULL) {
        const uint8_t *px = copy->bitmap.payload;
        CHECK_EQ_INT(px[0], 2);      /* the brown, four times lighter */
        CHECK_EQ_INT(px[2], 6);      /* the orange stops at 255 on its largest channel and keeps its hue: not the white */
        CHECK_EQ_INT(px[3], 0xFF);   /* see-through stays see-through */
    }
    CHECK_EQ_INT(pixels[0], 1);   /* the original is untouched */
    CHECK(track_art_texture(&art, 6 * TRACK_TEXTURE_VARIANTS) == &art.slots[6][0]);
    CHECK(track_art_texture(&art, (TRACK_TEXTURE_SLOTS + 1) * TRACK_TEXTURE_VARIANTS) == NULL);
    CHECK(track_art_texture(&art, -1) == NULL);

    CHECK(track_shade_node_gain(&art, 5, segment_of, NULL) == 4.0f);   /* both road textures (0 and 5) are copies */
    CHECK(track_shade_node_gain(&art, 1, segment_of, NULL) == 1.0f);
    CHECK(track_shade_node_gain(&art, 9, segment_of, NULL) == 4.0f);

    CHECK_EQ_INT(track_shade_apply(&art, &lines, tunnel, NODES, NULL, NULL, 0, segment_of, NULL), 0);   /* once an art */
    CHECK_EQ_INT(segments[1][0], TRACK_TEXTURE_SLOTS);

    set_up();   /* a near black one step off grey is the palette's rounding, not a hue: it comes out grey, not olive */
    memcpy(art.palette + 3 * 7, (uint8_t[]){ 24, 24, 16, 96, 96, 64, 96, 96, 96 }, 9);
    pixels[0] = 7, others[0] = 8, others[1] = 9;
    CHECK_EQ_INT(track_shade_apply(&art, &lines, tunnel, NODES, NULL, NULL, 0, segment_of, NULL), 1);
    copy = track_art_texture(&art, TRACK_TEXTURE_SLOTS * TRACK_TEXTURE_VARIANTS);
    CHECK(copy != NULL && ((const uint8_t *)copy->bitmap.payload)[0] == 9);
    pixels[0] = 1, others[1] = 6;

    set_up();   /* `open`: the open road's segments too, with no gain for the car's light there (the file's light over them was not made darker) */
    lines.texture_open[6] = 1;
    CHECK_EQ_INT(track_shade_apply(&art, &lines, tunnel, NODES, NULL, NULL, 0, segment_of, NULL), 2);
    CHECK(segments[0][0] >= TRACK_TEXTURE_SLOTS && segments[1][0] >= TRACK_TEXTURE_SLOTS && segments[0][0] != segments[1][0]);
    CHECK_EQ_INT(track_shade_source(&art, segments[0][0]), 6);
    const TrackTexture *road = track_art_texture(&art, segments[0][0] * TRACK_TEXTURE_VARIANTS);
    CHECK(road != NULL && ((const uint8_t *)road->bitmap.payload)[0] == 2);
    CHECK(track_shade_node_gain(&art, 1, segment_of, NULL) == 1.0f);
    CHECK(track_shade_node_gain(&art, 5, segment_of, NULL) == 4.0f);
    lines.texture_open[6] = 0;

    set_up();   /* an entry no texture of the track shows is another thing's (a car, the dash): never chosen */
    others[0] = 4;
    CHECK_EQ_INT(track_shade_apply(&art, &lines, tunnel, NODES, NULL, NULL, 0, segment_of, NULL), 1);
    copy = track_art_texture(&art, TRACK_TEXTURE_SLOTS * TRACK_TEXTURE_VARIANTS);
    CHECK(copy != NULL && copy->bitmap.payload[0] != 2);

    set_up();   /* the entries kept (the night lamps'): their texels stay, and nothing else becomes one */
    uint8_t keep[256] = { 0 };
    keep[2] = 1, keep[5] = 1;
    CHECK_EQ_INT(track_shade_apply(&art, &lines, tunnel, NODES, keep, NULL, 0, segment_of, NULL), 1);
    copy = track_art_texture(&art, TRACK_TEXTURE_SLOTS * TRACK_TEXTURE_VARIANTS);
    CHECK(copy != NULL && copy->bitmap.payload[0] != 2 && copy->bitmap.payload[2] == 5);

    set_up();   /* a lamp painted on the texture: its colours stay, and nothing else of the copy becomes one */
    const TunnelLampTexture lamp = { 6, 1, { 5 }, { 0, 0, 0, 0 }, NULL };
    CHECK_EQ_INT(track_shade_apply(&art, &lines, tunnel, NODES, NULL, &lamp, 1, segment_of, NULL), 1);
    copy = track_art_texture(&art, TRACK_TEXTURE_SLOTS * TRACK_TEXTURE_VARIANTS);
    CHECK(copy != NULL && copy->bitmap.payload[2] == 5 && copy->bitmap.payload[0] != 5);

    set_up();
    const TrackLightArt none = { 0 };
    CHECK_EQ_INT(track_shade_apply(&art, &none, tunnel, NODES, NULL, NULL, 0, segment_of, NULL), 0);
    CHECK_EQ_INT(segments[1][0], 6);
    track_shade_free(&art);
    return TEST_REPORT();
}

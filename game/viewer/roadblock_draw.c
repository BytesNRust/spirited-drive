#include "game/viewer/roadblock_draw.h"

#include "game/gfx/sprite_scaled.h"

#include <stddef.h>
#include <stdlib.h>

enum {
    ORANGE, WHITE, RED, HOT, DARK, COLOURS,
    PIXEL_AT = 0x10, SHAPE_BYTES = PIXEL_AT + 1,
    GLOW = 64, GLOW_BYTES = PIXEL_AT + GLOW * GLOW,   /* the flare's halo, a dithered disc */
    CLEAR = 255,             /* the sprites' transparent entry */
    NEAR_Z = 64,
    CONE_HEIGHT = 0xb333,    /* 0.7 m */
    CONE_HALF_PERCENT = 28,  /* half its foot, of its height */
    LYING_PERCENT = 45,      /* a lying cone's height */
    BANDS = 7,               /* the cone's slices, foot to tip */
    SPIKES = 24,             /* a strip's, and the pieces it is drawn in */
    SPIKE_PERCENT = 17,      /* their height, of a cone's: 12 cm */
    MAX_HEIGHT = 400
};

static const uint8_t RGB[COLOURS][3] = { { 240, 100, 20 }, { 235, 235, 225 }, { 230, 30, 15 }, { 255, 225, 190 }, { 35, 35, 40 } };
static const uint8_t SLICE[BANDS] = { ORANGE, ORANGE, ORANGE, WHITE, WHITE, ORANGE, ORANGE };

static uint8_t shapes[COLOURS][SHAPE_BYTES], glow[GLOW_BYTES];   /* they outlive the frame (the recorder replays them) */
static RoadblockHost host;

static uint8_t nearest(const uint8_t *palette, const uint8_t rgb[3])
{
    int best = 0;
    long best_d = -1;
    for (int i = 0; i < CLEAR; i++) {
        long d = 0;
        for (int c = 0; c < 3; c++) {
            const long e = (long)palette[i * 3 + c] - rgb[c];
            d += e * e;
        }
        if (best_d < 0 || d < best_d) best = i, best_d = d;
    }
    return (uint8_t)best;
}

/* the flare: a hot middle, an orange ring, and a red halo thinner towards its rim (an ordered dither) */
static void make_glow(void)
{
    static const uint8_t ORDER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    glow[0] = 0x7b, glow[4] = GLOW, glow[6] = GLOW;
    for (int y = 0; y < GLOW; y++)
        for (int x = 0; x < GLOW; x++) {
            const int dx = 2 * x - GLOW + 1, dy = 2 * y - GLOW + 1;
            const int far = (dx * dx + dy * dy) * 100 / (GLOW * GLOW);   /* percent of the rim's, squared */
            const int colour = far < 4 ? HOT : far < 9 ? ORANGE : RED;
            const int thin = far >= 100 ? 0 : (100 - far) * (100 - far) * 16 / 6400;   /* of 16 pixels, how many */
            glow[PIXEL_AT + y * GLOW + x] = far < 9 || ORDER[y & 3][x & 3] < thin ? shapes[colour][PIXEL_AT] : CLEAR;
        }
}

void roadblock_draw_frame(const RoadblockHost *h)
{
    host = *h;
    for (int i = 0; i < COLOURS; i++) {
        shapes[i][0] = 0x7b;
        shapes[i][4] = 1, shapes[i][6] = 1;
        shapes[i][PIXEL_AT] = nearest(h->palette, RGB[i]);
    }
    make_glow();
}

/* the place's pixel and the cone's height there in pixels; 0 when it is not to be drawn */
static int32_t seen(const int32_t place[3], int32_t screen[2])
{
    const int32_t above[3] = { place[0], place[1] + CONE_HEIGHT, place[2] };
    int32_t camera[3], top[2];
    if (!host.world_screen(place, camera, screen) || camera[2] < NEAR_Z || !host.world_screen(above, camera, top) || camera[2] < NEAR_Z) return 0;
    const int32_t tall = screen[1] - top[1];
    return tall < 1 ? 1 : tall > MAX_HEIGHT ? 0 : tall;
}

static void block(int colour, int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (w > 0 && h > 0) (void)sprite_scaled(host.target, shapes[colour], w, h, x, y);
}

void roadblock_draw_cone(const int32_t place[3], int standing)
{
    int32_t foot[2];
    const int32_t tall = seen(place, foot);
    if (tall == 0) return;
    const int32_t half = tall * CONE_HALF_PERCENT / 100;
    for (int k = 0; k < BANDS; k++) {
        const int32_t from = tall * k / BANDS, to = tall * (k + 1) / BANDS;
        const int32_t wide = half * (BANDS - k) / BANDS;
        if (standing) {
            block(SLICE[k], foot[0] - wide, foot[1] - to, 2 * wide + 1, to - from);
        } else {   /* on its side, the tip to the right */
            const int32_t high = tall * LYING_PERCENT / 100 * (BANDS - k) / BANDS;
            block(SLICE[k], foot[0] - tall / 2 + from, foot[1] - high, to - from, high > 0 ? high : 1);
        }
    }
}

void roadblock_draw_flare(const int32_t place[3], uint32_t tick)
{
    int32_t at[2];
    const int32_t tall = seen(place, at);
    if (tall == 0) return;
    const int32_t reach = tall * (6 + (int32_t)(tick / 3 % 3)) / 14 + 2;   /* 30 to 40 cm */
    (void)sprite_scaled(host.target, glow, 2 * reach, 2 * reach, at[0] - reach, at[1] - reach);
}

void roadblock_draw_spikes(const int32_t left[3], const int32_t right[3])
{
    int32_t from[2];
    if (seen(left, from) == 0) return;
    for (int k = 1; k <= SPIKES; k++) {
        int32_t place[3], to[2];
        for (int c = 0; c < 3; c++) place[c] = left[c] + (right[c] - left[c]) / SPIKES * k;
        const int32_t tall = seen(place, to);
        if (tall == 0) return;
        const int32_t high = tall * SPIKE_PERCENT / 100 + 1, x = to[0] < from[0] ? to[0] : from[0], wide = abs(to[0] - from[0]) + 1;
        block(DARK, x, to[1] - (high + 1) / 2, wide, (high + 1) / 2);
        block(WHITE, x, to[1] - high, wide / 2, high - (high + 1) / 2);   /* the tip */
        from[0] = to[0];
    }
}

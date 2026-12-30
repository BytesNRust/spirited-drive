/* A shape drawn scaled and blended (004900a8, 0048cae9). */
#include "game/gfx/sprite_scaled.h"

#include "game/gfx/raster_record.h"
#include "game/gfx/sky_behind.h"
#include "game/gfx/x86_int.h"

#include <stddef.h>

enum { SHAPE_8_BIT = 0x7b, SHAPE_PIXELS = 0x10, MAX_ROW = 4096, TRANSPARENT = 0xff };

/* port (generated sky): a row's blend where the frame has a sky behind it. The sky's pixels keep their marker and the sky's own word takes the table's effect
 * (a puff's empty texels add nothing, so no box); the mirror's marker is kept for its sky, painted later. `words` NULL: not the frame's buffer. */
static void blend_over_sky(uint8_t *row, const uint8_t *texels, const int32_t *offsets, int32_t w, const uint8_t *const *blend,
                           const SkyBehind *sky, uint32_t *words)
{
    for (int32_t k = 0; k < w; k++) {
        const uint8_t *table = blend[texels[offsets[k]]];
        if (row[k] == sky->marker && words != NULL) sky_behind_mix(words + k, table[sky->black], table[sky->white]);
        else if (row[k] != sky->mirror_marker) row[k] = table[row[k]];
    }
}

static int32_t half(int32_t v)
{
    return x_sar(x_add(v, v < 0 ? 1 : 0), 1);
}

static int32_t magnitude(int32_t v)
{
    return v > 0 ? v : x_sub(0, v);
}

static int draw_scaled(const QuadTarget *t, const uint8_t *const *blend, const uint8_t *shape, int32_t w, int32_t h, int32_t x,
                       int32_t y);

/* port (render bands): a recorded sprite drawn into a band's rows (its rows are independent: a narrowed clip does) */
static void replay_sprite(const RasterCmd *c, const QuadTarget *whole, int32_t top, int32_t bottom)
{
    QuadTarget band;
    if (raster_narrow(whole, top, bottom, &band))
        (void)draw_scaled(&band, c->table, c->shape, c->a, c->b, c->c, c->d);
}

/* 004900a8 / 00490638 with blend NULL: colour 0xff skipped. */
static int draw_scaled(const QuadTarget *t, const uint8_t *const *blend, const uint8_t *shape, int32_t w, int32_t h, int32_t x,
                       int32_t y)
{
    const int32_t width = (int16_t)(shape[4] | shape[5] << 8), height = (int16_t)(shape[6] | shape[7] << 8);
    if (w == 0 || h == 0) return 0;
    if (shape[0] != SHAPE_8_BIT) return -1;
    struct RasterRecorder *rec = raster_recorder_for(t);
    if (rec != NULL) {
        RasterCmd *c = raster_record_add(rec, t, replay_sprite);
        c->shape = shape, c->table = blend;
        c->a = w, c->b = h, c->c = x, c->d = y;
        const int32_t ends[4] = { x, y, x, x_add(y, magnitude(h)) };
        raster_cmd_rows(c, ends, 2);
        return 0;
    }
    if (x >= t->clip_right || y >= t->clip_bottom) return 0;
    if (x_add(magnitude(w), x) <= t->clip_left || x_add(magnitude(h), y) <= t->clip_top) return 0;
    const int32_t du = x_div(x_shl(width, 16), w), dv = x_div(x_shl(height, 16), h);
    int32_t v = half(dv), u = half(du);
    if (h < 0) h = x_sub(0, h), v = x_add(v, x_shl(height, 16));
    if (w < 0) w = x_sub(0, w), u = x_add(u, x_shl(width, 16));
    if (y < t->clip_top) {
        const int32_t d = x_sub(t->clip_top, y);
        v = x_add(v, x_mul(dv, d)), h = x_sub(h, d), y = t->clip_top;
    }
    if (x_add(y, h) > t->clip_bottom) h = x_sub(t->clip_bottom, y);
    if (x < t->clip_left) {
        const int32_t d = x_sub(t->clip_left, x);
        u = x_add(u, x_mul(du, d)), w = x_sub(w, d), x = t->clip_left;
    }
    if (x_add(x, w) > t->clip_right) w = x_sub(t->clip_right, x);
    if (w > MAX_ROW) return 0;  /* port guard: the clip is narrower */
    int32_t offsets[MAX_ROW];
    for (int32_t k = 0; k < w; k++) offsets[k] = x_sar(x_add(u, x_mul(du, k)), 16);
    uint8_t *row = t->pixels + (ptrdiff_t)y * t->pitch + x;
    const SkyBehind *const sky = blend != NULL ? sky_behind() : NULL;
    uint32_t *const words = sky != NULL && t->pitch == sky->width ? sky->sky + (ptrdiff_t)y * sky->width + x : NULL;
    for (int32_t r = 0; r < h; r++, row += t->pitch, v = x_add(v, dv)) {
        const uint8_t *texels = shape + SHAPE_PIXELS + x_mul(x_sar(v, 16), width);
        if (sky != NULL)
            blend_over_sky(row, texels, offsets, w, blend, sky, words != NULL ? words + (ptrdiff_t)r * sky->width : NULL);
        else if (blend != NULL)
            for (int32_t k = 0; k < w; k++) row[k] = blend[texels[offsets[k]]][row[k]];
        else
            for (int32_t k = 0; k < w; k++)
                if (texels[offsets[k]] != TRANSPARENT) row[k] = texels[offsets[k]];
    }
    return 0;
}

static int32_t word_at(const uint8_t *shape, int at)
{
    return (int16_t)(shape[at] | shape[at + 1] << 8);
}

/* imul; shrd 16; adc 0 */
static int32_t round16(int32_t a, int32_t b)
{
    const int64_t p = (int64_t)a * b;
    return x_add((int32_t)(uint32_t)((uint64_t)p >> 16), (int32_t)(((uint64_t)p >> 15) & 1));
}

static int draw_at(const QuadTarget *t, const uint8_t *const *blend, const uint8_t *shape, int32_t scale, int32_t x, int32_t y)
{
    const int32_t size = scale > 0 ? scale : x_sub(0, scale);
    const int32_t width = word_at(shape, 4), height = word_at(shape, 6), hot_x = word_at(shape, 8), hot_y = word_at(shape, 10);
    const int32_t w = x_sar(x_mul(scale, width), 16), h = x_sar(x_mul(height, size), 16);
    x = scale >= 0 ? x_sub(x, round16(scale, hot_x)) : x_add(x, round16(scale, x_sub(width, hot_x)));
    y = x_sub(y, round16(size, hot_y));
    return draw_scaled(t, blend, shape, w, h, x, y);
}

int sprite_scaled_blend_at(const QuadTarget *t, const uint8_t *const blend[256], const uint8_t *shape, int32_t scale,
                           int32_t x, int32_t y)
{
    return draw_at(t, blend, shape, scale, x, y);
}

int sprite_scaled_at(const QuadTarget *t, const uint8_t *shape, int32_t scale, int32_t x, int32_t y)
{
    return draw_at(t, NULL, shape, scale, x, y);
}

int sprite_scaled_blend(const QuadTarget *t, const uint8_t *const blend[256], const uint8_t *shape, int32_t w, int32_t h,
                        int32_t x, int32_t y)
{
    return draw_scaled(t, blend, shape, w, h, x, y);
}

int sprite_scaled(const QuadTarget *t, const uint8_t *shape, int32_t w, int32_t h, int32_t x, int32_t y)
{
    return draw_scaled(t, NULL, shape, w, h, x, y);
}

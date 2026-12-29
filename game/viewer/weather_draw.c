#include "viewer/weather_draw.h"

#include "game/race/weather.h"
#include "game/race/weather_snow.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>

void weather_sky_rows(uint8_t *pixels, int32_t pitch, int32_t left, int32_t right, int32_t top, int32_t bottom,
                      const uint8_t table[256])
{
    for (int32_t y = top; y < bottom; y++) {
        uint8_t *row = pixels + (size_t)y * (size_t)pitch;
        for (int32_t x = left; x < right; x++) row[x] = table[row[x]];
    }
}

void weather_mood_rows(uint8_t *pixels, int32_t pitch, const int32_t box[4], const uint8_t table[256], int share)
{
    static const int BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    /* the pixel's table by its place in the 4 x 4 pattern: the grade's, or the identity where the pattern keeps the pixel: no test a pixel */
    uint8_t phase[4][256];
    for (int32_t y = box[1]; y < box[3]; y++) {
        uint8_t *row = pixels + (size_t)y * (size_t)pitch;
        for (int k = 0; k < 4; k++)
            for (int v = 0; v < 256; v++) phase[k][v] = BAYER[y & 3][k] < share ? table[v] : (uint8_t)v;
        int32_t x = box[0];
        for (; x < box[2] && (x & 3) != 0; x++) row[x] = phase[x & 3][row[x]];
        for (; x + 3 < box[2]; x += 4) {
            row[x] = phase[0][row[x]], row[x + 1] = phase[1][row[x + 1]];
            row[x + 2] = phase[2][row[x + 2]], row[x + 3] = phase[3][row[x + 3]];
        }
        for (; x < box[2]; x++) row[x] = phase[x & 3][row[x]];
    }
}

void weather_sky_fade(uint8_t *pixels, int32_t pitch, int32_t left, int32_t right, int32_t top, int32_t bottom,
                      const uint8_t tables[][256], int low, int high, int32_t cx, int32_t cy, float focal, const float up[3])
{
    for (int32_t y = top; y < bottom; y++) {
        uint8_t *row = pixels + (size_t)y * (size_t)pitch;
        if (right > left && high > low) {   /* the ray's rise is linear in x: a row whose two ends are both whole fog or both whole sky has one level (the dither never lifts it) */
            const int a = weather_sky_level(left, y, cx, cy, focal, up, low, high), b = weather_sky_level(right - 1, y, cx, cy, focal, up, low, high);
            const float ra = ((float)(left - cx) * up[0] + (float)(cy - y) * up[1] + focal * up[2]) / focal;
            const float rb = ((float)(right - 1 - cx) * up[0] + (float)(cy - y) * up[1] + focal * up[2]) / focal;
            const float top = WEATHER_SKY_FADE_TAN / 100.0f;
            const int flat = (ra <= 0 && rb <= 0) || (ra >= top && rb >= top);
            if (flat && a == b) {
                const uint8_t *t = tables[a];
                for (int32_t x = left; x < right; x++) row[x] = t[row[x]];
                continue;
            }
        }
        for (int32_t x = left; x < right; x++) row[x] = tables[weather_sky_level(x, y, cx, cy, focal, up, low, high)][row[x]];
    }
}

void weather_snow_draw(uint8_t *pixels, int32_t pitch, const int32_t box[4], int scale, uint32_t tick, int level, int open, const uint8_t table[256])
{
    const int32_t w = box[2] - box[0], h = box[3] - box[1];
    const int count = weather_snow_count(w, h, level);
    for (int i = 0; i < count; i++) {
        int32_t f[3];
        if (open < 16 && (int)((uint32_t)i * 2654435761u >> 12 & 15u) >= open) continue;   /* a tunnel: no snow, thinning out at the mouths */
        weather_snow_flake(i, tick, level, w, h, f);
        const int32_t side = scale > h / 220 ? (scale > 0 ? scale : 1) : h / 220;   /* a flake's unit: the render scale's, or a 220th of the box's height where that is more (a flake is the same share of the view at any size) */
        for (int32_t dy = 0; dy < f[2] * side; dy++)
            for (int32_t dx = 0; dx < f[2] * side; dx++) {
                if (f[2] == SNOW_SIZE_MAX && (dx < side || dx >= 2 * side) && (dy < side || dy >= 2 * side)) continue;   /* the biggest is a soft plus, not a square */
                const int32_t px = f[0] + dx, py = f[1] + dy;
                if (px < 0 || px >= w || py < 0 || py >= h) continue;
                uint8_t *p = pixels + (size_t)(box[1] + py) * (size_t)pitch + (size_t)(box[0] + px);
                *p = table[*p];
            }
    }
}

/* the soft flakes, built the first time a size is drawn at a unit (code, no art): the render scale's own resolution, so at x2 or x3 they are not blocks scaled up */
static struct { uint8_t px[SNOW_SPRITE_MAX * SNOW_SPRITE_MAX]; int dim; } snow_sprites[SNOW_SIZE_MAX + 1][SNOW_SIDE_MAX + 1];

void weather_snow_draw_fx(uint8_t *pixels, int32_t pitch, const int32_t box[4], int scale, uint32_t tick, int level, int open, const uint8_t tables[][256], int32_t speed, int32_t vx, int32_t vy)
{
    const int32_t w = box[2] - box[0], h = box[3] - box[1];
    const int count = weather_snow_count(w, h, level);
    int32_t side = scale > h / 220 ? (scale > 0 ? scale : 1) : h / 220;   /* a flake's unit: the render scale's, or a 220th of the box's height where that is more */
    if (side > SNOW_SIDE_MAX) side = SNOW_SIDE_MAX;
    for (int i = 0; i < count; i++) {
        int32_t f[3];
        if (open < 16 && (int)((uint32_t)i * 2654435761u >> 12 & 15u) >= open) continue;   /* a tunnel: no snow, thinning out at the mouths */
        weather_snow_flake_fx(i, tick, level, w, h, speed, vx, vy, f);
        if (f[2] <= 0) continue;
        if (snow_sprites[f[2]][side].dim == 0) snow_sprites[f[2]][side].dim = weather_snow_sprite(f[2], side, snow_sprites[f[2]][side].px);
        const int dim = snow_sprites[f[2]][side].dim;
        const uint8_t *sp = snow_sprites[f[2]][side].px;
        const int32_t left = f[0] + f[2] * side / 2 - dim / 2, top = f[1] + f[2] * side / 2 - dim / 2;
        for (int32_t y = 0; y < dim; y++)
            for (int32_t x = 0; x < dim; x++) {
                const uint8_t step = sp[y * dim + x];
                const int32_t px = left + x, py = top + y;
                if (step == 0 || px < 0 || px >= w || py < 0 || py >= h) continue;
                uint8_t *p = pixels + (size_t)(box[1] + py) * (size_t)pitch + (size_t)(box[0] + px);
                *p = tables[step - 1][*p];
            }
    }
}

void weather_snow_lens_draw(uint8_t *pixels, int32_t pitch, const int32_t box[4], uint32_t tick, int32_t speed, int32_t vx, int32_t vy, const uint8_t light[256], int open, const struct WiperPass *wipers)
{
    static const int BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const int32_t w = box[2] - box[0], h = box[3] - box[1];
    const int marks = weather_snow_lens_count(w, h);
    for (int i = 0; i < marks; i++) {
        int32_t o[4];
        if (open < 16 && (int)((uint32_t)i * 2246822519u >> 12 & 15u) >= open) continue;   /* none lands in a tunnel */
        if (!weather_lens_drop_wiped(i * SNOW_LENS_EVERY, tick, speed, w, h, vx, vy, o, wipers)) continue;
        const int32_t cx = o[0], cy = o[1], r = o[2] > 16 ? 16 : o[2], keep = o[3];
        for (int32_t y = -r; y <= r; y++)
            for (int32_t x = -r; x <= r; x++) {
                const int32_t px = cx + x, py = cy + y;
                if (px < 0 || px >= w || py < 0 || py >= h) continue;
                const float dist = sqrtf((float)(x * x + y * y)), soft = fmaxf(1.5f, 0.45f * (float)r);
                const float cover = fminf(1.0f, ((float)r + 0.5f - dist) / soft);
                if (cover <= 0.0f || cover * (float)keep <= (float)BAYER[py & 3][px & 3]) continue;
                uint8_t *p = pixels + (size_t)(box[1] + py) * (size_t)pitch + (size_t)(box[0] + px);
                *p = light[light[*p]];   /* snow on the glass is white: the scene lightened twice */
            }
    }
}

/* 0 kept by the dither near the vanishing point: the streaks thin out toward it (`turned` 0..1 how much they are spokes) instead of beginning at a radius */
static int rain_thinned(int32_t x, int32_t y, int32_t vx, int32_t vy, float turned, float fade_r)
{
    static const int BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    if (turned <= 0.0f) return 0;
    const float d = hypotf((float)(x - vx), (float)(y - vy)) / fade_r;
    const float keep = 1.0f - turned * (d >= 1.0f ? 0.0f : 1.0f - d);
    return keep * 16.0f <= (float)BAYER[y & 3][x & 3];
}

typedef struct {
    uint8_t *pixels;
    int32_t pitch, left, top, w, h, vx, vy;
    float turned, fade_r;
    const uint8_t (*ramp)[256];
} RainPass;

/* x1: a hard line `width` pixels across, of one tone */
static void rain_line(const RainPass *r, const int32_t s[4], int32_t steps, int width, const uint8_t table[256])
{
    for (int32_t k = 0; k <= steps; k++) {
        const int32_t x = s[0] + (int32_t)((int64_t)(s[2] - s[0]) * k / steps), y = s[1] + (int32_t)((int64_t)(s[3] - s[1]) * k / steps);
        if (y < 0 || y >= r->h || rain_thinned(x, y, r->vx, r->vy, r->turned, r->fade_r)) continue;
        for (int j = 0; j < width; j++) {
            const int32_t px = x + j;
            if (px < 0 || px >= r->w) continue;
            uint8_t *p = r->pixels + (size_t)(r->top + y) * (size_t)r->pitch + (size_t)(r->left + px);
            *p = table[*p];
        }
    }
}

/* BYTES-789, x2 and x3: `width` pixels across the streak, each edge pixel by how much of it is covered, the tone `tone` (a ramp step) at the head fading out toward the tail */
static void rain_soft(const RainPass *r, const int32_t s[4], int32_t steps, float width, float tone)
{
    const int steep = abs(s[3] - s[1]) >= abs(s[2] - s[0]);   /* the width runs across the streak's main direction */
    const float du = (float)(s[2] - s[0]) / (float)steps, dv = (float)(s[3] - s[1]) / (float)steps;
    for (int32_t k = 0; k <= steps; k++) {
        const float fx = (float)s[0] + du * (float)k, fy = (float)s[1] + dv * (float)k;
        const int32_t along = (int32_t)floorf((steep ? fy : fx) + 0.5f);
        const float centre = (steep ? fx : fy) + 0.5f * width, low = centre - 0.5f * width, high = centre + 0.5f * width;
        const float fade = tone * (0.25f + 0.75f * (float)k / (float)steps);
        for (int32_t c = (int32_t)floorf(low); (float)c < high; c++) {
            const int32_t x = steep ? c : along, y = steep ? along : c;
            if (x < 0 || x >= r->w || y < 0 || y >= r->h) continue;
            const int step = (int)(fade * (fminf((float)(c + 1), high) - fmaxf((float)c, low)) + 0.5f);
            if (step <= 0 || rain_thinned(x, y, r->vx, r->vy, r->turned, r->fade_r)) continue;
            uint8_t *p = r->pixels + (size_t)(r->top + y) * (size_t)r->pitch + (size_t)(r->left + x);
            *p = r->ramp[step < MODERN_FOG_LEVELS ? step : MODERN_FOG_LEVELS - 1][*p];
        }
    }
}

void weather_rain_draw_fx(uint8_t *pixels, int32_t pitch, const int32_t box[4], int scale, uint32_t tick, int32_t speed, int32_t vx, int32_t vy, float focal, int night,
                          int open, const uint8_t ramp[][256], int storm, int v2)
{
    const int32_t w = box[2] - box[0], h = box[3] - box[1];
    const int drops = weather_rain_drops(w, h, scale, storm, v2);
    const RainPass pass = { pixels, pitch, box[0], box[1], w, h, vx, vy, weather_rain_blend(speed), 0.12f * (float)h, ramp };   /* a spoke is faded in over the first 12 % of the box's height from the vanishing point */
    for (int i = 0; i < drops; i++) {
        int32_t s[4];
        int level;
        if (open < 16 && (int)((uint32_t)i * 2654435761u >> 12 & 15u) >= open) continue;   /* a tunnel: no rain, thinning out at the mouths */
        weather_rain_spoke(i, tick, speed, w, h, vx, vy, focal, night, s, &level);
        if (level < 0) continue;   /* a drop of the wedge straight down that has gone */
        const int fog = weather_rain_drop_fog(level, night);
        float width = 1.0f, length = 1.0f, alpha = 1.0f;
        if (scale > 1) {
            weather_rain_drop_look(i, scale, &width, &length, &alpha);
            s[0] = s[2] - (int32_t)((float)(s[2] - s[0]) * length), s[1] = s[3] - (int32_t)((float)(s[3] - s[1]) * length);
        }
        const int32_t steps = abs(s[2] - s[0]) > abs(s[3] - s[1]) ? abs(s[2] - s[0]) : abs(s[3] - s[1]);
        if (steps <= 0) continue;
        if (scale > 1) rain_soft(&pass, s, steps, width, (float)fog * alpha);
        else rain_line(&pass, s, steps, weather_rain_width(scale), ramp[fog]);
    }
}

void weather_lens_draw(uint8_t *pixels, int32_t pitch, const int32_t box[4], int scale, uint32_t tick, int32_t speed, int32_t vx, int32_t vy, int edge, const uint8_t tables[][256],
                       const uint8_t body[256], int open, const struct WiperPass *wipers)
{
    static const int BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const int32_t w = box[2] - box[0], h = box[3] - box[1];
    const int drops = weather_lens_drops(w, h, scale);
    enum { SIDE_MAX = 2 * 16 + 3 };
    uint8_t copy[SIDE_MAX][SIDE_MAX];
    for (int i = 0; i < drops; i++) {
        int32_t o[4];
        if (open < 16 && (int)((uint32_t)i * 2246822519u >> 12 & 15u) >= open) continue;   /* none lands in a tunnel */
        if (!weather_lens_drop_wiped(i, tick, speed, w, h, vx, vy, o, wipers)) continue;
        const int32_t cx = o[0], cy = o[1], r = o[2] > 16 ? 16 : o[2], keep = o[3];
        for (int32_t y = -r - 1; y <= r + 1; y++)   /* the scene as it was: the body samples it turned, and the rim is put over it */
            for (int32_t x = -r - 1; x <= r + 1; x++) {
                const int32_t px = cx + x, py = cy + y;
                copy[y + r + 1][x + r + 1] = px >= 0 && px < w && py >= 0 && py < h ? pixels[(size_t)(box[1] + py) * (size_t)pitch + (size_t)(box[0] + px)] : 0;
            }
        for (int32_t y = -r; y <= r; y++)   /* a filled, soft blob: the scene behind it turned and darker, its edge a dither that thins out, a small highlight on the upper left */
            for (int32_t x = -r; x <= r; x++) {
                const int32_t px = cx + x, py = cy + y;
                if (px < 0 || px >= w || py < 0 || py >= h) continue;
                const float dist = sqrtf((float)(x * x + y * y)), soft = fmaxf(1.5f, 0.45f * (float)r);   /* the edge's width */
                const float cover = fminf(1.0f, ((float)r + 0.5f - dist) / soft);
                if (cover <= 0.0f || cover * (float)keep <= (float)BAYER[py & 3][px & 3]) continue;
                uint8_t *p = pixels + (size_t)(box[1] + py) * (size_t)pitch + (size_t)(box[0] + px);
                const int32_t sx = -(x * 4) / 5, sy = -(y * 4) / 5;
                *p = body[copy[sy + r + 1][sx + r + 1]];
                if (r >= 3 && x == -r / 3 && y == -r / 3) *p = tables[edge][*p];   /* the light on it */
            }
    }
}

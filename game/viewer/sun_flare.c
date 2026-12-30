/* The sun's flare (sun_flare.h). */
#include "game/viewer/sun_flare.h"
#include "game/sys/palette.h"

#include <math.h>
#include <string.h>

/* the light added, in 1/LEVELS of the sun's colour */
enum { LEVELS = 64, PARTS = 4 };

int sun_flare_seen(const uint8_t *pixels, int pitch, const int32_t box[4], int x, int y, int r, uint8_t marker)
{
    int all = 0, sky = 0;
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy > r * r) continue;
            const int px = x + dx, py = y + dy;
            all++;
            if (px >= box[0] && px < box[2] && py >= box[1] && py < box[3] && pixels[(size_t)py * (size_t)pitch + (size_t)px] == marker) sky++;
        }
    return all > 0 ? sky * 100 / all : 0;
}

int sun_flare_open(const uint8_t *layer, int width, int height, int scale, int x, int y, int r, uint8_t key)
{
    int all = 0, open = 0;
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy > r * r) continue;
            const int px = x + dx, py = y + dy, lx = px / scale, ly = py / scale;
            all++;
            if (px < 0 || py < 0 || lx >= width || ly >= height || layer[(size_t)ly * (size_t)width + (size_t)lx] == key) open++;
        }
    return all > 0 ? open * 100 / all : 100;
}

/* one round part of the flare: its centre, radius, strength (0..1 of the colour) and colour; `glow` falls off from the middle, else a disc with a soft rim */
typedef struct {
    float x, y, r, strength;
    uint8_t colour[3];
    int glow;
} Part;

/* a part's light, 0..ONE, at each step of the squared distance from its middle */
enum { STEPS = 512, ONE = 4096 };

static void part_table(const Part *p, uint16_t table[STEPS])
{
    for (int i = 0; i < STEPS; i++) {
        const float q = ((float)i + 0.5f) / STEPS, rim = (1.0f - q) * 4.0f;
        const float shape = p->glow ? (1.0f - q) * (1.0f - q) : (rim < 1.0f ? rim : 1.0f) * (0.6f + 0.4f * q);   /* a ghost is a little brighter at its edge */
        table[i] = (uint16_t)(p->strength * shape * ONE);
    }
}

/* the palette's entry nearest `entry`'s colour plus `level`/LEVELS of `colour`, made when first asked for */
static uint8_t lit(const SunFlareFrame *f, int16_t made[256], const uint8_t colour[3], uint8_t entry, int level)
{
    if (made[entry] < 0) {
        int c[3];
        for (int i = 0; i < 3; i++) c[i] = f->palette[3 * entry + i] + colour[i] * level / LEVELS, c[i] = c[i] > 255 ? 255 : c[i];
        made[entry] = (int16_t)palette_nearest(f->palette, f->usable, c[0], c[1], c[2]);
    }
    return (uint8_t)made[entry];
}

/* the same for the sky, whose pixels are colours and not entries: the palette's colour nearest the sky's plus the light, the dot pattern's push between two of
 * them, and never a darker one than the sky's (the sun's disc stays) */
typedef struct {
    uint32_t sky, out;
    int set;
} Lit;

static int light_of(uint32_t c) { return (int)(3 * (c >> 16 & 255) + 6 * (c >> 8 & 255) + (c & 255)); }

static uint32_t lit_sky(const SunFlareFrame *f, Lit *made, const uint8_t colour[3], uint32_t sky, int level, int bayer)
{
    Lit *const m = made + bayer;
    if (!m->set || m->sky != sky) {
        int c[3];
        for (int i = 0; i < 3; i++) {
            c[i] = (int)(sky >> (16 - 8 * i) & 255) + colour[i] * level / LEVELS + 2 * bayer - 15;
            c[i] = c[i] > 255 ? 255 : c[i] < 0 ? 0 : c[i];
        }
        const uint8_t *const rgb = f->palette + 3 * palette_nearest(f->palette, f->usable, c[0], c[1], c[2]);
        const uint32_t word = (uint32_t)rgb[0] << 16 | (uint32_t)rgb[1] << 8 | rgb[2];
        *m = (Lit){ sky, light_of(word) > light_of(sky) ? word : sky, 1 };
    }
    return m->out;
}

/* the light in steps of 4 levels, dithered between them; 0 none */
static int level_of(int light, int bayer)
{
    const int level = (light * (LEVELS / 4) + bayer * (ONE / 16)) / ONE * 4;
    return level < LEVELS / 2 ? level : LEVELS / 2 - 1;
}

static void draw_part(const SunFlareFrame *f, int which, const Part *p)
{
    static const int BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    static int16_t made[PARTS][LEVELS / 2][256];   /* kept while the palette and the part's colour stay */
    static uint8_t from[PARTS][3], palette[768];
    static Lit skies[PARTS][LEVELS / 2][16];
    if (memcmp(palette, f->palette, 768) != 0) memset(made, 0xff, sizeof made), memset(skies, 0, sizeof skies), memcpy(palette, f->palette, 768);
    if (memcmp(from[which], p->colour, 3) != 0) memset(made[which], 0xff, sizeof made[which]), memset(skies[which], 0, sizeof skies[which]), memcpy(from[which], p->colour, 3);
    uint16_t table[STEPS];
    part_table(p, table);
    const int cx = (int)lroundf(p->x), cy = (int)lroundf(p->y), r = (int)p->r, rr = r * r;
    if (rr <= 0) return;
    const uint32_t scale = (uint32_t)(((uint64_t)STEPS << 16) / (uint32_t)rr);
    for (int y = cy - r > f->box[1] ? cy - r : f->box[1]; y <= cy + r && y < f->box[3]; y++) {
        const int dy = y - cy, half = (int)sqrtf((float)(rr - dy * dy));
        const int first = cx - half > f->box[0] ? cx - half : f->box[0], last = cx + half < f->box[2] - 1 ? cx + half : f->box[2] - 1;
        uint8_t *const row = f->pixels + (size_t)y * (size_t)f->pitch;
        uint32_t *const under = f->plane + (size_t)y * (size_t)f->stride;
        const int *const bayer = BAYER[y & 3];
        for (int x = first; x <= last; x++) {
            const uint32_t d = (uint32_t)((x - cx) * (x - cx) + dy * dy), step = (uint32_t)((uint64_t)d * scale >> 16);
            const int level = level_of(table[step < STEPS ? step : STEPS - 1], bayer[x & 3]);
            if (level <= 0) continue;
            if (row[x] == f->marker) under[x] = lit_sky(f, skies[which][level], p->colour, under[x], level, bayer[x & 3]);
            else row[x] = lit(f, made[which][level], p->colour, row[x], level);
        }
    }
}

void sun_flare_draw(const SunFlareFrame *f, int x, int y, int height, const uint8_t colour[3], int percent)
{
    if (percent <= 0) return;
    const float k = (float)(percent > 100 ? 100 : percent) / 100.0f, h = (float)height;
    const float cx = (float)(f->box[0] + f->box[2]) * 0.5f, cy = (float)(f->box[1] + f->box[3]) * 0.5f;
    const float dx = cx - (float)x, dy = cy - (float)y;   /* the ghosts lie on the line through the frame's middle */
    const Part parts[PARTS] = {
        { (float)x, (float)y, h / 5.0f, 0.42f * k, { colour[0], colour[1], colour[2] }, 1 },
        { (float)x + dx * 0.7f, (float)y + dy * 0.7f, h / 48.0f, 0.12f * k, { 255, 200, 120 }, 0 },
        { (float)x + dx * 1.35f, (float)y + dy * 1.35f, h / 26.0f, 0.10f * k, { 140, 230, 160 }, 0 },
        { (float)x + dx * 1.8f, (float)y + dy * 1.8f, h / 15.0f, 0.08f * k, { 140, 170, 255 }, 0 },
    };
    for (int i = 0; i < PARTS; i++) draw_part(f, i, &parts[i]);
}

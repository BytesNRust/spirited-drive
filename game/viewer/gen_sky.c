#include "viewer/gen_sky.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

/* by the hour: the sky at the horizon and at the top, and its clouds */
static const uint8_t LOW[GEN_SKY_HOURS][3] = { { 236, 184, 160 }, { 180, 208, 236 }, { 250, 116, 40 }, { 30, 40, 70 } };
static const uint8_t TOP[GEN_SKY_HOURS][3] = { { 78, 104, 166 }, { 60, 105, 200 }, { 72, 52, 112 }, { 4, 6, 18 } };
static const uint8_t CLOUD[GEN_SKY_HOURS][3] = { { 250, 214, 204 }, { 246, 248, 252 }, { 252, 152, 112 }, { 44, 52, 74 } };
static const uint8_t SUN[GEN_SKY_HOURS][3] = { { 255, 224, 184 }, { 255, 250, 220 }, { 255, 212, 110 }, { 200, 210, 230 } };
static const uint8_t GROUND[GEN_SKY_HOURS][3] = { { 76, 68, 76 }, { 96, 100, 84 }, { 66, 48, 34 }, { 14, 16, 20 } };
static const uint8_t STAR[3] = { 190, 195, 210 };

void gen_sky_colour(GenSkyHour hour, float t, uint8_t rgb[3])
{
    const float k = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)((float)LOW[hour][c] + (float)(TOP[hour][c] - LOW[hour][c]) * k + 0.5f);
}

void gen_sky_cloud_colour(GenSkyHour hour, uint8_t rgb[3]) { memcpy(rgb, CLOUD[hour], 3); }

void gen_sky_sun_colour(GenSkyHour hour, uint8_t rgb[3]) { memcpy(rgb, SUN[hour], 3); }

void gen_sky_ground_colour(GenSkyHour hour, uint8_t rgb[3]) { memcpy(rgb, GROUND[hour], 3); }

enum { OCTAVES = 5, COARSE = 8, FINE = COARSE << (OCTAVES - 1) };

/* value noise in five octaves, each a whole number of cells across, so the picture tiles */
void gen_sky_clouds(GenSkyHour hour, uint8_t *cover)
{
    static float grid[OCTAVES][FINE * FINE];
    uint32_t n = 2463534242u + (uint32_t)hour * 2654435761u;
    for (int o = 0; o < OCTAVES; o++)
        for (int i = 0; i < FINE * FINE; i++) n ^= n << 13, n ^= n >> 17, n ^= n << 5, grid[o][i] = (float)(n & 0xFFFF) / 65535.0f;
    for (int y = 0; y < GEN_SKY_CLOUD_SIDE; y++)
        for (int x = 0; x < GEN_SKY_CLOUD_SIDE; x++) {
            float sum = 0.0f, amp = 0.5f;
            for (int o = 0; o < OCTAVES; o++, amp *= 0.55f) {
                const int cells = COARSE << o;
                const float fx = (float)x * (float)cells / GEN_SKY_CLOUD_SIDE, fy = (float)y * (float)cells / GEN_SKY_CLOUD_SIDE;
                const int ix = (int)fx, iy = (int)fy;
                float tx = fx - (float)ix, ty = fy - (float)iy;
                tx = tx * tx * (3 - 2 * tx), ty = ty * ty * (3 - 2 * ty);
                const float *const g = grid[o], *const up = g + (size_t)(iy % cells) * FINE, *const down = g + (size_t)((iy + 1) % cells) * FINE;
                const float a = up[ix % cells], b = up[(ix + 1) % cells], c = down[ix % cells], d = down[(ix + 1) % cells];
                sum += amp * ((a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty);
            }
            const float k = (sum - 0.56f) / 0.22f;
            cover[(size_t)y * GEN_SKY_CLOUD_SIDE + x] = (uint8_t)(k <= 0 ? 0 : k >= 1 ? 255 : 255 * k * k * (3 - 2 * k));
        }
}

int gen_sky_disc(int dx, int dy, int r)
{
    enum { SUB = 4 };   /* samples a side in the pixel, in eighths of it */
    const long radius = 2L * SUB * r;
    int inside = 0;
    for (int j = 0; j < SUB; j++)
        for (int i = 0; i < SUB; i++) {
            const long x = 2L * SUB * dx - SUB + 2 * i + 1, y = 2L * SUB * dy - SUB + 2 * j + 1;
            inside += x * x + y * y <= radius * radius;
        }
    return (inside * 255 + SUB * SUB / 2) / (SUB * SUB);
}

void gen_sky_sun_way(float azimuth, float elevation, int32_t way[3])
{
    const float flat = cosf(elevation) * (float)(1 << 20);
    way[0] = (int32_t)lrintf(flat * cosf(azimuth));
    way[1] = (int32_t)lrintf(sinf(elevation) * (float)(1 << 20));
    way[2] = (int32_t)lrintf(flat * sinf(azimuth));
}

static uint32_t xrgb(const float c[3], float dither)
{
    uint32_t word = 0;
    for (int i = 0; i < 3; i++) {
        const int v = (int)(c[i] + dither);
        word = word << 8 | (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
    return word;
}

/* rain and snow: the weather's colour at the horizon, darker overhead, covered all over in drifting clouds lighter and darker than it; no sun, no stars */
static void overcast_row(const GenSkyShot *s, uint32_t *row, int y, int step)
{
    const int w = s->width, up = s->line - y;
    const float focal = (float)w * 0.714f;
    const int32_t turn = (int32_t)((uint32_t)s->yaw << 8) >> 8;
    const float heading = (float)turn * 6.2831853f / 16777216.0f;
    float t = (float)up / (float)(s->height * 9 / 16);
    t = t > 1.0f ? 1.0f : t;
    const float distance = focal / ((float)up + 0.035f * focal) * 64.0f;
    const float near_horizon = up >= s->height / 10 ? 1.0f : (float)up / (float)(s->height / 10);
    for (int x = 0; x < w; x += step) {
        const float angle = atanf(((float)x - (float)w / 2) / focal) + heading;
        const int u = ((int)(cosf(angle) * distance) + s->drift) & (GEN_SKY_CLOUD_SIDE - 1), v = (int)(sinf(angle) * distance) & (GEN_SKY_CLOUD_SIDE - 1);
        const int u2 = (u * 3 + 137) & (GEN_SKY_CLOUD_SIDE - 1), v2 = (v * 3 + 59) & (GEN_SKY_CLOUD_SIDE - 1);   /* the same clouds, smaller: no bare patch */
        const float cloud = (float)(s->cover[(size_t)v * GEN_SKY_CLOUD_SIDE + u] + s->cover[(size_t)v2 * GEN_SKY_CLOUD_SIDE + u2]) / 510.0f;
        const float light = 1.0f + near_horizon * (cloud * 0.44f - 0.14f - 0.20f * t);
        float c[3];
        for (int i = 0; i < 3; i++) c[i] = (float)s->overcast[i] * light;
        const float dither = (float)(((x / step * 5 + y / step * 3) & 7) - 4) / 8.0f;
        const uint32_t word = xrgb(c, dither);
        for (int k = 0; k < step && x + k < w; k++) row[x + k] = word;
    }
}

/* a block of the sky, `step` pixels a side (the art's texels are that size), is one computed colour */
static void sky_row(const GenSkyShot *s, uint32_t *row, int y, int step)
{
    const int w = s->width, h = s->height, up = s->line - y;
    const float focal = (float)w * 0.714f;   /* 70 degrees across */
    const int32_t turn = (int32_t)((uint32_t)s->yaw << 8) >> 8;
    const float heading = (float)turn * 6.2831853f / 16777216.0f;
    float t = (float)up / (float)(h * 9 / 16);
    t = t > 1.0f ? 1.0f : t;
    t = sqrtf(t) * 0.5f + t * 0.5f;
    uint8_t base[3];
    gen_sky_colour(s->hour, t, base);
    const float distance = focal / ((float)up + 0.035f * focal) * 64.0f;   /* the cloud layer's on this row */
    const float fade = (up >= h / 14 ? 0.85f : 0.85f * (float)up / (float)(h / 14)) / 255.0f;
    for (int x = 0; x < w; x += step) {
        const float angle = atanf(((float)x - (float)w / 2) / focal) + heading;
        const int u = (int)(cosf(angle) * distance) & (GEN_SKY_CLOUD_SIDE - 1), v = (int)(sinf(angle) * distance) & (GEN_SKY_CLOUD_SIDE - 1);
        const float a = (float)s->cover[(size_t)v * GEN_SKY_CLOUD_SIDE + u] * fade;
        float c[3];
        for (int i = 0; i < 3; i++) c[i] = (float)base[i] + ((float)CLOUD[s->hour][i] - (float)base[i]) * a;
        if (s->hour == GEN_SKY_NIGHT && a < 0.2f && up > h / 20) {   /* stars fixed to the compass */
            const int across = (int)((float)turn * (6.2831853f / 16777216.0f) * focal) + x - w / 2 + 100000;
            uint32_t n = (uint32_t)(across / step) * 374761393u + (uint32_t)(up / step) * 668265263u;
            n = (n ^ (n >> 13)) * 1274126177u;
            if ((n ^ (n >> 16)) % 700u == 0)
                for (int i = 0; i < 3; i++) c[i] = (float)STAR[i];
        }
        const float dither = (float)(((x / step * 5 + y / step * 3) & 7) - 4) / 8.0f;   /* under one step: no banding */
        const uint32_t word = xrgb(c, dither);
        for (int k = 0; k < step && x + k < w; k++) row[x + k] = word;
    }
}

/* the sun's or moon's soft disc over a painted row, by the pixel; the clouds dim it */
static void disc_row(const GenSkyShot *s, uint32_t *row, int y)
{
    const int r = s->height / 40, dy = y - s->body_y;
    if (!s->body || dy < -r - 1 || dy > r + 1) return;
    for (int x = s->body_x - r - 1; x <= s->body_x + r + 1; x++) {
        if (x < 0 || x >= s->width) continue;
        const int cover = gen_sky_disc(x - s->body_x, dy, r);
        for (int shift = 16, i = 0; i < 3; i++, shift -= 8) {
            const int from = (int)(row[x] >> shift & 255), to = from + (SUN[s->hour][i] - from) * cover / 255;
            row[x] = (row[x] & ~(255u << shift)) | (uint32_t)to << shift;
        }
    }
}

void gen_sky_paint(const GenSkyShot *shot, uint32_t *out, int first, int last)
{
    const int step = shot->height >= 480 ? shot->height / 240 : 1;
    const float ground[3] = { GROUND[shot->hour][0], GROUND[shot->hour][1], GROUND[shot->hour][2] };
    for (int y = first; y < last; y++) {
        uint32_t *const row = out + (size_t)y * shot->width;
        if (shot->line - y < 0) {
            if (shot->overcast != NULL) {
                const float under[3] = { shot->overcast[0], shot->overcast[1], shot->overcast[2] };
                for (int x = 0; x < shot->width; x++) row[x] = xrgb(under, 0.0f);
            } else
                for (int x = 0; x < shot->width; x++) row[x] = xrgb(ground, 0.0f);
        }
        else if (y > first && y % step != 0)   /* the block's colour again (the discs go on after) */
            memcpy(row, row - shot->width, (size_t)shot->width * sizeof *row);
        else if (shot->overcast != NULL) overcast_row(shot, row, y - y % step, step);
        else sky_row(shot, row, y - y % step, step);
    }
    for (int y = first; y < last && y <= shot->line && shot->overcast == NULL; y++) disc_row(shot, out + (size_t)y * shot->width, y);
}

int gen_sky_tint(GenSkyHour hour, float tint[3])
{
    static const float DAWN[3] = { 0.90f, 0.74f, 0.72f }, DUSK[3] = { 0.98f, 0.66f, 0.38f };
    if (hour != GEN_SKY_DAWN && hour != GEN_SKY_DUSK) return 0;
    memcpy(tint, hour == GEN_SKY_DAWN ? DAWN : DUSK, 3 * sizeof *tint);
    return 1;
}

int gen_sky_cut(const uint8_t *art, const uint8_t *land, size_t n, uint8_t *out, int ceiling)
{
    uint8_t used[256] = { 0 };
    for (size_t i = 0; i < n; i++)
        if (land[i]) used[art[i]] = 1;
    int marker = ceiling;
    while (marker >= 0 && used[marker]) marker--;
    if (marker < 0) return -1;
    for (size_t i = 0; i < n; i++) out[i] = land[i] ? art[i] : (uint8_t)marker;
    return marker;
}

static void blend_under(const void *ctx, uint32_t *px, int x, int y, int n)
{
    const GenSkyUnder *u = ctx;
    const size_t at = (size_t)y * u->width + x;
    for (int i = 0; i < n; i++) {
        if (u->pixels[at + i] != u->marker) continue;
        if (u->flip == 0) {
            px[i] = u->sky[at + i];
            continue;
        }
        const int from = u->flip - (x + i);
        px[i] = u->sky[(size_t)y * u->width + (from < 0 ? 0 : from >= u->width ? u->width - 1 : from)];
    }
    const PlatformOverlay *next = u->next;
    if (next == NULL || y < next->y || y >= next->y + next->h) return;
    const int first = x > next->x ? x : next->x, last = x + n < next->x + next->w ? x + n : next->x + next->w;
    if (last > first) next->blend(next->ctx, px + (first - x), first, y, last - first);
}

int gen_sky_find(const uint8_t *pixels, int width, int height, uint8_t marker, GenSkyBox *box)
{
    enum { RUN = 16 };
    *box = (GenSkyBox){ width, -1, height, -1 };
    for (int y = 0; y < height; y++) {
        const uint8_t *const row = pixels + (size_t)y * width;
        for (const uint8_t *at = memchr(row, marker, (size_t)width); at != NULL;) {
            int end = (int)(at - row);
            const int start = end;
            while (end < width && row[end] == marker) end++;
            if (end - start >= RUN) {
                if (start < box->left) box->left = start;
                if (end - 1 > box->right) box->right = end - 1;
                if (y < box->top) box->top = y;
                box->bottom = y;
            }
            at = memchr(row + end, marker, (size_t)(width - end));
        }
    }
    return box->right >= 0;
}

PlatformOverlay gen_sky_under(const GenSkyUnder *under)
{
    return (PlatformOverlay){ .x = 0, .y = 0, .w = under->width, .h = under->height, .blend = blend_under, .ctx = under };
}

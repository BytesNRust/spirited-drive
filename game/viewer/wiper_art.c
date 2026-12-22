/* SPIKE (not for release): see wiper_art.h. The glass is one plane through the pivot, turned about the screen's horizontal axis by a rake found from the three points
 * (a tip at rest and a tip at the top are at the same distance from the pivot). One drawing lies flat just over the glass, the other stands on it along the arm. */
#include "viewer/wiper_art.h"

#include "viewer/layer_compose.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { int w, h; uint8_t *tone; } Art;   /* tone: 0..2 dark to light, 3 transparent */
typedef struct { float x, y, z; } V3;

static Art art_top, art_profile;
static float points[8];

static int art_read(const char *dir, const char *name, Art *a)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    int max = 0;
    if (f == NULL || fscanf(f, "P5 %d %d %d", &a->w, &a->h, &max) != 3 || a->w <= 0 || a->h <= 0 || a->w > 2048 || a->h > 512) { if (f) fclose(f); return 0; }
    fgetc(f);
    const size_t n = (size_t)a->w * (size_t)a->h;
    a->tone = malloc(n);
    const int ok = a->tone != NULL && fread(a->tone, 1, n, f) == n;
    fclose(f);
    if (ok)
        for (size_t i = 0; i < n; i++) a->tone[i] = a->tone[i] < 40 ? 0 : a->tone[i] < 100 ? 1 : a->tone[i] < 180 ? 2 : 3;
    return ok;
}

int wiper_art_active(void)
{
    static int state = -1;
    if (state >= 0) return state;
    const char *const dir = getenv("TNFS_WIPER_ART"), *const at = getenv("TNFS_WIPER_POINTS");
    state = dir != NULL && *dir != '\0' && at != NULL
         && sscanf(at, "%f,%f,%f,%f,%f,%f,%f,%f", &points[0], &points[1], &points[2], &points[3], &points[4], &points[5], &points[6], &points[7]) == 8
         && art_read(dir, "top.pgm", &art_top) && art_read(dir, "profile.pgm", &art_profile);
    return state;
}

static V3 add(V3 a, V3 b, float k) { return (V3){ a.x + b.x * k, a.y + b.y * k, a.z + b.z * k }; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return (V3){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }

/* the camera: x right, y down, z forward; the ray of a frame pixel has z = 1; the pivot is at depth 1 */
static V3 ray_of(float sx, float sy, float width) { return (V3){ (sx - width * 0.5f) / points[6], (sy - points[7]) / points[6], 1.0f }; }

/* where the ray of (sx, sy) meets the glass raked by `rake`, as (along the bottom edge, up the glass) from the pivot */
static void on_glass(float sx, float sy, float width, V3 pivot, float rake, float *a, float *b)
{
    const V3 u = { 1, 0, 0 }, v = { 0, -cosf(rake), sinf(rake) }, n = cross(u, v), d = ray_of(sx, sy, width);
    const V3 hit = add((V3){ 0, 0, 0 }, d, dot(pivot, n) / dot(d, n));
    const V3 from = add(hit, pivot, -1.0f);
    *a = dot(from, u), *b = dot(from, v);
}

/* one drawing on the plane origin + s*e + t*g: the ray's (s, t) in the drawing's texels, and its depth; the tone there, 3: none */
static int sample(const Art *art, V3 d, V3 origin, V3 e, V3 g, float texel, float t0, float *depth)
{
    const V3 n = cross(e, g);
    const float den = dot(d, n);
    if (fabsf(den) < 1e-6f) return 3;
    const float z = dot(origin, n) / den;
    if (z <= 0.05f) return 3;
    const V3 from = add((V3){ d.x * z, d.y * z, d.z * z }, origin, -1.0f);
    const int col = (int)floorf(dot(from, e) / texel), row = (int)floorf(t0 - dot(from, g) / texel);
    if (col < 0 || col >= art->w || row < 0 || row >= art->h) return 3;
    *depth = z;
    return art->tone[row * art->w + col];
}

static uint8_t nearest(const uint8_t palette[768], int r, int g, int b)
{
    int best = 0, best_d = 1 << 30;
    for (int j = 0; j < 255; j++) {
        const int dr = palette[j * 3] - r, dg = palette[j * 3 + 1] - g, db = palette[j * 3 + 2] - b, d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < best_d) best_d = d, best = j;
    }
    return (uint8_t)best;
}

void wiper_art_draw(uint8_t *pixels, int32_t pitch, const int32_t box[4], const WiperPass *w, uint32_t tick, const uint8_t palette[768])
{
    if (!wiper_art_active() || pixels == NULL || w == NULL || w->glass == NULL || w->count < 1) return;
    const float width = (float)(w->glass_w > 0 ? w->glass_w : 640), scale = w->glass_scale;
    const V3 pivot = ray_of(points[0], points[1], width), u = { 1, 0, 0 };
    float low = -1.0f, high = 1.0f, a0, b0, a1, b1;   /* radians of rake; negative: the top of the glass towards the eye */
    float rake = 0.0f, error_low = 0.0f;
    for (int i = 0; i <= 200; i++) {   /* the first rake, from upright outwards, where both tips are as far from the pivot */
        const float r = low + (high - low) * (float)i / 200.0f;
        on_glass(points[2], points[3], width, pivot, r, &a0, &b0), on_glass(points[4], points[5], width, pivot, r, &a1, &b1);
        const float error = hypotf(a0, b0) - hypotf(a1, b1);
        if (i > 0 && (error > 0.0f) != (error_low > 0.0f)) { rake = r; break; }
        error_low = error;
    }
    on_glass(points[2], points[3], width, pivot, rake, &a0, &b0), on_glass(points[4], points[5], width, pivot, rake, &a1, &b1);
    const float length = hypotf(a0, b0), from = atan2f(b0, a0), to = atan2f(b1, a1);
    const char *const pose = getenv("TNFS_WIPER_FRACTION");
    const float frac = pose != NULL && *pose != '\0' ? fminf(fmaxf(strtof(pose, NULL), 0.0f), 1.0f) : wiper_fraction(tick, w->timing), angle = from + (to - from) * frac;
    const V3 v = { 0, -cosf(rake), sinf(rake) }, out = { 0, sinf(rake), cosf(rake) };   /* up the glass, and out of it (away from the eye) */
    const V3 e = add(add((V3){ 0, 0, 0 }, u, cosf(angle)), v, sinf(angle));   /* along the arm */
    const V3 g = add(add((V3){ 0, 0, 0 }, u, -sinf(angle)), v, cosf(angle));   /* across it, in the glass */
    const float texel = length / (float)art_top.w;
    const V3 lying = add(pivot, out, texel * 8.0f), standing = pivot;
    static const uint8_t level[3] = { 3, 16, 40 };   /* percent of the palette's brightest component */
    int top_value = 0;
    for (int i = 0; i < 768; i++) if (palette[i] > top_value) top_value = palette[i];
    uint8_t ink[3];
    for (int i = 0; i < 3; i++) ink[i] = nearest(palette, top_value * level[i] / 100, top_value * level[i] / 100, top_value * level[i] / 100);
    const int gw = (int)width, bw = box[2] - box[0], bh = box[3] - box[1];
    for (int y = 0; y < bh; y++) {
        uint8_t *const row = pixels + (size_t)(box[1] + y) * (size_t)pitch + (size_t)box[0];
        for (int x = 0; x < bw; x++) {
            const int lx = (int)floorf(((float)x - w->glass_x) / scale), ly = (int)floorf(((float)y - w->glass_y) / scale);
            if (lx < 0 || lx >= gw || ly < 0 || ly >= 480) continue;
            if (w->glass[ly * gw + lx] == 0 && (w->nose == NULL || w->nose[ly * gw + lx] == LAYER_KEY)) continue;
            int covered = 0, tone = 3;
            for (int s = 0; s < 4; s++) {   /* 2x2 per pixel: the thin lines do not break up */
                const V3 d = ray_of(((float)x + 0.25f + 0.5f * (float)(s & 1) - w->glass_x) / scale, ((float)y + 0.25f + 0.5f * (float)(s >> 1) - w->glass_y) / scale, width);
                float z0 = 1e9f, z1 = 1e9f;
                const int flat = sample(&art_top, d, lying, e, g, texel, (float)art_top.h * 0.5f, &z0);
                const int side = sample(&art_profile, d, standing, e, out, texel, (float)art_profile.h, &z1);
                const int got = flat < 3 && side < 3 ? (z0 < z1 ? flat : side) : flat < 3 ? flat : side;
                if (got < 3) covered++, tone = got < tone ? got : tone;
            }
            if (covered >= 2) row[x] = ink[tone];
        }
    }
}

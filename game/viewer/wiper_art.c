/* port: see wiper_art.h. The glass is one plane through the pivot, turned about the screen's horizontal axis by a rake found from the three points (the two tips are
 * as far from the pivot). One drawing lies flat just over the glass, the other stands on it along the arm. */
#include "viewer/wiper_art.h"

#include "core/formats/png.h"
#include "viewer/layer_compose.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the camera the drawings are projected with: its focal length and the horizon's row, frame pixels */
#define FOCAL 320.0f
#define HORIZON 200.0f
#define PI 3.14159265f
enum { FRAME_W = 640, ART_LEFT = 352, ART_UP = 96 };   /* the 4:3 frame the drawings are projected on, and where it lies in the wide art */
enum { SEEN = 128, LIFT = 8 };   /* the alpha a texel shows from; the top drawing's height over the glass, in texels */

typedef struct { float x, y, z; } V3;

static V3 add(V3 a, V3 b, float k) { return (V3){ a.x + b.x * k, a.y + b.y * k, a.z + b.z * k }; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return (V3){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }

/* the camera: x right, y down, z forward; the ray of a frame pixel has z = 1; the pivot is at depth 1 */
static V3 ray_of(float sx, float sy, float width) { return (V3){ (sx - width * 0.5f) / FOCAL, (sy - HORIZON) / FOCAL, 1.0f }; }

/* where the ray of (sx, sy) meets the glass raked by `rake`, as (along the bottom edge, up the glass) from the pivot */
static void on_glass(float sx, float sy, float width, V3 pivot, float rake, float *a, float *b)
{
    const V3 u = { 1, 0, 0 }, v = { 0, -cosf(rake), sinf(rake) }, n = cross(u, v), d = ray_of(sx, sy, width);
    const V3 from = add(add((V3){ 0, 0, 0 }, d, dot(pivot, n) / dot(d, n)), pivot, -1.0f);
    *a = dot(from, u), *b = dot(from, v);
}

typedef struct { V3 pivot, u, v, out; float length, from, to; } Glass;

static Glass glass_of(const WiperPoints *p, float width)
{
    Glass g = { .pivot = ray_of(p->px, p->py, width), .u = { 1, 0, 0 } };
    float rake = 0.0f, last = 0.0f, a0, b0, a1, b1;
    for (int i = 0; i <= 400; i++) {   /* the first rake, from upright outwards, where both tips are as far from the pivot; negative: the top of the glass towards the eye */
        const float r = -1.0f + 2.0f * (float)i / 400.0f;
        on_glass(p->rx, p->ry, width, g.pivot, r, &a0, &b0), on_glass(p->tx, p->ty, width, g.pivot, r, &a1, &b1);
        const float error = hypotf(a0, b0) - hypotf(a1, b1);
        if (i > 0 && (error > 0.0f) != (last > 0.0f)) { rake = r - 0.005f * error / (error - last); break; }
        last = error;
    }
    on_glass(p->rx, p->ry, width, g.pivot, rake, &a0, &b0), on_glass(p->tx, p->ty, width, g.pivot, rake, &a1, &b1);
    g.length = hypotf(a0, b0), g.from = atan2f(b0, a0), g.to = atan2f(b1, a1);
    if (g.to - g.from > PI) g.from += 2.0f * PI;   /* the short way round: parked left and a hair under the pivot, atan2 puts rest and top a full turn apart */
    else if (g.from - g.to > PI) g.from -= 2.0f * PI;
    g.v = (V3){ 0, -cosf(rake), sinf(rake) }, g.out = (V3){ 0, sinf(rake), cosf(rake) };
    return g;
}

int wiper_art_points_read(const char *text, size_t size, WiperPoints out[WIPER_BLADES])
{
    int count = 0;
    for (size_t at = 0; at < size && count < WIPER_BLADES; at++) {
        if ((at > 0 && text[at - 1] != '\n') || size - at < 6 || memcmp(text + at, "wiper=", 6) != 0) continue;
        char line[96];
        snprintf(line, sizeof line, "%.*s", (int)(size - at - 6 < sizeof line - 1 ? size - at - 6 : sizeof line - 1), text + at + 6);
        line[strcspn(line, "\n")] = '\0';
        WiperPoints *const p = &out[count];
        if (sscanf(line, "%f %f %f %f %f %f", &p->px, &p->py, &p->rx, &p->ry, &p->tx, &p->ty) == 6) count++;
    }
    return count;
}

int wiper_art_picture(WiperPicture *p, const uint8_t *data, size_t size)
{
    uint32_t w = 0, h = 0;
    PngImage img = { 0 };
    if (png_size(data, size, &w, &h) != PNG_OK || w == 0 || h == 0 || w > WIPER_ART_MOST_W || h > WIPER_ART_MOST_H) return 0;
    if (png_read(data, size, &img) != PNG_OK) return 0;
    const size_t n = (size_t)w * h;
    uint8_t *const rgba = img.indexed ? NULL : malloc(n * 4), *const index = rgba != NULL ? malloc(n) : NULL;
    if (index != NULL) {
        memcpy(rgba, img.pixels, n * 4);
        free(p->rgba), free(p->index);
        *p = (WiperPicture){ (int)w, (int)h, rgba, index };
    } else free(rgba);
    png_free(img.pixels);
    return index != NULL;
}

void wiper_art_free(WiperArt *a)
{
    free(a->side.rgba), free(a->side.index), free(a->top.rgba), free(a->top.index);
    memset(a, 0, sizeof *a);
}

/* the drawing belongs to the art, not the screen: it is projected as on the 4:3 frame (art - (352, 96), a 640 frame), and a wide frame moves it with the art, so it is the same pixels at any width */
void wiper_art_place(WiperArt *a, const WiperPoints *points, int count, int width, int drop)
{
    a->count = count < WIPER_BLADES ? count : WIPER_BLADES;
    a->ox = (float)(width - FRAME_W) * 0.5f, a->oy = (float)drop;
    for (int i = 0; i < a->count; i++) {
        const WiperPoints *const p = &points[i];
        a->at[i] = (WiperPoints){ p->px - ART_LEFT, p->py - ART_UP, p->rx - ART_LEFT, p->ry - ART_UP, p->tx - ART_LEFT, p->ty - ART_UP };
    }
}

void wiper_art_blade(const WiperArt *a, int i, WiperBlade *out)
{
    const WiperPoints *const p = &a->at[i];
    const Glass g = glass_of(p, FRAME_W);
    *out = (WiperBlade){ .x = p->px + a->ox, .y = p->py + a->oy, .len = hypotf(p->rx - p->px, p->ry - p->py), .park = g.from, .top = g.to, .unseen = 1 };
    /* the glass's two axes on the screen (y up), a unit of each as long as `len`: the drops are wiped on the ellipse the drawing turns on */
    float along[2], up[2];
    for (int k = 0; k < 2; k++) {
        const V3 tip = add(g.pivot, k == 0 ? g.u : g.v, g.length);
        float *const to = k == 0 ? along : up;
        to[0] = ((float)FRAME_W * 0.5f + FOCAL * tip.x / tip.z - p->px) / out->len, to[1] = (p->py - (HORIZON + FOCAL * tip.y / tip.z)) / out->len;
    }
    out->ux = along[0], out->uy = along[1], out->vx = up[0], out->vy = up[1];
}

/* a drawing on the plane origin + s*e + t*g, `t0` rows down at the origin: the texel the ray meets and its depth; -1: none */
static int sample(const WiperPicture *art, V3 d, V3 origin, V3 e, V3 g, float texel, float t0, float *depth)
{
    if (art->rgba == NULL) return -1;
    const V3 n = cross(e, g);
    const float den = dot(d, n);
    if (fabsf(den) < 1e-9f) return -1;
    const float z = dot(origin, n) / den;
    if (z <= 0.05f) return -1;
    const V3 from = add((V3){ d.x * z, d.y * z, d.z * z }, origin, -1.0f);
    const int col = (int)floorf(dot(from, e) / texel), row = (int)floorf(t0 - dot(from, g) / texel);
    if (col < 0 || col >= art->w || row < 0 || row >= art->h || art->rgba[(size_t)(row * art->w + col) * 4 + 3] < SEEN) return -1;
    *depth = z;
    return art->index[row * art->w + col];
}

static void colours(WiperPicture *p, const uint8_t palette[768], const uint8_t usable[256])
{
    for (size_t i = 0; p->rgba != NULL && i < (size_t)p->w * (size_t)p->h; i++) {
        const uint8_t *const q = p->rgba + 4 * i;
        int best = 0, best_d = 1 << 30;
        for (int j = 0; j < 255 && q[3] >= SEEN; j++) {
            if (!usable[j]) continue;
            const int dr = palette[j * 3] - q[0], dg = palette[j * 3 + 1] - q[1], db = palette[j * 3 + 2] - q[2], d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
            if (d < best_d) best_d = d, best = j;
        }
        p->index[i] = (uint8_t)best;
    }
}

static void blade_draw(const WiperArt *a, const WiperPoints *p, uint8_t *pixels, int32_t pitch, const int32_t box[4], const WiperPass *w, float fraction)
{
    const Glass g = glass_of(p, FRAME_W);
    const float angle = g.from + (g.to - g.from) * fraction;
    const V3 e = add(add((V3){ 0, 0, 0 }, g.u, cosf(angle)), g.v, sinf(angle));          /* along the arm */
    const V3 across = add(add((V3){ 0, 0, 0 }, g.u, -sinf(angle)), g.v, cosf(angle));    /* across it, in the glass */
    /* the side drawing stands on the glass, its near side the eye's: up is out of the glass towards the eye */
    const V3 out = { -g.out.x, -g.out.y, -g.out.z };
    const float texel = g.length / (float)a->side.w;
    const V3 lying = add(g.pivot, out, texel * LIFT);
    const float top_texel = a->top.rgba != NULL ? g.length / (float)a->top.w : 1.0f;
    const float scale = w->glass_scale;
    const int gw = w->glass_w > 0 ? w->glass_w : 640, bw = box[2] - box[0], bh = box[3] - box[1], samples = fraction > 0.0f ? 4 : 1;
    const int side = gw > FRAME_W ? (gw - FRAME_W) / 2 : 0;
    for (int y = 0; y < bh; y++) {
        uint8_t *const row = pixels + (size_t)(box[1] + y) * (size_t)pitch + (size_t)box[0];
        for (int x = 0; x < bw; x++) {
            const int lx = (int)floorf(((float)x - w->glass_x) / scale), ly = (int)floorf(((float)y - w->glass_y) / scale);
            if (lx < 0 || lx >= gw || ly < 0 || ly >= 480) continue;
            /* on the glass or the nose under it; beyond the 4:3 middle of a wide frame the glass is stretched, not the wide art's, whose pictures cover what is not glass */
            if (lx >= side && lx < gw - side && w->glass[ly * gw + lx] == 0 && (w->nose == NULL || w->nose[ly * gw + lx] == LAYER_KEY)) continue;
            int covered = 0, ink = 0;
            for (int s = 0; s < samples; s++) {
                const float ox = samples == 1 ? 0.5f : 0.25f + 0.5f * (float)(s & 1), oy = samples == 1 ? 0.5f : 0.25f + 0.5f * (float)(s >> 1);
                const V3 d = ray_of(((float)x + ox - w->glass_x) / scale - a->ox, ((float)y + oy - w->glass_y) / scale - a->oy, FRAME_W);
                float z0 = 1e9f, z1 = 1e9f;
                const int flat = sample(&a->top, d, lying, e, across, top_texel, (float)a->top.h * 0.5f, &z0);
                const int standing = sample(&a->side, d, g.pivot, e, out, texel, (float)a->side.h, &z1);
                const int got = flat >= 0 && standing >= 0 ? (z0 < z1 ? flat : standing) : flat >= 0 ? flat : standing;
                if (got >= 0) covered++, ink = got;
            }
            if (covered * 2 >= samples) row[x] = (uint8_t)ink;
        }
    }
}

void wiper_art_draw(WiperArt *a, uint8_t *pixels, int32_t pitch, const int32_t box[4], const WiperPass *w, float fraction, const uint8_t palette[768], const uint8_t usable[256])
{
    if (a == NULL || a->side.rgba == NULL || pixels == NULL || w == NULL || w->glass == NULL) return;
    if (!a->made || memcmp(a->palette, palette, sizeof a->palette) != 0) {
        colours(&a->side, palette, usable), colours(&a->top, palette, usable);
        memcpy(a->palette, palette, sizeof a->palette);
        a->made = 1;
    }
    for (int i = 0; i < a->count; i++) blade_draw(a, &a->at[i], pixels, pitch, box, w, fraction);
}

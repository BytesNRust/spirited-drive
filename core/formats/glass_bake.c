/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see glass_bake.h. */
#include "formats/glass_bake.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SIDE = GLASS_BAKE_SIDE, PAD = 1 };

#define FRAME 1.6f   /* texels of black inside the outline, fading into the glass over one more */

typedef struct { float x, y, z; } Vec;

typedef struct {
    int group;                        /* the face the window's faces are joined under */
    Vec right, up, n;
    float a0, a1, b0, b1, depth;      /* its rectangle on the window's plane, and the plane's distance */
    int x, y, w, h;                   /* its cell in the picture, without the padding */
    int faces;
} Window;

typedef struct { float lo_y, hi_y, lo_s, hi_s; } Extent;

static Vec vec(const float p[3]) { return (Vec){ p[0], p[1], p[2] }; }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec add(Vec a, Vec b, float k) { return (Vec){ a.x + b.x * k, a.y + b.y * k, a.z + b.z * k }; }
static Vec cross(Vec a, Vec b) { return (Vec){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static Vec unit(Vec a, Vec otherwise)
{
    const float l = sqrtf(dot(a, a));
    return l > 1e-9f ? (Vec){ a.x / l, a.y / l, a.z / l } : otherwise;
}

static int root(Window *w, int i)
{
    while (w[i].group != i) i = w[i].group = w[w[i].group].group;
    return i;
}

static int same(const float a[3], const float b[3], float eps)
{
    return fabsf(a[0] - b[0]) <= eps && fabsf(a[1] - b[1]) <= eps && fabsf(a[2] - b[2]) <= eps;
}

/* 1 when no other face of the window has both ends of the face's edge `k`: the edge is on the window's outline */
/* the face's normal, as long as twice its area (Newell) */
static Vec normal_of(const GlassFace *f)
{
    Vec n = { 0, 0, 0 };
    for (int i = 0; i < f->corners; i++) n = add(n, cross(vec(f->pos[i]), vec(f->pos[(i + 1) % f->corners])), 1);
    return n;
}

/* 1 when the two faces share two corners, an edge, and lie within 53 degrees of each other: a windscreen and a side window that meet at the pillar
 * are two windows */
static int joined(const GlassFace *a, const GlassFace *b, float eps)
{
    int shared = 0;
    for (int i = 0; i < a->corners; i++)
        for (int k = 0; k < b->corners; k++)
            if (same(a->pos[i], b->pos[k], eps)) {
                shared++;
                break;
            }
    if (shared < 2) return 0;
    const Vec m = normal_of(a), n = normal_of(b);
    const float across = dot(m, n);
    return across * across >= 0.36f * dot(m, m) * dot(n, n);
}

static int outline(const GlassFace *faces, int count, Window *w, int i, int k, float eps)
{
    const float *a = faces[i].pos[k], *b = faces[i].pos[(k + 1) % faces[i].corners];
    for (int j = 0; j < count; j++) {
        if (j == i || root(w, j) != root(w, i)) continue;
        int has_a = 0, has_b = 0;
        for (int c = 0; c < faces[j].corners; c++) has_a |= same(a, faces[j].pos[c], eps), has_b |= same(b, faces[j].pos[c], eps);
        if (has_a && has_b) return 0;
    }
    return 1;
}

/* each window turned on its plane, by 45 degrees at most, so that its longest outline edge lies along the picture's rows or columns: the frame is
 * a straight line there, and steps on a slant */
static void straighten(const GlassFace *faces, int count, Window *w, float eps)
{
    for (int at = 0; at < count; at++) {
        if (w[at].group != at) continue;
        Window *g = &w[at];
        float longest = 0, turn = 0;
        for (int i = 0; i < count; i++) {
            if (root(w, i) != at) continue;
            for (int k = 0; k < faces[i].corners; k++) {
                const Vec d = add(vec(faces[i].pos[(k + 1) % faces[i].corners]), vec(faces[i].pos[k]), -1);
                const float a = dot(d, g->right), b = dot(d, g->up), l = a * a + b * b;
                if (l > longest && outline(faces, count, w, i, k, eps)) longest = l, turn = remainderf(atan2f(b, a), 1.57079633f);
            }
        }
        const Vec right = g->right, up = g->up, none = { 0, 0, 0 };
        g->right = add(add(none, right, cosf(turn)), up, sinf(turn));
        g->up = add(add(none, up, cosf(turn)), right, -sinf(turn));
    }
}

/* the windows: faces joined by their edges, each with the plane it is flattened onto and its rectangle there. `w` has one entry a face, and the
 * window's is its root's */
static void flatten(const GlassFace *faces, int count, Window *w, float eps)
{
    for (int i = 0; i < count; i++) w[i].group = i;
    for (int i = 0; i < count; i++)
        for (int k = i + 1; k < count; k++)
            if (joined(&faces[i], &faces[k], eps)) w[root(w, k)].group = root(w, i);
    for (int i = 0; i < count; i++) {   /* the normals, all turned the way of the first: a window's faces are not all wound alike */
        Window *g = &w[root(w, i)];
        const Vec n = normal_of(&faces[i]);
        g->n = add(g->n, n, dot(g->n, n) < 0 ? -1 : 1);
        g->faces++;
    }
    for (int i = 0; i < count; i++) {
        if (w[i].group != i) continue;
        Window *g = &w[i];
        g->n = unit(g->n, (Vec){ 0, 0, 1 });
        Vec up = add((Vec){ 0, 1, 0 }, g->n, -g->n.y);
        if (dot(up, up) < 0.09f) up = add((Vec){ 0, 0, 1 }, g->n, -g->n.z);   /* a roof window: forward is its top */
        g->up = unit(up, (Vec){ 0, 1, 0 });
        g->right = unit(cross(g->up, g->n), (Vec){ 1, 0, 0 });
        g->a0 = g->b0 = 1e30f, g->a1 = g->b1 = -1e30f;
    }
    straighten(faces, count, w, eps);
    for (int i = 0; i < count; i++) {
        Window *g = &w[root(w, i)];
        for (int k = 0; k < faces[i].corners; k++) {
            const Vec p = vec(faces[i].pos[k]);
            const float a = dot(p, g->right), b = dot(p, g->up);
            g->a0 = fminf(g->a0, a), g->a1 = fmaxf(g->a1, a), g->b0 = fminf(g->b0, b), g->b1 = fmaxf(g->b1, b);
            g->depth += dot(p, g->n) / (float)(faces[i].corners * g->faces);
        }
    }
}

/* the windows' cells at `scale` texels a unit, in rows, the tallest first; 0 when they do not fit */
static int pack(Window *w, const int *order, int windows, float scale)
{
    int x = 0, y = 0, row = 0;
    for (int i = 0; i < windows; i++) {
        Window *g = &w[order[i]];
        g->w = (int)ceilf((g->a1 - g->a0) * scale), g->h = (int)ceilf((g->b1 - g->b0) * scale);
        g->w = g->w < 1 ? 1 : g->w, g->h = g->h < 1 ? 1 : g->h;
        const int cw = g->w + 2 * PAD, ch = g->h + 2 * PAD;
        if (cw > SIDE) return 0;
        if (x + cw > SIDE) x = 0, y += row, row = 0;
        if (y + ch > SIDE) return 0;
        g->x = x + PAD, g->y = y + PAD;
        x += cw, row = ch > row ? ch : row;
    }
    return 1;
}

/* 1 when (x, y) is inside the face as the picture has it, or within a twentieth of a texel of it */
static int inside(const GlassFace *f, float x, float y)
{
    for (int t = 1; t + 1 < f->corners; t++) {
        const float *at[3] = { f->uv[0], f->uv[t], f->uv[t + 1] };
        const float area = (at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) - (at[2][0] - at[0][0]) * (at[1][1] - at[0][1]);
        if (fabsf(area) < 1e-6f) continue;
        int in = 1;
        for (int k = 0; in && k < 3; k++) {
            const float *a = at[k], *b = at[(k + 1) % 3];
            const float side = (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
            in = side * (area > 0 ? 1.0f : -1.0f) >= -0.05f * hypotf(b[0] - a[0], b[1] - a[1]);
        }
        if (in) return 1;
    }
    return 0;
}

/* dark grey glass, lighter at the top, with a soft streak of light across the car */
static void shade(uint8_t out[3], Vec p, const Extent *e)
{
    const float down = e->hi_y > e->lo_y ? (e->hi_y - p.y) / (e->hi_y - e->lo_y) : 0.5f;
    const float along = e->hi_s > e->lo_s ? (p.x + p.z - e->lo_s) / (e->hi_s - e->lo_s) : 0.5f;
    const float off = fabsf(along + 0.3f * down - 0.75f) / 0.14f;
    const float grey = 98 - 50 * fminf(fmaxf(down, 0), 1) + (off < 1 ? 26 * (1 - off) : 0);
    out[0] = out[1] = (uint8_t)grey, out[2] = (uint8_t)(grey + 4);
}

/* how far (x, y), in the picture's texels, is from the window's outline */
static float to_outline(const GlassFace *faces, int count, Window *w, int at, float x, float y, float eps)
{
    float least = 1e30f;
    for (int i = 0; i < count; i++) {
        if (root(w, i) != at) continue;
        for (int k = 0; k < faces[i].corners; k++) {
            const float *a = faces[i].uv[k], *b = faces[i].uv[(k + 1) % faces[i].corners];
            const float dx = b[0] - a[0], dy = b[1] - a[1], l = dx * dx + dy * dy;
            const float t = l > 0 ? fminf(fmaxf(((x - a[0]) * dx + (y - a[1]) * dy) / l, 0), 1) : 0;
            const float d = hypotf(x - a[0] - t * dx, y - a[1] - t * dy);
            if (d < least && outline(faces, count, w, i, k, eps)) least = d;
        }
    }
    return least;
}

/* the window's cell: glass where its faces are, black along their outline and around */
static void paint(const GlassFace *faces, int count, Window *w, int at, const Extent *e, float scale, float eps, uint8_t *rgb)
{
    const Window *g = &w[at];
    for (int y = g->y - PAD; y < g->y + g->h + PAD; y++)
        for (int x = g->x - PAD; x < g->x + g->w + PAD; x++) {
            const float u = (float)x + 0.5f, v = (float)y + 0.5f;
            int covered = 0;
            for (int i = 0; !covered && i < count; i++) covered = root(w, i) == at && inside(&faces[i], u, v);
            const float clear = covered ? fminf(fmaxf(to_outline(faces, count, w, at, u, v, eps) - FRAME + 0.5f, 0), 1) : 0;
            uint8_t *out = rgb + 3 * (y * SIDE + x);
            memset(out, 0, 3);
            if (clear <= 0) continue;
            const float a = g->a0 + (u - (float)g->x) / scale, b = g->b1 - (v - (float)g->y) / scale;
            shade(out, add(add((Vec){ g->n.x * g->depth, g->n.y * g->depth, g->n.z * g->depth }, g->right, a), g->up, b), e);
            for (int c = 0; c < 3; c++) out[c] = (uint8_t)((float)out[c] * clear);
        }
}

static Vec centre_of(const GlassFace *f)
{
    Vec c = { 0, 0, 0 };
    for (int k = 0; k < f->corners; k++) c = add(c, vec(f->pos[k]), 1.0f / (float)f->corners);
    return c;
}

/* the window of the face nearest to `f` */
static const Window *nearest(const GlassFace *faces, int count, Window *w, const GlassFace *f)
{
    const Vec c = centre_of(f);
    int best = 0;
    float least = 1e30f;
    for (int i = 0; i < count; i++) {
        const Vec d = add(centre_of(&faces[i]), c, -1);
        if (dot(d, d) < least) least = dot(d, d), best = i;
    }
    return &w[root(w, best)];
}

int glass_bake(GlassFace *faces, int count, GlassFace *others, int n_others, uint8_t rgb[GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3])
{
    memset(rgb, 0, SIDE * SIDE * 3);
    if (count <= 0) return 1;
    Extent e = { 1e30f, -1e30f, 1e30f, -1e30f };
    float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };
    for (int i = 0; i < count; i++)
        for (int k = 0; k < faces[i].corners; k++) {
            const float *p = faces[i].pos[k];
            for (int c = 0; c < 3; c++) lo[c] = fminf(lo[c], p[c]), hi[c] = fmaxf(hi[c], p[c]);
            e.lo_s = fminf(e.lo_s, p[0] + p[2]), e.hi_s = fmaxf(e.hi_s, p[0] + p[2]);
        }
    e.lo_y = lo[1], e.hi_y = hi[1];
    const float size = fmaxf(fmaxf(hi[0] - lo[0], hi[1] - lo[1]), hi[2] - lo[2]);

    Window *w = calloc((size_t)count, sizeof *w);
    int *order = malloc((size_t)count * sizeof *order);
    int ok = w != NULL && order != NULL, windows = 0;
    if (ok) {
        flatten(faces, count, w, size * 1e-4f);
        for (int i = 0; i < count; i++) {   /* the tallest first */
            if (w[i].group != i) continue;
            int at = windows++;
            for (; at > 0 && w[order[at - 1]].b1 - w[order[at - 1]].b0 < w[i].b1 - w[i].b0; at--) order[at] = order[at - 1];
            order[at] = i;
        }
        float fits = 0, most = size > 0 ? 2 * SIDE / size : 1;   /* the most texels a unit that fit, by halves */
        for (int i = 0; i < 40; i++) {
            const float mid = (fits + most) / 2;
            if (pack(w, order, windows, mid)) fits = mid;
            else most = mid;
        }
        ok = fits > 0 && pack(w, order, windows, fits);
        for (int i = 0; ok && i < count; i++) {
            const Window *g = &w[root(w, i)];
            for (int k = 0; k < faces[i].corners; k++) {
                const Vec p = vec(faces[i].pos[k]);
                faces[i].uv[k][0] = (float)g->x + (dot(p, g->right) - g->a0) * fits;
                faces[i].uv[k][1] = (float)g->y + (g->b1 - dot(p, g->up)) * fits;
            }
        }
        for (int i = 0; ok && i < windows; i++) paint(faces, count, w, order[i], &e, fits, size * 1e-4f, rgb);
        for (int i = 0; ok && i < n_others; i++) {   /* kept within its window's piece */
            const Window *g = nearest(faces, count, w, &others[i]);
            for (int k = 0; k < others[i].corners; k++) {
                const Vec p = vec(others[i].pos[k]);
                others[i].uv[k][0] = (float)g->x + fminf(fmaxf((dot(p, g->right) - g->a0) * fits, 0), (g->a1 - g->a0) * fits);
                others[i].uv[k][1] = (float)g->y + fminf(fmaxf((g->b1 - dot(p, g->up)) * fits, 0), (g->b1 - g->b0) * fits);
            }
        }
    }
    free(w), free(order);
    return ok;
}

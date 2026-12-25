/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See nfs3_model.h. */
#include "formats/nfs3_model.h"
#include "formats/car_paint.h"
#include "formats/car_mask_codec.h"
#include "formats/glass_bake.h"

#include "formats/png.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { WHEELS = 4, TWO_SIDED = 4, CLEAR_UNDER = 40, PAINT_UNDER = 200, HS_PAINT_FROM = 200, HS_PAINT_UNDER = 240, UNITS_PER_METRE = 130 };
enum { WINDOW = 0x28, SHINY = 0x2, BLACK_BELOW = 24, GLASS_MOST = 256, INTERIOR_PIECES = 3, HEAD_PIECE = 2 };   /* HS_PIECES' first three are inside the car */
/* 1 when a texel of this alpha is paint: High Stakes writes 223 or 224 there, and keeps the lower alphas for the cabin's own colour */
static int is_paint(const Nfs3Car *car, int alpha)
{
    return car->high_stakes ? alpha >= HS_PAINT_FROM && alpha < HS_PAINT_UNDER : alpha >= CLEAR_UNDER && alpha < PAINT_UNDER;
}

static const char *const WHEEL_NAMES[WHEELS] = { "wheel_fl", "wheel_fr", "wheel_rl", "wheel_rr" };

typedef struct {
    char *s;
    size_t len, cap;
    int failed, v, vt;                   /* the vertices and uvs written so far */
} Text;

static void put(Text *t, const char *format, ...)
{
    char line[160];
    va_list ap;
    va_start(ap, format);
    const int n = vsnprintf(line, sizeof line, format, ap);
    va_end(ap);
    if (t->failed || n < 0 || (size_t)n >= sizeof line) { t->failed = 1; return; }
    if (t->len + (size_t)n + 1 > t->cap) {
        const size_t cap = (t->cap + (size_t)n + 1) * 2;
        char *s = realloc(t->s, cap);
        if (s == NULL) { t->failed = 1; return; }
        t->s = s, t->cap = cap;
    }
    memcpy(t->s + t->len, line, (size_t)n + 1);
    t->len += (size_t)n;
}

/* High Stakes keeps the cabin, the driver, their head and the two mirrors apart from the body; NFS III has them in it */
static const char *const HS_PIECES[] = { ":OC", ":OD", ":OH", ":OLM", ":ORM" };
enum { PIECES = sizeof HS_PIECES / sizeof HS_PIECES[0] };

typedef struct {
    const Nfs3Part *body[1 + PIECES], *wheel[WHEELS];   /* the body part first, then the near model's High Stakes pieces */
    int n_body;
    const Nfs3Part *popup;   /* near only: the pop-up headlights, raised ("high headlights", in High Stakes ":OL"), or NULL */
} Level;

/* 1 when nothing of the body is over the driver's head (:OH): a roofless car */
static int open_car(const Nfs3Car *car)
{
    const Nfs3Part *head = NULL, *body = NULL;
    for (int i = 0; car->high_stakes && i < car->n_parts; i++) {
        if (head == NULL && strcmp(car->parts[i].name, HS_PIECES[HEAD_PIECE]) == 0) head = &car->parts[i];
        if (body == NULL && strncmp(car->parts[i].name, "high body", 9) == 0) body = &car->parts[i];
    }
    if (body == NULL && car->n_parts > 0) body = &car->parts[0];
    if (head == NULL || body == NULL || head->vertices == 0) return 0;
    float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
    for (int i = 0; i < head->vertices; i++)
        for (int k = 0; k < 3; k++) {
            const float x = car->vertices[head->first_vertex + i][k] + head->centre[k];
            lo[k] = x < lo[k] ? x : lo[k], hi[k] = x > hi[k] ? x : hi[k];
        }
    const float x = (lo[0] + hi[0]) / 2, y = (lo[1] + hi[1]) / 2, z = (lo[2] + hi[2]) / 2;
    for (int i = 0; i < body->triangles; i++) {
        float c[3][3];
        for (int k = 0; k < 3; k++)
            for (int a = 0; a < 3; a++) c[k][a] = car->vertices[body->first_vertex + car->triangles[body->first_triangle + i].v[k]][a] + body->centre[a];
        const float d = (c[1][2] - c[2][2]) * (c[0][0] - c[2][0]) + (c[2][0] - c[1][0]) * (c[0][2] - c[2][2]);
        if (fabsf(d) < 1e-9f) continue;
        const float a = ((c[1][2] - c[2][2]) * (x - c[2][0]) + (c[2][0] - c[1][0]) * (z - c[2][2])) / d;
        const float b = ((c[2][2] - c[0][2]) * (x - c[2][0]) + (c[0][0] - c[2][0]) * (z - c[2][2])) / d, rest = 1 - a - b;
        if (a >= -1e-3f && b >= -1e-3f && rest >= -1e-3f && a * c[0][1] + b * c[1][1] + rest * c[2][1] > y) return 0;
    }
    return 1;
}

/* the parts of the near or the far model */
static int level_parts(const Nfs3Car *car, int far, int discard, Level *out, ExchangeError *err)
{
    static const char *const FAR_BODIES[2] = { "med", "small body" };   /* "medium body", "Med FalconGT" */
    const Nfs3Part *high[WHEELS] = { NULL }, *medium[WHEELS] = { NULL };
    memset(out, 0, sizeof *out);
    const Nfs3Part *body = NULL;
    for (int b = 0; far && b < 2 && body == NULL; b++)
        for (int i = 0; i < car->n_parts && body == NULL; i++)
            if (strncasecmp(car->parts[i].name, FAR_BODIES[b], strlen(FAR_BODIES[b])) == 0 && strstr(car->parts[i].name, "wheel") == NULL)
                body = &car->parts[i];
    for (int i = 0; i < car->n_parts && body == NULL; i++)
        if (strncmp(car->parts[i].name, "high body", 9) == 0) body = &car->parts[i];
    /* else the first part, which is the near body in every car of the disc, whatever it is called ("body", "hi body", a model's name) */
    if (body == NULL && car->n_parts > 0 && strstr(car->parts[0].name, "wheel") == NULL) body = &car->parts[0];
    for (int i = 0; i < car->n_parts; i++) {
        const Nfs3Part *p = &car->parts[i];
        if (strstr(p->name, "wheel") == NULL || strncmp(p->name, "small", 5) == 0 || strncmp(p->name, "tiny", 4) == 0) continue;
        const int w = (p->centre[2] > 0 ? 0 : 2) + (p->centre[0] > 0);   /* by where it is: front is +z, left -x */
        (strncmp(p->name, "medium", 6) == 0 ? medium : high)[w] = p;
    }
    for (int w = 0; w < WHEELS; w++) {
        out->wheel[w] = medium[w] != NULL && (far || high[w] == NULL) ? medium[w] : high[w];
        if (out->wheel[w] == NULL || out->wheel[w]->vertices == 0) { exchange_fail(err, "the car has no wheel part for %s", WHEEL_NAMES[w]); return 0; }
    }
    if (body == NULL) { exchange_fail(err, "the car has no body part"); return 0; }
    out->body[out->n_body++] = body;
    for (int i = 0; !far && i < car->n_parts && out->popup == NULL; i++)
        if (strcmp(car->parts[i].name, car->high_stakes ? ":OL" : "high headlights") == 0) out->popup = &car->parts[i];
    for (int k = discard ? INTERIOR_PIECES : 0; !far && car->high_stakes && k < PIECES; k++)
        for (int i = 0; i < car->n_parts; i++)
            if (strcmp(car->parts[i].name, HS_PIECES[k]) == 0) { out->body[out->n_body++] = &car->parts[i]; break; }
    return 1;
}

static void vertex(Text *t, const Nfs3Part *p, const float v[3], double ground)
{
    put(t, "v %f %f %f\n", (double)v[0] + p->centre[0], (double)v[1] + p->centre[1] - ground, -((double)v[2] + p->centre[2]));
    t->v++;
}

/* where the windows' corners sit, to spread the glass picture over them: up is v, along and across together u */
typedef struct {
    float lo_u, hi_u, lo_v, hi_v;
    int glazed;   /* the car has windows of opaque glass */
    float (*baked)[3][2];   /* the default glass's place for each triangle of the car, in place of the spread; NULL: the spread */
} Panes;

static float along(const Nfs3Part *b, const float v[3]) { return v[2] + b->centre[2] + v[0] + b->centre[0]; }

static void glass_uv(const Panes *panes, const Nfs3Part *b, const float v[3], float *u, float *t)
{
    const float du = panes->hi_u - panes->lo_u, dv = panes->hi_v - panes->lo_v;
    *u = du > 0 ? (along(b, v) - panes->lo_u) / du : 0.5f;
    *t = dv > 0 ? (v[1] + b->centre[1] - panes->lo_v) / dv : 0.5f;
}

/* 1 when the triangle shows a black patch of the picture, at its middle and towards each corner */
static int black_patch(const Nfs3Triangle *tri, const uint8_t *rgba, int width, int height)
{
    static const float AT[4][3] = { { 1 / 3.0f, 1 / 3.0f, 1 / 3.0f }, { 0.7f, 0.15f, 0.15f }, { 0.15f, 0.7f, 0.15f }, { 0.15f, 0.15f, 0.7f } };
    for (int s = 0; s < 4; s++) {
        const float *w = AT[s];
        int x = (int)((w[0] * tri->u[0] + w[1] * tri->u[1] + w[2] * tri->u[2]) * (float)width);
        int y = (int)((1 - (w[0] * tri->t[0] + w[1] * tri->t[1] + w[2] * tri->t[2])) * (float)height);
        x = x < 0 ? 0 : x >= width ? width - 1 : x, y = y < 0 ? 0 : y >= height ? height - 1 : y;
        const uint8_t *p = rgba + 4 * ((size_t)y * (size_t)width + (size_t)x);
        if (p[0] + p[1] + p[2] >= 3 * BLACK_BELOW) return 0;
    }
    return 1;
}

/* which triangles are windows, one byte each (malloc'd). High Stakes flags them, and leaves them as they are with its cabin kept;
 * NFS III's are its shiny ones over a black patch */
static uint8_t *windows_of(const Nfs3Car *car, int discard, const uint8_t *rgba, int width, int height)
{
    uint8_t *window = calloc(car->n_triangles > 0 ? (size_t)car->n_triangles : 1, 1);
    for (int i = 0; window != NULL && i < car->n_triangles; i++) {
        const Nfs3Triangle *tri = &car->triangles[i];
        window[i] = car->high_stakes ? discard && (tri->flags & WINDOW) == WINDOW
                                     : (tri->flags & SHINY) != 0 && black_patch(tri, rgba, width, height);
    }
    return window;
}

/* a triangle of the body, its corners as the file has them or the other way round */
static void triangle(Text *t, const Nfs3Triangle *tri, int first_vertex, int reversed, const float u[3], const float v[3])
{
    for (int k = 0; k < 3; k++) put(t, "vt %f %f\n", (double)u[reversed ? 2 - k : k], (double)v[reversed ? 2 - k : k]);
    put(t, "f");
    for (int k = 0; k < 3; k++) put(t, " %d/%d", first_vertex + tri->v[reversed ? 2 - k : k] + 1, t->vt + k + 1);
    put(t, "\n");
    t->vt += 3;
}

/* the wheel as one flat face at the part's outer side */
static void wheel(Text *t, const Nfs3Car *car, const Nfs3Part *p, int w, double ground)
{
    float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
    for (int i = 0; i < p->vertices; i++)
        for (int k = 0; k < 3; k++) {
            const float x = car->vertices[p->first_vertex + i][k];
            lo[k] = x < lo[k] ? x : lo[k], hi[k] = x > hi[k] ? x : hi[k];
        }
    const int left = w % 2 == 0;
    const float x = left ? lo[0] : hi[0];
    const float quad[4][3] = { { x, lo[1], lo[2] }, { x, hi[1], lo[2] }, { x, hi[1], hi[2] }, { x, lo[1], hi[2] } };
    put(t, "o %s\nusemtl " NFS3_MODEL_MATERIAL "\n", WHEEL_NAMES[w]);
    const int first = t->v;
    for (int i = 0; i < 4; i++) vertex(t, p, quad[i], ground);
    /* as listed it faces -x once z is negated: turned round for the right side */
    if (left) put(t, "f %d %d %d %d\n", first + 1, first + 2, first + 3, first + 4);
    else put(t, "f %d %d %d %d\n", first + 4, first + 3, first + 2, first + 1);
}

/* the wheel part seen along its axis from outside, `size` square: its bounding box's y and z, each texel the outermost triangle's
 * there; clear where there is none. A PNG (png_free), NULL without memory */
static uint8_t *wheel_picture(const Nfs3Car *car, const Nfs3Part *p, int w, const uint8_t *tga, int width, int height, size_t *len)
{
    enum { SIZE = 96 };
    float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
    for (int i = 0; i < p->vertices; i++)
        for (int k = 0; k < 3; k++) {
            const float x = car->vertices[p->first_vertex + i][k];
            lo[k] = x < lo[k] ? x : lo[k], hi[k] = x > hi[k] ? x : hi[k];
        }
    uint8_t *out = calloc(SIZE * SIZE, 4), *png = NULL;
    float *depth = malloc(SIZE * SIZE * sizeof *depth);
    if (out == NULL || depth == NULL || hi[1] <= lo[1] || hi[2] <= lo[2]) { free(out), free(depth); return NULL; }
    for (int i = 0; i < SIZE * SIZE; i++) depth[i] = -1e9f;
    const float outward = w % 2 == 0 ? -1.0f : 1.0f;
    for (int i = 0; i < p->triangles; i++) {
        const Nfs3Triangle *tri = &car->triangles[p->first_triangle + i];
        float u[3], v[3], x[3];
        for (int k = 0; k < 3; k++) {
            const float *c = car->vertices[p->first_vertex + tri->v[k]];
            u[k] = (c[2] - lo[2]) / (hi[2] - lo[2]) * SIZE, v[k] = (hi[1] - c[1]) / (hi[1] - lo[1]) * SIZE, x[k] = c[0] * outward;
        }
        const float area = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
        if (area == 0) continue;
        for (int y = 0; y < SIZE; y++)
            for (int z = 0; z < SIZE; z++) {
                const float px = (float)z + 0.5f, py = (float)y + 0.5f;
                const float a = ((u[1] - px) * (v[2] - py) - (u[2] - px) * (v[1] - py)) / area;
                const float b = ((u[2] - px) * (v[0] - py) - (u[0] - px) * (v[2] - py)) / area, c = 1 - a - b;
                const float at = a * x[0] + b * x[1] + c * x[2];
                if (a < -1e-4f || b < -1e-4f || c < -1e-4f || at <= depth[y * SIZE + z]) continue;
                int tx = (int)((a * tri->u[0] + b * tri->u[1] + c * tri->u[2]) * (float)width);
                int ty = (int)((1 - (a * tri->t[0] + b * tri->t[1] + c * tri->t[2])) * (float)height);
                tx = tx < 0 ? 0 : tx >= width ? width - 1 : tx, ty = ty < 0 ? 0 : ty >= height ? height - 1 : ty;
                const uint8_t *texel = tga + 4 * ((size_t)ty * (size_t)width + (size_t)tx);
                if (texel[3] < CLEAR_UNDER) continue;
                depth[y * SIZE + z] = at;
                memcpy(out + 4 * (y * SIZE + z), texel, 3), out[4 * (y * SIZE + z) + 3] = 255;
            }
    }
    if (png_write_rgba(out, SIZE, SIZE, &png, len) != PNG_OK) png = NULL;
    free(out), free(depth);
    return png;
}

/* 1 when the triangle faces sideways at a flank of the car, not wholly behind the rear axle (`axle`, where the spoilers' fins are): with the
 * glass opaque only its outside is ever seen, and the back the disc also asks for would be drawn through the near flank (there is no depth
 * buffer) */
static int flank(const Nfs3Car *car, const Nfs3Part *b, const Nfs3Triangle *tri, float axle)
{
    const float *p = car->vertices[b->first_vertex + tri->v[0]], *q = car->vertices[b->first_vertex + tri->v[1]], *r = car->vertices[b->first_vertex + tri->v[2]];
    const float a[3] = { q[0] - p[0], q[1] - p[1], q[2] - p[2] }, c[3] = { r[0] - p[0], r[1] - p[1], r[2] - p[2] };
    const float n[3] = { a[1] * c[2] - a[2] * c[1], a[2] * c[0] - a[0] * c[2], a[0] * c[1] - a[1] * c[0] };
    const float x = (p[0] + q[0] + r[0]) / 3 + b->centre[0];
    const float front = fmaxf(p[2], fmaxf(q[2], r[2])) + b->centre[2];
    return front > axle && n[0] * n[0] > n[1] * n[1] && n[0] * n[0] > n[2] * n[2] && (x > 0.4f || x < -0.4f);
}

/* the body's triangles of one kind: `two` the double-sided ones (both ways), `windows` the glass's ones or the rest. A double-sided window stays
 * with the double-sided ones, drawn over the body, but only its front: the glass is opaque, and the far one's back was drawn through the near
 * door (there is no depth buffer). The body's own flanks likewise; its spoilers and High Stakes's mirrors keep both sides */
static void triangles_of(Text *t, const Nfs3Car *car, const Level *l, const int *first, int two, const Panes *panes, const uint8_t *window, int windows)
{
    for (int n = 0; n < l->n_body; n++)
        for (int i = 0; i < l->body[n]->triangles; i++) {
            const Nfs3Part *b = l->body[n];
            const Nfs3Triangle *tri = &car->triangles[b->first_triangle + i];
            if (!(tri->flags & TWO_SIDED) != !two || window[b->first_triangle + i] != windows) continue;
            float u[3], v[3];
            for (int k = 0; k < 3; k++) {
                u[k] = tri->u[k], v[k] = tri->t[k];
                if (windows && panes->baked != NULL) u[k] = panes->baked[b->first_triangle + i][k][0], v[k] = panes->baked[b->first_triangle + i][k][1];
                else if (windows) glass_uv(panes, b, car->vertices[b->first_vertex + tri->v[k]], &u[k], &v[k]);
            }
            triangle(t, tri, first[n], 0, u, v);
            if (two && !windows && !(panes->glazed && n == 0 && flank(car, b, tri, l->wheel[2]->centre[2]))) triangle(t, tri, first[n], 1, u, v);
        }
}

/* `window` marks the triangles that take the glass material */
static char *obj_of(const Nfs3Car *car, const Level *l, double ground, const uint8_t *window, float (*baked)[3][2])
{
    Text t = { 0 };
    put(&t, "mtllib body.mtl\no body\nusemtl " NFS3_MODEL_MATERIAL "\n");
    int first[1 + PIECES], two_sided = 0, windows = 0, two_windows = 0;   /* where each part's vertices start in the file */
    Panes panes = { 1e9f, -1e9f, 1e9f, -1e9f, 0, baked };
    for (int n = 0; n < l->n_body; n++) {
        const Nfs3Part *b = l->body[n];
        first[n] = t.v;
        for (int i = 0; i < b->vertices; i++) vertex(&t, b, car->vertices[b->first_vertex + i], ground);
        for (int i = 0; i < b->triangles; i++) {
            const Nfs3Triangle *tri = &car->triangles[b->first_triangle + i];
            const int pane = window[b->first_triangle + i];
            if (tri->flags & TWO_SIDED) two_sided |= !pane, two_windows |= pane;
            windows |= pane;
            for (int k = 0; pane && k < 3; k++) {
                const float *v = car->vertices[b->first_vertex + tri->v[k]];
                const float u = along(b, v), y = v[1] + b->centre[1];
                panes.lo_u = u < panes.lo_u ? u : panes.lo_u, panes.hi_u = u > panes.hi_u ? u : panes.hi_u;
                panes.lo_v = y < panes.lo_v ? y : panes.lo_v, panes.hi_v = y > panes.hi_v ? y : panes.hi_v;
            }
        }
    }
    panes.glazed = windows;
    triangles_of(&t, car, l, first, 0, &panes, window, 0);
    if (windows) {
        put(&t, "usemtl " NFS3_GLASS_MATERIAL "\n");
        triangles_of(&t, car, l, first, 0, &panes, window, 1);
    }
    if (two_sided || two_windows) put(&t, "o outside_two\nusemtl " NFS3_MODEL_MATERIAL "\n");
    if (two_sided) triangles_of(&t, car, l, first, 1, &panes, window, 0);
    if (two_windows) {
        put(&t, "usemtl " NFS3_GLASS_MATERIAL "\n");
        triangles_of(&t, car, l, first, 1, &panes, window, 1);
    }
    if (l->popup != NULL) {
        put(&t, "o popup\nusemtl " NFS3_MODEL_MATERIAL "\n");
        const int start = t.v;
        for (int i = 0; i < l->popup->vertices; i++) vertex(&t, l->popup, car->vertices[l->popup->first_vertex + i], ground);
        for (int i = 0; i < l->popup->triangles; i++) {
            const Nfs3Triangle *tri = &car->triangles[l->popup->first_triangle + i];
            float u[3], v[3];
            for (int k = 0; k < 3; k++) u[k] = tri->u[k], v[k] = tri->t[k];
            triangle(&t, tri, start, 0, u, v);
            if (tri->flags & TWO_SIDED) triangle(&t, tri, start, 1, u, v);
        }
    }
    for (int w = 0; w < WHEELS; w++) {
        wheel(&t, car, l->wheel[w], w, ground);
    }
    if (t.failed) { free(t.s); return NULL; }
    return t.s;
}

/* the level's window triangles not taken yet, as the baker takes them */
static int panes_of(const Nfs3Car *car, const Level *l, const uint8_t *window, uint8_t *taken, GlassFace *faces, int *which)
{
    int n = 0;
    for (int p = 0; p < l->n_body; p++) {
        const Nfs3Part *b = l->body[p];
        for (int i = 0; i < b->triangles; i++) {
            const int at = b->first_triangle + i;
            if (!window[at] || taken[at]) continue;
            taken[at] = 1, which[n] = at;
            faces[n].corners = 3;
            for (int k = 0; k < 3; k++)
                for (int c = 0; c < 3; c++) faces[n].pos[k][c] = car->vertices[b->first_vertex + car->triangles[at].v[k]][c] + b->centre[c];
            n++;
        }
    }
    return n;
}

/* the default glass of both models baked into one picture (formats/glass_bake.h): the picture into `rgb` and each window triangle's uvs into
 * `uv`; 0 without memory */
static int bake(const Nfs3Car *car, const Level *near, const Level *far, const uint8_t *window, float (*uv)[3][2], uint8_t *rgb)
{
    const size_t n = car->n_triangles > 0 ? (size_t)car->n_triangles : 1;
    uint8_t *taken = calloc(n, 1);
    GlassFace *faces = calloc(n, sizeof *faces);
    int *which = malloc(n * sizeof *which);
    int ok = taken != NULL && faces != NULL && which != NULL;
    if (ok) {
        const int close = panes_of(car, near, window, taken, faces, which);
        const int distant = panes_of(car, far, window, taken, faces + close, which + close);
        ok = close > 0 ? glass_bake(faces, close, faces + close, distant, rgb) : glass_bake(faces, distant, NULL, 0, rgb);
        for (int i = 0; ok && i < close + distant; i++)
            for (int k = 0; k < 3; k++)
                uv[which[i]][k][0] = faces[i].uv[k][0] / GLASS_BAKE_SIDE, uv[which[i]][k][1] = 1 - faces[i].uv[k][1] / GLASS_BAKE_SIDE;
    }
    free(taken), free(faces), free(which);
    return ok;
}

void nfs3_interior_default(Nfs3Interior *interior)
{
    /* a silver grey gradient, as the 1996 cars' windows are painted; `colour` is what a flat glass starts from */
    *interior = (Nfs3Interior){ .texture = 1, .colour = { 128, 130, 136 } };
}

/* the glass's picture and its mask into `out`, `baked` the default one (formats/glass_bake.h) or NULL; 0 with a reason */
static int glass_make(const Nfs3Interior *interior, const uint8_t *baked, Nfs3Model *out, ExchangeError *err)
{
    uint8_t *pixels = NULL;
    uint32_t width = 1, height = 1;
    if (interior->png != NULL) {
        PngImage image;
        if (png_read(interior->png, interior->png_len, &image) != PNG_OK) return exchange_fail(err, "the glass picture is not a PNG"), 0;
        if (image.indexed || image.width < 1 || image.height < 1 || image.width > GLASS_MOST || image.height > GLASS_MOST) {
            png_free(image.pixels);
            return exchange_fail(err, "the glass picture must be a colour PNG of at most %d by %d", GLASS_MOST, GLASS_MOST), 0;
        }
        width = image.width, height = image.height;
        pixels = malloc((size_t)width * height * 4);
        if (pixels != NULL) memcpy(pixels, image.pixels, (size_t)width * height * 4);
        png_free(image.pixels);
    } else {
        width = height = baked != NULL ? GLASS_BAKE_SIDE : 4;
        pixels = malloc((size_t)width * height * 4);
        for (size_t i = 0; pixels != NULL && i < (size_t)width * height; i++) memcpy(pixels + 4 * i, baked != NULL ? baked + 3 * i : interior->colour, 3);
    }
    const size_t n = (size_t)width * height;
    uint8_t *mask = malloc(n * 4);
    int ok = pixels != NULL && mask != NULL;
    for (size_t i = 0; ok && i < n; i++) {
        pixels[4 * i + 3] = 255;
        memset(mask + 4 * i, CAR_MASK_SHINE, 3), mask[4 * i + 3] = 255;
    }
    ok = ok && png_write_rgba(pixels, width, height, &out->glass, &out->glass_len) == PNG_OK &&
         png_write_rgba(mask, width, height, &out->glass_mask, &out->glass_mask_len) == PNG_OK;
    free(pixels), free(mask);
    if (!ok) exchange_fail(err, "out of memory");
    return ok;
}

/* the TGA's texels as RGBA, the top row first (malloc'd) */
/* `marked`: the header's "top row first" bit says the rows' order; else they are the bottom one first whatever it says */
static uint8_t *tga_rgba(const uint8_t *d, size_t len, int marked, int *width, int *height, ExchangeError *err)
{
    if (len < 18 || d[1] != 0 || d[2] != 2 || (d[16] != 24 && d[16] != 32)) { exchange_fail(err, "car00.tga is not an uncompressed true colour TGA"); return NULL; }
    const int w = d[12] | d[13] << 8, h = d[14] | d[15] << 8, bytes = d[16] / 8, top = marked && (d[17] & 0x20);
    const size_t at = 18 + (size_t)d[0];
    if (w < 1 || h < 1 || w > 1024 || h > 1024 || len < at + (size_t)w * h * bytes) { exchange_fail(err, "car00.tga is short or its size %d x %d is not a car's", w, h); return NULL; }
    uint8_t *out = malloc((size_t)w * h * 4);
    if (out == NULL) { exchange_fail(err, "out of memory"); return NULL; }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t *s = d + at + ((size_t)(top ? y : h - 1 - y) * w + x) * bytes;
            uint8_t *o = out + ((size_t)y * w + x) * 4;
            o[0] = s[2], o[1] = s[1], o[2] = s[0], o[3] = bytes == 4 ? s[3] : 255;
        }
    *width = w, *height = h;
    return out;
}

uint8_t *nfs3_tga_rgba(const uint8_t *d, size_t len, int *width, int *height, ExchangeError *err)
{
    return tga_rgba(d, len, 1, width, height, err);
}

/* a colour of the file (hue, saturation, brightness 0..255) as RGB 0..255 */
static void rgb_of(const Nfs3Colour *c, double rgb[3])
{
    const int in[3] = { c->hue, c->saturation, c->brightness };
    int of[3];
    for (int i = 0; i < 3; i++) of[i] = in[i] < 0 ? 0 : in[i] > 255 ? 255 : in[i];
    const double h = of[0] * 6.0 / 255, s = of[1] / 255.0, v = of[2];
    const int sector = (int)h % 6;
    const double f = h - (int)h, p = v * (1 - s), q = v * (1 - s * f), r = v * (1 - s * (1 - f));
    const double table[6][3] = { { v, r, p }, { q, v, p }, { p, v, r }, { p, q, v }, { r, p, v }, { v, p, q } };
    memcpy(rgb, table[sector], sizeof table[sector]);
}

/* the paint tinted with `colour`, its shading kept (the 90th brightest paint texel in a hundred is the colour itself); the ramp of its
 * shades, brightest first */
/* the brightness the paint's colour is met at: what a tenth of its texels reach or pass; `total` how many there are */
static int paint_reference(const Nfs3Car *car, const uint8_t *rgba, size_t n, size_t histogram[256], size_t *total)
{
    for (size_t i = 0; i < n; i++) {
        const uint8_t *p = rgba + 4 * i;
        if (is_paint(car, p[3])) histogram[(p[0] + p[1] + p[2]) / 3]++, (*total)++;
    }
    int reference = 255;
    for (size_t above = 0; reference > 1; reference--)
        if ((above += histogram[reference]) * 10 > *total) break;
    return reference;
}

/* `colour` with the texel's own shading */
static void tint_texel(uint8_t *p, const double colour[3], int reference)
{
    const double light = (p[0] + p[1] + p[2]) / 3.0 / reference;
    for (int k = 0; k < 3; k++) {
        const double c = colour[k] * (light < 1.25 ? light : 1.25);
        p[k] = (uint8_t)(c < 255 ? c : 255);
    }
}

void nfs3_tint(const Nfs3Car *car, uint8_t *rgba, size_t n, const Nfs3Colour *colour)
{
    size_t histogram[256] = { 0 }, total = 0;
    const int reference = paint_reference(car, rgba, n, histogram, &total);
    double rgb[3];
    rgb_of(colour, rgb);
    for (size_t i = 0; i < n; i++) {
        uint8_t *p = rgba + 4 * i;
        if (!is_paint(car, p[3])) continue;
        tint_texel(p, rgb, reference);
        p[3] = 255;
    }
}

static void paint(const Nfs3Car *car, uint8_t *rgba, size_t n, const double colour[3], uint8_t ramp[NFS3_RAMP * 3])
{
    size_t histogram[256] = { 0 }, total = 0;
    const int reference = paint_reference(car, rgba, n, histogram, &total);
    for (size_t i = 0; i < n; i++) {
        uint8_t *p = rgba + 4 * i;
        if (p[3] < CLEAR_UNDER) { memset(p, 0, 4); continue; }
        if (is_paint(car, p[3])) tint_texel(p, colour, reference);
        p[3] = 255;
    }
    /* the shades: the paint's brightness at 23 evenly spaced places of its texels, the brightest first */
    int level = 255;
    size_t above = 0;
    for (int i = 0; i < NFS3_RAMP; i++) {
        const size_t want = total * (size_t)(2 * i + 1) / (2 * NFS3_RAMP);
        while (level > 0 && above + histogram[level] <= want) above += histogram[level--];
        const double light = total ? (double)level / reference : 1.25 - (double)i / NFS3_RAMP;
        for (int k = 0; k < 3; k++) {
            const double c = colour[k] * (light < 1.25 ? light : 1.25);
            ramp[3 * i + k] = (uint8_t)((int)(c < 255 ? c : 255) >> 2);
        }
    }
}

void nfs3_paints_format(const uint8_t rgb[][3], const char *const *names, int n, char *out, size_t cap)
{
    ModPaint paints[MOD_INI_PAINTS_MAX];
    const char *words[MOD_INI_PAINTS_MAX];
    int count = 0;
    for (int i = 0; i < n && count < MOD_INI_PAINTS_MAX; i++) {
        ModPaint *p = &paints[count];
        memcpy(p->rgb, rgb[i], 3);
        int k = 0;
        while (k < count && memcmp(paints[k].rgb, p->rgb, 3) != 0) k++;
        if (k < count) continue;
        words[count] = names != NULL && names[i][0] != '\0' ? names[i] : car_paint_rgb_word(p->rgb);   /* the disc's, or its hue */
        int same = 1;
        for (k = 0; k < count; k++) same += strcasecmp(words[k], words[count]) == 0;
        if (same > 1) snprintf(p->name, sizeof p->name, "%.*s %d", MOD_INI_PAINT_NAME_MAX - 3, words[count], same);
        else snprintf(p->name, sizeof p->name, "%s", words[count]);
        count++;
    }
    char why[160];
    out[0] = '\0';
    if (count > 1 && !mod_ini_paints_format(paints, count, out, cap, why, sizeof why)) out[0] = '\0';
}

/* the car's primary colours as mod.ini's paints=, in the file's order */
static void paints_of(const Nfs3Car *car, char *out, size_t cap)
{
    uint8_t rgb[NFS3_COLOURS][3];
    const char *names[NFS3_COLOURS];
    int n = 0;
    for (; n < car->n_colours && n < NFS3_COLOURS; n++) {
        double c[3];
        rgb_of(&car->primary[n], c);
        for (int k = 0; k < 3; k++) rgb[n][k] = (uint8_t)(c[k] + 0.5);
        names[n] = car->colour_name[n];
    }
    nfs3_paints_format((const uint8_t (*)[3])rgb, names, n, out, cap);
}

/* the car mask of the picture: transparent where it is paint, white (left as it is) elsewhere; a PNG (png_free), NULL without memory */
/* the FCE's light point's lamp: HF.. a headlight, TR.. a tail light (braking), R... reverse (High Stakes); 0 for the others (sirens, below) */
static int lamp_of(const Nfs3Dummy *d)
{
    return d->name[0] == 'H' ? CAR_MASK_HEADLIGHT : d->name[0] == 'T' ? CAR_MASK_BRAKE : d->name[0] == 'R' ? CAR_MASK_REVERSE : 0;
}

/* the class of the lamp of kind `only` (0: any but reverse) whose point is within reach of `at` (car coordinates), 0 for none */
static int lamp_at(const Nfs3Car *car, const float at[3], int only)
{
    static const float REACH[3] = { 0.15f, 0.09f, 0.25f };   /* half sizes, metres: wide, low and deep, as a lamp is */
    for (int i = 0; i < car->n_dummies; i++) {
        float far = 0;
        for (int k = 0; k < 3; k++) { const float d = (at[k] - car->dummies[i].at[k]) / REACH[k]; far += d * d; }
        const int lamp = lamp_of(&car->dummies[i]);
        if (far <= 1.0f && lamp != 0 && (only ? lamp == only : lamp != CAR_MASK_REVERSE)) return lamp;
    }
    return 0;
}

/* a white (clear) lens: light and pale, unlike a red or amber one, and not the paint */
static int white_lens(const Nfs3Car *car, const uint8_t *p)
{
    const int hi = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]);
    const int lo = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
    return !is_paint(car, p[3]) && hi >= 110 && (hi - lo) * 100 <= hi * 35;
}

/* a police car's light bar has points S... (NFS III SM.., High Stakes SB.., SR.., SW..); on one NFS III police car they have no name and
 * are the points up on the roof */
static int siren(const Nfs3Dummy *d)
{
    return d->name[0] == 'S' || (d->name[0] == '\0' && d->at[1] > 0.4f && fabsf(d->at[0]) > 0.15f);
}

static int siren_at(const Nfs3Car *car, const float at[3])
{
    static const float REACH[3] = { 0.25f, 0.12f, 0.2f };   /* half sizes, metres: a bar is wider than a lamp */
    for (int i = 0; i < car->n_dummies; i++) {
        float far = 0;
        for (int k = 0; k < 3; k++) { const float d = (at[k] - car->dummies[i].at[k]) / REACH[k]; far += d * d; }
        if (far <= 1.0f && siren(&car->dummies[i])) return 1;
    }
    return 0;
}

/* a coloured lens (red, blue, amber), not the paint: the clear segments, the roof under the bar and the black frame do not flash */
static int coloured_lens(const Nfs3Car *car, const uint8_t *p)
{
    const int hi = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]);
    const int lo = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
    return !is_paint(car, p[3]) && hi >= 80 && (hi - lo) * 100 >= hi * 50;
}

/* each texel of the body's triangles that lies at a light point gets its lamp's grey in `mask` (RGBA, the texture's size). The reverse
 * lamp is the white lens at a reverse point, or at a tail light on a car without one (NFS III has no such points) */
static void lamps_on(const Nfs3Car *car, const Level *l, const uint8_t *rgba, uint8_t *mask, int width, int height)
{
    int pointed = 0;
    for (int i = 0; i < car->n_dummies; i++) pointed |= lamp_of(&car->dummies[i]) == CAR_MASK_REVERSE;
    for (int n = 0; n < l->n_body + (l->popup != NULL); n++)
        for (int i = 0; i < (n < l->n_body ? l->body[n] : l->popup)->triangles; i++) {
            const Nfs3Part *p = n < l->n_body ? l->body[n] : l->popup;
            const int lid = n >= l->n_body;   /* a headlight on the pop-up lid glows only with the lid up */
            const Nfs3Triangle *tri = &car->triangles[p->first_triangle + i];
            float u[3], v[3], lo_u = 1, hi_u = 0, lo_v = 1, hi_v = 0;
            for (int k = 0; k < 3; k++) {
                u[k] = tri->u[k], v[k] = 1 - tri->t[k];   /* the picture's rows go down */
                lo_u = u[k] < lo_u ? u[k] : lo_u, hi_u = u[k] > hi_u ? u[k] : hi_u;
                lo_v = v[k] < lo_v ? v[k] : lo_v, hi_v = v[k] > hi_v ? v[k] : hi_v;
            }
            const float area = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
            if (area == 0) continue;
            const int x0 = lo_u < 0 ? 0 : (int)(lo_u * (float)width), y0 = lo_v < 0 ? 0 : (int)(lo_v * (float)height);
            const int x1 = hi_u >= 1 ? width - 1 : (int)(hi_u * (float)width), y1 = hi_v >= 1 ? height - 1 : (int)(hi_v * (float)height);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    const float pu = ((float)x + 0.5f) / (float)width, pv = ((float)y + 0.5f) / (float)height;
                    const float a = ((u[1] - pu) * (v[2] - pv) - (u[2] - pu) * (v[1] - pv)) / area;
                    const float b = ((u[2] - pu) * (v[0] - pv) - (u[0] - pu) * (v[2] - pv)) / area, c = 1 - a - b;
                    if (a < -1e-4f || b < -1e-4f || c < -1e-4f) continue;
                    float at[3];
                    for (int k = 0; k < 3; k++)
                        at[k] = p->centre[k] + a * car->vertices[p->first_vertex + tri->v[0]][k] + b * car->vertices[p->first_vertex + tri->v[1]][k] +
                                c * car->vertices[p->first_vertex + tri->v[2]][k];
                    const size_t texel = (size_t)y * (size_t)width + (size_t)x;
                    int lamp = lamp_at(car, at, 0);
                    if (white_lens(car, rgba + 4 * texel) &&
                        (pointed ? lamp_at(car, at, CAR_MASK_REVERSE) != 0 : lamp == CAR_MASK_BRAKE))
                        lamp = CAR_MASK_REVERSE;
                    if (lamp == CAR_MASK_HEADLIGHT && !lid && l->popup != NULL) continue;   /* pop-ups: the body's would glow with the lids down */
                    if (lamp == 0 && coloured_lens(car, rgba + 4 * texel) && siren_at(car, at))
                        lamp = at[0] < 0 ? CAR_MASK_POLICE_LEFT : CAR_MASK_POLICE_RIGHT;
                    if (lamp != 0) memset(mask + 4 * ((size_t)y * (size_t)width + (size_t)x), lid && lamp == CAR_MASK_HEADLIGHT ? CAR_MASK_POPUP : lamp, 3);
                }
        }
}

/* the body texture's mask: with colours to choose, black is paint and white is kept; with the car's lamps, their greys over it (the
 * rest of a car of one colour shines as body) */
static uint8_t *mask_of(const Nfs3Car *car, const Level *near, const uint8_t *rgba, int width, int height, int paints, size_t *len)
{
    const size_t n = (size_t)width * height;
    uint8_t *mask = malloc(n * 4), *png = NULL;
    if (mask == NULL) return NULL;
    memset(mask, paints ? CAR_MASK_MATTE : CAR_MASK_BODY, n * 4);
    for (size_t i = 0; i < n; i++) {
        mask[4 * i + 3] = 255;
        if (paints && is_paint(car, rgba[4 * i + 3])) memset(mask + 4 * i, 0, 4);
    }
    lamps_on(car, near, rgba, mask, width, height);
    if (png_write_rgba(mask, (uint32_t)width, (uint32_t)height, &png, len) != PNG_OK) png = NULL;
    free(mask);
    return png;
}

void nfs3_reverse_points(Nfs3Car *car, const char *code)
{
    if (strcmp(code, "CORV") != 0 && strcmp(code, "VCOP") != 0) return;
    for (int i = 0; i < car->n_dummies; i++)
        if (lamp_of(&car->dummies[i]) == CAR_MASK_REVERSE) return;
    for (int side = -1; side <= 1 && car->n_dummies < NFS3_DUMMIES; side += 2) {
        Nfs3Dummy *d = &car->dummies[car->n_dummies++];
        *d = (Nfs3Dummy){ .at = { 0.28f * (float)side, -0.015f, -2.28f } };
        memcpy(d->name, side < 0 ? "RWLN" : "RWRN", 5);
    }
}

int nfs3_model_make(const Nfs3Car *car, const uint8_t *tga, size_t tga_len, double wheelbase, const Nfs3Interior *interior, Nfs3Model *out,
                    ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    Nfs3Interior plain;
    nfs3_interior_default(&plain);
    if (interior == NULL) interior = &plain;
    const int open = open_car(car);
    const int discard = car->high_stakes && (interior->choice == NFS3_INTERIOR_DISCARD || (interior->choice == NFS3_INTERIOR_AUTO && !open));
    Level near, far;
    if (!level_parts(car, 0, discard, &near, err) || !level_parts(car, 1, discard, &far, err)) return 0;
    double ground = 1e9;
    for (int w = 0; w < WHEELS; w++)
        for (int i = 0; i < near.wheel[w]->vertices; i++) {
            const double y = (double)car->vertices[near.wheel[w]->first_vertex + i][1] + near.wheel[w]->centre[1];
            ground = y < ground ? y : ground;
        }
    const double mesh_base = (double)(near.wheel[0]->centre[2] + near.wheel[1]->centre[2] - near.wheel[2]->centre[2] - near.wheel[3]->centre[2]) / 2;
    out->high_stakes = car->high_stakes, out->open_car = open, out->discarded = discard;
    out->scale = UNITS_PER_METRE * (wheelbase > 0 && mesh_base > 0 ? wheelbase / mesh_base : 0.955);
    int width = 0, height = 0;
    uint8_t *rgba = tga_rgba(tga, tga_len, !car->tga_mark_wrong, &width, &height, err);
    if (rgba == NULL) { nfs3_model_free(out); return 0; }
    double colour[3] = { 128, 128, 128 };
    if (car->n_colours > 0) rgb_of(&car->primary[0], colour);
    paints_of(car, out->paints, sizeof out->paints);
    int lamps = 0;
    for (int i = 0; i < car->n_dummies; i++) lamps |= lamp_of(&car->dummies[i]) | siren(&car->dummies[i]);
    const int paints = out->paints[0] != '\0', masked = paints || lamps != 0;
    if (masked) out->mask = mask_of(car, &near, rgba, width, height, paints, &out->mask_len);
    uint8_t *window = windows_of(car, discard, rgba, width, height);   /* before the paint: the glass is found by the disc's black */
    int glazed = discard;
    for (int i = 0; window != NULL && i < car->n_triangles; i++) glazed |= window[i];
    paint(car, rgba, (size_t)width * height, colour, out->ramp);
    out->wheel = wheel_picture(car, near.wheel[0], 0, rgba, width, height, &out->wheel_len);
    const PngResult r = png_write_rgba(rgba, (uint32_t)width, (uint32_t)height, &out->png, &out->png_len);
    free(rgba);
    float (*uv)[3][2] = NULL;
    uint8_t *baked = NULL;
    int ready = window != NULL;
    if (ready && glazed && interior->png == NULL && interior->texture) {
        uv = calloc(car->n_triangles > 0 ? (size_t)car->n_triangles : 1, sizeof *uv);
        baked = malloc((size_t)GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3);
        ready = uv != NULL && baked != NULL && bake(car, &near, &far, window, uv, baked);
    }
    out->high = ready ? obj_of(car, &near, ground, window, uv) : NULL;
    out->low = ready ? obj_of(car, &far, ground, window, uv) : NULL;
    free(window), free(uv);
    const int glassed = !glazed || glass_make(interior, baked, out, err);
    free(baked);
    if (!glassed) {
        nfs3_model_free(out);
        return 0;
    }
    if (r != PNG_OK || out->high == NULL || out->low == NULL || (masked && out->mask == NULL) || out->wheel == NULL) {
        exchange_fail(err, "out of memory");
        nfs3_model_free(out);
        return 0;
    }
    return 1;
}

void nfs3_model_free(Nfs3Model *model)
{
    free(model->high), free(model->low);
    png_free(model->png);
    png_free(model->mask);
    png_free(model->wheel);
    png_free(model->glass);
    png_free(model->glass_mask);
    memset(model, 0, sizeof *model);
}

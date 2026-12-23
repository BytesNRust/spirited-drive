/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See gt2_car_model.h. */
#include "formats/gt2_car_model.h"

#include "formats/car_mask_codec.h"
#include "formats/png.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PICTURE = 256, WHEEL_PICTURE = 96, RIM = 48, UNITS_PER_METRE = 130 };
static const float DEFAULT_RADIUS = 0.31f, DECAL_LIFT = 0.015f;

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

/* 1 when the middle of texel x, y is inside the face's uv polygon, or on its bounding box's edge */
static int covers(const Gt2Face *f, int x, int y, int lo_u, int hi_u, int lo_t, int hi_t)
{
    if (x == lo_u || x == hi_u || y == lo_t || y == hi_t) return 1;
    const float px = (float)x + 0.5f, py = (float)y + 0.5f;
    int hit = 0;
    for (int i = 0, j = f->corners - 1; i < f->corners; j = i++)
        if (((float)f->t[i] > py) != ((float)f->t[j] > py) &&
            px < (float)(f->u[j] - f->u[i]) * (py - (float)f->t[i]) / (float)(f->t[j] - f->t[i]) + (float)f->u[i])
            hit = !hit;
    return hit;
}

/* the face's texels baked into `rgba` (NULL: only counted) in paint `paint`; the share of them that are clear */
static float bake_face(const Gt2Picture *p, int paint, const Gt2Face *f, uint8_t *rgba)
{
    int lo_u = f->u[0], hi_u = f->u[0], lo_t = f->t[0], hi_t = f->t[0], texels = 0, clear = 0;
    for (int i = 1; i < f->corners; i++) {
        lo_u = f->u[i] < lo_u ? f->u[i] : lo_u, hi_u = f->u[i] > hi_u ? f->u[i] : hi_u;
        lo_t = f->t[i] < lo_t ? f->t[i] : lo_t, hi_t = f->t[i] > hi_t ? f->t[i] : hi_t;
    }
    for (int y = lo_t; y <= hi_t && y < GT2_SHEET_H; y++)
        for (int x = lo_u; x <= hi_u; x++) {
            if (!covers(f, x, y, lo_u, hi_u, lo_t, hi_t)) continue;
            const uint16_t c = p->palettes[paint][f->palette & 15][p->sheet[y][x] & 15];
            texels++, clear += c == 0;
            if (rgba == NULL || c == 0) continue;
            uint8_t *o = rgba + 4 * ((size_t)y * PICTURE + (size_t)x);
            o[0] = (uint8_t)((c & 31) * 8), o[1] = (uint8_t)((c >> 5 & 31) * 8), o[2] = (uint8_t)((c >> 10 & 31) * 8), o[3] = 255;
        }
    return texels ? (float)clear / (float)texels : 0;
}

static int same_corners(const Gt2Lod *lod, const Gt2Face *a, const Gt2Face *b)
{
    if (a->corners != b->corners) return 0;
    for (int i = 0; i < a->corners; i++) {
        int k = 0;
        while (k < b->corners && memcmp(lod->vertices[a->v[i]], lod->vertices[b->v[k]], sizeof lod->vertices[0]) != 0) k++;
        if (k == b->corners) return 0;
    }
    return 1;
}

/* how many textured faces with the same corners lie under face `n`: the less see-through ones, the earlier among equals */
static int under(const Gt2Lod *lod, const float *clear, int n)
{
    int count = 0;
    for (int i = 0; i < lod->n_faces; i++)
        if (i != n && lod->faces[i].textured && same_corners(lod, &lod->faces[n], &lod->faces[i]))
            count += clear[i] < clear[n] || (clear[i] == clear[n] && i < n);
    return count;
}

/* the file's point in the OBJ's frame: the front at -z (`front` 1 when the file has it at +z), the ground on y 0 */
static void turned(const float in[3], float front, float ground, float out[3])
{
    out[0] = -in[0] * front, out[1] = in[1] - ground, out[2] = -in[2] * front;
}

/* the outward normal of a face from its winding, unit length (0 when it has no area) */
static void normal(float p[3][3], float n[3])
{
    float a[3], b[3];
    for (int k = 0; k < 3; k++) a[k] = p[1][k] - p[0][k], b[k] = p[2][k] - p[0][k];
    n[0] = a[1] * b[2] - a[2] * b[1], n[1] = a[2] * b[0] - a[0] * b[2], n[2] = a[0] * b[1] - a[1] * b[0];
    const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int k = 0; k < 3; k++) n[k] = len > 0 ? n[k] / len : 0;
}

static void wheel(Text *t, const float at[3], float radius)
{
    static const int CORNER[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    const int left = at[0] < 0, first = t->v;
    put(t, "o wheel_%c%c\nusemtl " NFS3_MODEL_MATERIAL "\n", at[2] < 0 ? 'f' : 'r', left ? 'l' : 'r');
    for (int i = 0; i < 4; i++, t->v++)
        put(t, "v %f %f %f\n", (double)at[0], (double)(at[1] + (float)CORNER[i][0] * radius), (double)(at[2] + (float)CORNER[i][1] * radius));
    if (left) put(t, "f %d %d %d %d\n", first + 1, first + 2, first + 3, first + 4);
    else put(t, "f %d %d %d %d\n", first + 4, first + 3, first + 2, first + 1);
}

static char *obj_of(const Gt2Mesh *mesh, const Gt2Lod *lod, const Gt2Picture *picture, float front, float ground, float radius)
{
    float *clear = calloc((size_t)lod->n_faces + 1, sizeof *clear);
    if (clear == NULL) return NULL;
    for (int i = 0; i < lod->n_faces; i++)
        if (lod->faces[i].textured) clear[i] = bake_face(picture, 0, &lod->faces[i], NULL);

    Text t = { 0 };
    put(&t, "mtllib body.mtl\no body\nusemtl " NFS3_MODEL_MATERIAL "\n");
    for (int i = 0; i < lod->n_vertices; i++, t.v++) {
        float v[3];
        turned(lod->vertices[i], front, ground, v);
        put(&t, "v %f %f %f\n", (double)v[0], (double)v[1], (double)v[2]);
    }
    for (int i = 0; i < lod->n_faces; i++) {
        const Gt2Face *f = &lod->faces[i];
        if (!f->textured) continue;
        for (int k = 0; k < f->corners; k++)
            put(&t, "vt %f %f\n", (double)(((float)f->u[k] + 0.5f) / PICTURE), (double)(1 - ((float)f->t[k] + 0.5f) / PICTURE));
        int ids[4];
        for (int k = 0; k < f->corners; k++) ids[k] = f->v[k] + 1;
        const int lift = under(lod, clear, i);
        if (lift > 0) {   /* a decal: corners of its own */
            float p[4][3], n[3];
            for (int k = 0; k < f->corners; k++) turned(lod->vertices[f->v[k]], front, ground, p[k]);
            normal(p, n);
            for (int k = 0; k < f->corners; k++) {
                const float by = DECAL_LIFT * (float)lift;
                put(&t, "v %f %f %f\n", (double)(p[k][0] + n[0] * by), (double)(p[k][1] + n[1] * by), (double)(p[k][2] + n[2] * by));
                ids[k] = ++t.v;
            }
        }
        put(&t, "f");
        for (int k = 0; k < f->corners; k++) put(&t, " %d/%d", ids[k], t.vt + k + 1);
        put(&t, "\n");
        t.vt += f->corners;
    }
    for (int w = 0; w < GT2_WHEELS; w++) {
        float at[3];
        turned(mesh->wheels[w], front, ground, at);
        wheel(&t, at, radius);
    }
    free(clear);
    if (t.failed) { free(t.s); return NULL; }
    return t.s;
}

/* a black tyre with the rim's picture, the sheet's first RIM x RIM texels, in the middle */
static uint8_t *wheel_picture(const Gt2Picture *p, size_t *len)
{
    static const float OUTER = WHEEL_PICTURE / 2.0f, INNER = 33;
    uint8_t *rgba = calloc(WHEEL_PICTURE * WHEEL_PICTURE, 4), *png = NULL;
    if (rgba == NULL) return NULL;
    for (int y = 0; y < WHEEL_PICTURE; y++)
        for (int x = 0; x < WHEEL_PICTURE; x++) {
            const float dx = (float)x - (OUTER - 0.5f), dy = (float)y - (OUTER - 0.5f), r = sqrtf(dx * dx + dy * dy);
            if (r > OUTER) continue;
            uint8_t *o = rgba + 4 * (y * WHEEL_PICTURE + x);
            o[0] = o[1] = o[2] = 16, o[3] = 255;
            if (r > INNER) continue;
            const int tu = (int)((dx / INNER + 1) * (RIM - 1) / 2), tv = (int)((dy / INNER + 1) * (RIM - 1) / 2);
            const uint16_t c = p->palettes[0][0][p->sheet[tv][tu] & 15];
            if (c != 0) o[0] = (uint8_t)((c & 31) * 8), o[1] = (uint8_t)((c >> 5 & 31) * 8), o[2] = (uint8_t)((c >> 10 & 31) * 8);
        }
    if (png_write_rgba(rgba, WHEEL_PICTURE, WHEEL_PICTURE, &png, len) != PNG_OK) png = NULL;
    free(rgba);
    return png;
}

/* the commonest colour of the picture's texels into `rgb`: those `where` marks, or without it those not near black; grey with none */
static void commonest(const uint8_t *rgba, const uint8_t *where, uint8_t rgb[3])
{
    enum { COLOURS = 1 << 15 };
    uint32_t *count = calloc(COLOURS, sizeof *count);
    int best = 16 | 16 << 5 | 16 << 10;
    uint32_t most = 0;
    for (size_t i = 0; count != NULL && i < (size_t)PICTURE * PICTURE; i++) {
        const uint8_t *p = rgba + 4 * i;
        if (p[3] == 0 || (where != NULL ? !where[i] : p[0] + p[1] + p[2] <= 96)) continue;
        const int c = p[0] >> 3 | p[1] >> 3 << 5 | p[2] >> 3 << 10;
        if (++count[c] > most) most = count[c], best = c;
    }
    free(count);
    for (int k = 0; k < 3; k++) rgb[k] = (uint8_t)((best >> 5 * k & 31) * 8);
}

/* the paint's shades, brightest first, of its colour */
static void ramp_of(const uint8_t rgb[3], uint8_t ramp[NFS3_RAMP * 3])
{
    for (int i = 0; i < NFS3_RAMP; i++)
        for (int k = 0; k < 3; k++) {
            const float c = (float)rgb[k] * (1.6f - 1.2f * (float)i / (NFS3_RAMP - 1));
            ramp[3 * i + k] = (uint8_t)((int)(c < 255 ? c : 255) >> 2);
        }
}

/* every textured face of the two levels, in paint `paint` */
static void bake(const Gt2Picture *picture, int paint, const Gt2Lod *near, const Gt2Lod *far, uint8_t *rgba)
{
    memset(rgba, 0, (size_t)PICTURE * PICTURE * 4);
    for (const Gt2Lod *lod = far; lod != NULL; lod = lod == near ? NULL : near)
        for (int i = 0; i < lod->n_faces; i++)
            if (lod->faces[i].textured) bake_face(picture, paint, &lod->faces[i], rgba);
}

/* the lamp class of a lit texel of colour `rgba`, on a face at the front or the back */
static uint8_t lamp_of(const uint8_t *rgba, int in_front)
{
    if (in_front) return CAR_MASK_HEADLIGHT;
    const int r = rgba[0], g = rgba[1], b = rgba[2];
    if (2 * r > 3 * g && 2 * r > 3 * b) return CAR_MASK_BRAKE;
    return 2 * r > 3 * b && 2 * g > 2 * b + b / 2 ? CAR_MASK_POSITION : CAR_MASK_REVERSE;
}

/* the texels of the palettes' marked entries, classed into `lamps` (0 elsewhere) from the picture `rgba`; 1 when there is any */
static int lamps_of(const Gt2Picture *p, const Gt2Lod *near, const Gt2Lod *far, float front, const uint8_t *rgba, uint8_t *lamps)
{
    int any = 0;
    for (const Gt2Lod *lod = far; lod != NULL; lod = lod == near ? NULL : near)
        for (int i = 0; i < lod->n_faces; i++) {
            const Gt2Face *f = &lod->faces[i];
            if (!f->textured || p->lights[f->palette & 15] == 0) continue;
            float z = 0;
            for (int k = 0; k < f->corners; k++) z += lod->vertices[f->v[k]][2];
            int lo_u = f->u[0], hi_u = f->u[0], lo_t = f->t[0], hi_t = f->t[0];
            for (int k = 1; k < f->corners; k++) {
                if (f->u[k] < lo_u) lo_u = f->u[k];
                if (f->u[k] > hi_u) hi_u = f->u[k];
                if (f->t[k] < lo_t) lo_t = f->t[k];
                if (f->t[k] > hi_t) hi_t = f->t[k];
            }
            for (int y = lo_t; y <= hi_t && y < GT2_SHEET_H; y++)
                for (int x = lo_u; x <= hi_u; x++) {
                    const size_t at = (size_t)y * PICTURE + (size_t)x;
                    if (!covers(f, x, y, lo_u, hi_u, lo_t, hi_t) || !(p->lights[f->palette & 15] >> (p->sheet[y][x] & 15) & 1) || rgba[4 * at + 3] == 0) continue;
                    lamps[at] = lamp_of(rgba + 4 * at, z * front > 0);
                    any = 1;
                }
        }
    return any;
}

/* The disc's paints as the card's Color choices, and the car's mask. What differs from the first paint's picture `first` in any other
 * paint is paint, and each paint's colour is the commonest one there (out->paints, "" with one colour; the first in `rgb`). With
 * choices or lamps, out->mask marks them and keeps the rest, shining as the body. 0 without memory. */
static int paints_of(const Gt2Picture *picture, const Gt2Lod *near, const Gt2Lod *far, float front, const uint8_t *first, uint8_t rgb[3], Nfs3Model *out)
{
    const size_t n = (size_t)PICTURE * PICTURE;
    uint8_t *other = malloc(n * 4), *painted = calloc(n, 1), *lamps = calloc(n, 1), *mask = malloc(n * 4);
    uint8_t colours[GT2_PAINTS][3];
    int ok = other != NULL && painted != NULL && lamps != NULL && mask != NULL;
    for (int k = 1; ok && k < picture->n_paints; k++) {
        bake(picture, k, near, far, other);
        for (size_t i = 0; i < n; i++) painted[i] |= first[4 * i + 3] != 0 && memcmp(first + 4 * i, other + 4 * i, 4) != 0;
    }
    for (int k = 0; ok && picture->n_paints > 1 && k < picture->n_paints; k++) {
        bake(picture, k, near, far, other);
        commonest(other, painted, colours[k]);
    }
    if (ok && picture->n_paints > 1) nfs3_paints_format((const uint8_t (*)[3])colours, NULL, picture->n_paints, out->paints, sizeof out->paints);
    const int choices = ok && out->paints[0] != '\0';
    if (choices) memcpy(rgb, colours[0], 3);
    if (ok && (lamps_of(picture, near, far, front, first, lamps) || choices)) {
        for (size_t i = 0; i < n; i++) {
            const uint8_t class = lamps[i] != 0 ? lamps[i] : choices && painted[i] ? CAR_MASK_PAINT : CAR_MASK_BODY;
            memset(mask + 4 * i, class, 3);
            mask[4 * i + 3] = class == CAR_MASK_PAINT ? 0 : 255;
        }
        ok = png_write_rgba(mask, PICTURE, PICTURE, &out->mask, &out->mask_len) == PNG_OK;
    }
    free(other), free(painted), free(lamps), free(mask);
    return ok;
}

static int textured(const Gt2Lod *lod)
{
    int n = 0;
    for (int i = 0; i < lod->n_faces; i++) n += lod->faces[i].textured;
    return n;
}

int gt2_car_model_make(const Gt2Mesh *mesh, const Gt2Picture *picture, float radius, Nfs3Model *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    if (mesh->n_lods < 1 || textured(&mesh->lods[0]) == 0) { exchange_fail(err, "the car has no textured face"); return 0; }
    const Gt2Lod *near = &mesh->lods[0], *far = mesh->n_lods > 1 && textured(&mesh->lods[1]) > 0 ? &mesh->lods[1] : near;
    const float size = radius > 0 ? radius : DEFAULT_RADIUS;
    const float (*w)[3] = (const float (*)[3])mesh->wheels;
    const float front = w[0][2] + w[1][2] > w[2][2] + w[3][2] ? 1.0f : -1.0f;
    float ground = w[0][1];
    for (int i = 1; i < GT2_WHEELS; i++) ground = w[i][1] < ground ? w[i][1] : ground;
    ground -= size;

    uint8_t *rgba = calloc((size_t)PICTURE * PICTURE, 4);
    if (rgba == NULL) { exchange_fail(err, "out of memory"); return 0; }
    bake(picture, 0, near, far, rgba);
    out->scale = UNITS_PER_METRE;
    uint8_t colour[3];
    commonest(rgba, NULL, colour);
    const int masked = paints_of(picture, near, far, front, rgba, colour, out);
    ramp_of(colour, out->ramp);
    if (png_write_rgba(rgba, PICTURE, PICTURE, &out->png, &out->png_len) != PNG_OK) out->png = NULL;
    free(rgba);
    out->wheel = wheel_picture(picture, &out->wheel_len);
    out->high = obj_of(mesh, near, picture, front, ground, size);
    out->low = obj_of(mesh, far, picture, front, ground, size);
    if (masked && out->png != NULL && out->wheel != NULL && out->high != NULL && out->low != NULL) return 1;
    nfs3_model_free(out);
    exchange_fail(err, "out of memory");
    return 0;
}

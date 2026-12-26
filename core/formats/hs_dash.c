/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/hs_dash.h"

#include "formats/nfs3.h"
#include "formats/nfs3_model.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = COCKPIT_SCREEN_W, SCREEN_H = COCKPIT_SCREEN_H, FOCUS = 320, EYE_X = 320, EYE_Y = 200, FINE = 2,
       WHEEL_CANVAS_H = 720,              /* the wheel goes on under the screen */
       WINDOW_ROWS = 320,                 /* what is see-through above this row of the screen is a window */
       SHINE = 0x8 };                     /* a triangle's flag: see-through, laid over another */

#define PI 3.14159265358979323846
#define NEAR 0.05

typedef struct {
    double p[3], u, v;                    /* from the eye; the texel, v from the top */
} Corner;

typedef struct {
    int w, h;
    double cx, cy;
    uint8_t *rgba;                        /* FINE times w and h */
    float *depth;                         /* 1 / z, 0 where nothing */
} Canvas;

typedef struct {
    const Nfs3Car *car;
    const uint8_t *texels;
    int tw, th;
    double eye[3];
} Cabin;

typedef enum { PART_CABIN, PART_WHEEL, PART_NEEDLE, PART_LIT } Kind;

static Kind kind_of(const char *name)
{
    if (strstr(name, "_W ") != NULL) return PART_WHEEL;
    if (strstr(name, "_RPM") != NULL || strstr(name, "_MPH") != NULL) return PART_NEEDLE;
    return strstr(name, "_LDASH") != NULL ? PART_LIT : PART_CABIN;   /* the lit dials lie over the unlit ones */
}

static void corner_of(const Cabin *c, const Nfs3Part *part, const Nfs3Triangle *t, int i, Corner *out)
{
    const float *at = c->car->vertices[part->first_vertex + t->v[i]];
    for (int k = 0; k < 3; k++) out->p[k] = (double)at[k] + part->centre[k] - c->eye[k];
    out->u = t->u[i], out->v = 1.0 - t->t[i];
}

static void project(const Canvas *to, const double p[3], double *x, double *y)
{
    *x = to->cx + FOCUS * p[0] / p[2], *y = to->cy - FOCUS * p[1] / p[2];
}

/* one triangle, all of it in front of the near plane: {x, y, 1/z, u/z, v/z} */
static void fill(const Cabin *c, Canvas *to, const double *a, const double *b, const double *d)
{
    const double area = (b[1] - d[1]) * (a[0] - d[0]) + (d[0] - b[0]) * (a[1] - d[1]);
    if (fabs(area) < 1e-9) return;
    const int w = to->w * FINE, h = to->h * FINE;
    const int left = (int)fmax(0, fmin(a[0], fmin(b[0], d[0]))), right = (int)fmin(w - 1, fmax(a[0], fmax(b[0], d[0])));
    const int top = (int)fmax(0, fmin(a[1], fmin(b[1], d[1]))), bottom = (int)fmin(h - 1, fmax(a[1], fmax(b[1], d[1])));
    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++) {
            const double l0 = ((b[1] - d[1]) * (x + 0.5 - d[0]) + (d[0] - b[0]) * (y + 0.5 - d[1])) / area;
            const double l1 = ((d[1] - a[1]) * (x + 0.5 - d[0]) + (a[0] - d[0]) * (y + 0.5 - d[1])) / area;
            const double l2 = 1 - l0 - l1;
            if (l0 < -1e-6 || l1 < -1e-6 || l2 < -1e-6) continue;
            const double iz = l0 * a[2] + l1 * b[2] + l2 * d[2];
            const size_t at = (size_t)y * w + x;
            if (iz <= to->depth[at]) continue;
            const double u = (l0 * a[3] + l1 * b[3] + l2 * d[3]) / iz, v = (l0 * a[4] + l1 * b[4] + l2 * d[4]) / iz;
            const int tx = (int)((u - floor(u)) * c->tw) % c->tw, ty = (int)((v - floor(v)) * c->th) % c->th;
            const uint8_t *texel = c->texels + 4 * ((size_t)ty * c->tw + tx);
            if (texel[3] < 8) continue;
            to->depth[at] = (float)iz;
            memcpy(to->rgba + 4 * at, texel, 3), to->rgba[4 * at + 3] = 255;
        }
}

static void draw_triangle(const Cabin *c, Canvas *to, const Corner corner[3])
{
    double s[4][5];
    int n = 0;
    for (int i = 0; i < 3; i++) {          /* clipped at the near plane */
        const Corner *a = &corner[i], *b = &corner[(i + 1) % 3];
        const int in_a = a->p[2] >= NEAR, in_b = b->p[2] >= NEAR;
        Corner made[2];
        int m = 0;
        if (in_a) made[m++] = *a;
        if (in_a != in_b) {
            const double t = (NEAR - a->p[2]) / (b->p[2] - a->p[2]);
            Corner *cut = &made[m++];
            for (int k = 0; k < 3; k++) cut->p[k] = a->p[k] + t * (b->p[k] - a->p[k]);
            cut->u = a->u + t * (b->u - a->u), cut->v = a->v + t * (b->v - a->v);
        }
        for (int k = 0; k < m; k++, n++) {
            double x, y;
            project(to, made[k].p, &x, &y);
            s[n][0] = x * FINE, s[n][1] = y * FINE, s[n][2] = 1 / made[k].p[2], s[n][3] = made[k].u / made[k].p[2], s[n][4] = made[k].v / made[k].p[2];
        }
    }
    for (int i = 1; i + 1 < n; i++) fill(c, to, s[0], s[i], s[i + 1]);
}

/* the parts of `kind`, as RGBA of w x h (malloc'd): each pixel from FINE x FINE, seen where at least half of them are */
static uint8_t *draw(const Cabin *c, Kind kind, int w, int h, double cx, double cy)
{
    const size_t fine = (size_t)w * h * FINE * FINE;
    Canvas to = { w, h, cx, cy, calloc(fine, 4), calloc(fine, sizeof(float)) };
    uint8_t *out = calloc((size_t)w * h, 4);
    if (to.rgba != NULL && to.depth != NULL && out != NULL) {
        for (int i = 0; i < c->car->n_parts; i++) {
            const Nfs3Part *part = &c->car->parts[i];
            if (kind_of(part->name) != kind) continue;
            for (int k = part->first_triangle; k < part->first_triangle + part->triangles; k++) {
                /* a shine lies flat on the mirror's glass: drawn too, the two would fight for every pixel */
                if (c->car->triangles[k].flags & SHINE) continue;
                Corner corner[3];
                for (int j = 0; j < 3; j++) corner_of(c, part, &c->car->triangles[k], j, &corner[j]);
                draw_triangle(c, &to, corner);
            }
        }
        for (size_t i = 0; i < (size_t)w * h; i++) {
            const size_t x = i % w, y = i / w;
            int sum[3] = { 0 }, seen = 0;
            for (int k = 0; k < FINE * FINE; k++) {
                const uint8_t *from = to.rgba + 4 * ((y * FINE + k / FINE) * (size_t)w * FINE + x * FINE + k % FINE);
                if (from[3] == 0) continue;
                for (int j = 0; j < 3; j++) sum[j] += from[j];
                seen++;
            }
            if (2 * seen < FINE * FINE) continue;
            for (int j = 0; j < 3; j++) out[4 * i + j] = (uint8_t)((sum[j] + seen / 2) / seen);
            out[4 * i + 3] = 255;
        }
    } else {
        free(out), out = NULL;
    }
    free(to.rgba), free(to.depth);
    return out;
}

/* clockwise from the right, on a screen */
static double angle_of(double dx, double dy)
{
    const double a = atan2(dy, dx) * 180.0 / PI;
    return a < 0 ? a + 360.0 : a;
}

/* a needle is one triangle: its foot's two corners are the closest pair, the third is the tip, and it turns in the triangle's own plane */
static int dial_of(const Cabin *c, const char *which, HsScale scale, double hundred, CockpitDial *out)
{
    const Nfs3Part *part = NULL;
    for (int i = 0; i < c->car->n_parts; i++)
        if (strstr(c->car->parts[i].name, which) != NULL && c->car->parts[i].triangles > 0) part = &c->car->parts[i];
    double from = 0, to = 0;
    const char *range = part != NULL ? strchr(part->name, '(') : NULL;
    if (range == NULL || sscanf(range, "(%lf to %lf", &from, &to) != 2 || !(to > from) || to - from > 1.0) return 0;

    if (scale.hub.radius > 0) {
        const double each = (double)scale.hub.sweep / scale.end;   /* degrees per painted unit */
        *out = (CockpitDial){ .x = scale.hub.x, .y = scale.hub.y, .radius = scale.hub.radius, .zero = scale.hub.zero, .per_100 = each * hundred,
                              .sweep = (scale.max > 0 ? scale.max : scale.end) * each };
        return 1;
    }

    Corner corner[3];
    for (int j = 0; j < 3; j++) corner_of(c, part, &c->car->triangles[part->first_triangle], j, &corner[j]);
    int tip = 0;
    double least = INFINITY;
    for (int i = 0; i < 3; i++) {
        double apart = 0;
        for (int k = 0; k < 3; k++) apart += pow(corner[(i + 1) % 3].p[k] - corner[(i + 2) % 3].p[k], 2);
        if (apart < least) least = apart, tip = i;
    }
    double foot[3], d[3], a[3], b[3], n[3];
    for (int k = 0; k < 3; k++) {
        foot[k] = (corner[(tip + 1) % 3].p[k] + corner[(tip + 2) % 3].p[k]) / 2;
        d[k] = corner[tip].p[k] - foot[k];
        a[k] = corner[1].p[k] - corner[0].p[k], b[k] = corner[2].p[k] - corner[0].p[k];
    }
    n[0] = a[1] * b[2] - a[2] * b[1], n[1] = a[2] * b[0] - a[0] * b[2], n[2] = a[0] * b[1] - a[1] * b[0];
    const double length = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!(length > 0) || foot[2] < NEAR || corner[tip].p[2] < NEAR) return 0;
    for (int k = 0; k < 3; k++) n[k] /= length;
    /* seen from the eye, a needle turns clockwise about the axis that points away from it */
    if (n[0] * foot[0] + n[1] * foot[1] + n[2] * foot[2] < 0)
        for (int k = 0; k < 3; k++) n[k] = -n[k];
    const double across[3] = { n[1] * d[2] - n[2] * d[1], n[2] * d[0] - n[0] * d[2], n[0] * d[1] - n[1] * d[0] };

    const Canvas screen = { .cx = EYE_X, .cy = EYE_Y };
    double x, y, x0, y0, x1, y1;
    project(&screen, foot, &x, &y);
    project(&screen, corner[tip].p, &x0, &y0);
    const double turn = 2 * PI * (to - from);
    double end[3];
    for (int k = 0; k < 3; k++) end[k] = foot[k] + d[k] * cos(turn) - across[k] * sin(turn);
    if (end[2] < NEAR) return 0;
    project(&screen, end, &x1, &y1);

    const int cx = (int)lround(x), cy = (int)lround(y), r = (int)lround(hypot(x0 - x, y0 - y)), margin = r + COCKPIT_PATCH_MARGIN;
    if (r <= 0 || cx < margin || cx > SCREEN_W - margin || cy < margin || cy > SCREEN_H - margin) return 0;
    const double zero = angle_of(x0 - x, y0 - y);
    double arc = angle_of(x1 - x, y1 - y) - zero;
    if (arc <= 0) arc += 360.0;
    const double each = arc / (scale.end - scale.rest);        /* degrees per painted unit */
    *out = (CockpitDial){ .x = cx, .y = cy, .radius = r, .zero = fmod(zero - scale.rest * each + 360.0, 360.0), .per_100 = each * hundred,
                          .sweep = (scale.max > 0 ? scale.max : scale.end) * each };
    return 1;
}

/* the wheel cut to what it covers, turning about its hub (the part's own place) */
static const char *cut_wheel(const Cabin *c, Nfs3Dash *out)
{
    const Nfs3Part *part = NULL;
    for (int i = 0; i < c->car->n_parts; i++)
        if (kind_of(c->car->parts[i].name) == PART_WHEEL) part = &c->car->parts[i];
    if (part == NULL) return "the cabin has no steering wheel";
    const double hub[3] = { part->centre[0] - c->eye[0], part->centre[1] - c->eye[1], part->centre[2] - c->eye[2] };
    const Canvas screen = { .cx = EYE_X, .cy = EYE_Y };
    double x, y;
    if (hub[2] < NEAR) return "the wheel is off the screen";
    project(&screen, hub, &x, &y);
    if (!(x > 0 && x < SCREEN_W && y > 0 && y < WHEEL_CANVAS_H)) return "the wheel is off the screen";

    uint8_t *all = draw(c, PART_WHEEL, SCREEN_W, WHEEL_CANVAS_H, EYE_X, EYE_Y);
    if (all == NULL) return "out of memory";
    int left = SCREEN_W, top = WHEEL_CANVAS_H, right = -1, bottom = -1;
    for (int v = 0; v < WHEEL_CANVAS_H; v++)
        for (int u = 0; u < SCREEN_W; u++)
            if (all[4 * ((size_t)v * SCREEN_W + u) + 3]) {
                left = u < left ? u : left, right = u > right ? u : right;
                top = v < top ? v : top, bottom = v > bottom ? v : bottom;
            }
    const char *why = NULL;
    if (right < 0 || top >= SCREEN_H) why = "the wheel is off the screen";
    if (why == NULL) {
        out->wheel_w = right - left + 1, out->wheel_h = bottom - top + 1;
        out->at_x = (int)lround(x), out->at_y = (int)lround(y);
        out->pivot_x = out->at_x - left, out->pivot_y = out->at_y - top;
        out->wheel = malloc(4 * (size_t)out->wheel_w * out->wheel_h);
        if (out->wheel == NULL) why = "out of memory";
        for (int v = 0; why == NULL && v < out->wheel_h; v++)
            memcpy(out->wheel + 4 * (size_t)v * out->wheel_w, all + 4 * ((size_t)(v + top) * SCREEN_W + left), 4 * (size_t)out->wheel_w);
    }
    free(all);
    return why;
}

/* Under WINDOW_ROWS a window goes on down to the door and shows the road; what the mesh leaves open and shut off from it is a hole in
 * the cabin, which would show the road where the car is, and is shaded. 0 out of memory. */
static int shade_holes(uint8_t *wide)
{
    static const uint8_t SHADE[4] = { 16, 16, 20, 255 };
    const size_t w = NFS3_ART_W, first = w * (NFS3_ART_Y + WINDOW_ROWS), end = w * NFS3_ART_H;
    size_t *todo = malloc((end - first) * sizeof *todo), n = 0;
    if (todo == NULL) return 0;
    for (size_t i = first; i < first + w; i++)              /* an alpha of 1 marks the window going on */
        if (wide[4 * i + 3] == 0 && wide[4 * (i - w) + 3] == 0) wide[4 * i + 3] = 1, todo[n++] = i;
    while (n > 0) {
        const size_t i = todo[--n];
        const size_t next[4] = { i % w > 0 ? i - 1 : i, i % w + 1 < w ? i + 1 : i, i >= first + w ? i - w : i, i + w < end ? i + w : i };
        for (int k = 0; k < 4; k++)
            if (wide[4 * next[k] + 3] == 0) wide[4 * next[k] + 3] = 1, todo[n++] = next[k];
    }
    free(todo);
    for (size_t i = first; i < end; i++) {
        if (wide[4 * i + 3] == 0) memcpy(wide + 4 * i, SHADE, 4);
        else if (wide[4 * i + 3] == 1) wide[4 * i + 3] = 0;
    }
    return 1;
}

static const char *make(Cabin *c, HsDials dials, Nfs3Dash *out)
{
    const Nfs3Dummy *eye = NULL;
    for (int i = 0; i < c->car->n_dummies; i++)
        if (c->car->dummies[i].name[0] == '\0' || strcmp(c->car->dummies[i].name, "Omni01") == 0) eye = &c->car->dummies[i];
    if (eye == NULL) return "the cabin does not say where the driver's eyes are";
    for (int k = 0; k < 3; k++) c->eye[k] = eye->at[k];

    out->kmh = dials.kmh, out->mirror_frame = 1;
    const double speed_hundred = dials.kmh ? 100.0 : 100.0 / 1.609344;     /* 100 km/h in the painted unit */
    if (dials.figures.w > 0)
        nfs3_dash_set_figures(out, &dials.figures);
    else if (dials.speed.end <= dials.speed.rest || !dial_of(c, "_MPH", dials.speed, speed_hundred, &out->speedo))
        return "the cabin has no speedometer needle on the screen";
    if (dials.rpm.end <= dials.rpm.rest || !dial_of(c, "_RPM", dials.rpm, 1000.0, &out->tach)) return "the cabin has no rev counter needle on the screen";
    const char *why = cut_wheel(c, out);
    if (why != NULL) return why;

    out->wide = draw(c, PART_CABIN, NFS3_ART_W, NFS3_ART_H, NFS3_ART_X + EYE_X, NFS3_ART_Y + EYE_Y);
    out->board = malloc(4 * (size_t)SCREEN_W * SCREEN_H);
    if (out->wide == NULL || out->board == NULL) return "out of memory";
    if (!shade_holes(out->wide)) return "out of memory";
    for (int y = 0; y < SCREEN_H; y++)
        memcpy(out->board + 4 * (size_t)y * SCREEN_W, out->wide + 4 * ((size_t)(y + NFS3_ART_Y) * NFS3_ART_W + NFS3_ART_X), 4 * (size_t)SCREEN_W);
    return NULL;
}

int hs_dash_read(const uint8_t *fce, size_t fce_size, const uint8_t *tga, size_t tga_size, HsDials dials, const Nfs3Colour *paint, Nfs3Dash *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    Nfs3Car car;
    if (!nfs3_fce_read(fce, fce_size, &car, err)) return 0;
    Cabin c = { .car = &car };
    uint8_t *texels = nfs3_tga_rgba(tga, tga_size, &c.tw, &c.th, err);
    c.texels = texels;
    if (texels != NULL && paint != NULL) nfs3_tint(&car, texels, (size_t)c.tw * c.th, paint);
    const char *why = texels != NULL ? make(&c, dials, out) : "dash00.tga is not an uncompressed true colour TGA";
    free(texels);
    nfs3_car_free(&car);
    if (why == NULL) return 1;
    nfs3_dash_free(out);
    return exchange_fail(err, "%s", why), 0;
}

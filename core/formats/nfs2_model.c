/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See nfs2_model.h: the car is made into an Nfs3Car and its textures into one TGA, and formats/nfs3_model.h does the rest. */
#include "formats/nfs2_model.h"

#include "formats/fsh.h"

#include "formats/png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TEXTURES = 256, ATLAS_WIDEST = 1024, PALETTE_BGRA = 0x2A, PALETTE_BYTES = 1024, GREEN_LEAST = 64, PAINT_PURITY = 2 };
enum { PAINT_ALPHA = 128, SOLID_ALPHA = 255, TGA_HEADER = 18, MIRRORED = 4, TRIANGLE = 1 };
enum { NEAR_PARTS = 12, FAR_PART = 21, WHEEL_PART = 12, WHEELS = 4 };
/* a traffic vehicle's mesh has no near parts: its body is from TRAFFIC_BODY to FAR_PART + 1 (the floor), its four wheels are all in TRAFFIC_WHEELS */
enum { TRAFFIC_BODY = 20, TRAFFIC_WHEELS = 23 };

typedef struct {
    char name[NFS2_GEO_TEXTURE];
    const uint8_t *pixels;
    int w, h, x, y;
} Texture;

typedef struct {
    Texture t[TEXTURES];
    int n, width, height;
    const uint8_t *palette;   /* 256 BGRA */
} Atlas;

/* the bank's palette and the textures the car's polygons name */
static int read_textures(const Nfs2Geo *geo, const uint8_t *bank, size_t len, Atlas *a, ExchangeError *err)
{
    Fsh fsh;
    FshEntry entry;
    uint32_t at = 0;
    if (fsh_open(&fsh, bank, len) != FSH_OK || fsh_find(&fsh, "0000", &at) != FSH_OK || fsh_entry(&fsh, at, &entry) != FSH_OK ||
        entry.type != PALETTE_BGRA || entry.payload_size < PALETTE_BYTES) {
        exchange_fail(err, "the textures are not a car's bank (no palette)");
        return 0;
    }
    a->palette = entry.payload;
    for (int p = 0; p < NFS2_GEO_PARTS; p++)
        for (uint32_t i = 0; i < geo->part[p].polygons; i++) {
            Nfs2GeoPolygon poly;
            nfs2_geo_polygon(&geo->part[p], i, &poly);
            int k = 0;
            while (k < a->n && memcmp(a->t[k].name, poly.texture, 4) != 0) k++;
            if (k < a->n) continue;
            if (a->n == TEXTURES) { exchange_fail(err, "the car has too many textures"); return 0; }
            if (fsh_find(&fsh, poly.texture, &at) != FSH_OK || fsh_entry(&fsh, at, &entry) != FSH_OK || entry.type != FSH_TYPE_BITMAP || entry.width == 0 ||
                entry.height == 0 || entry.width > ATLAS_WIDEST / 2 || entry.height > ATLAS_WIDEST / 2) {
                exchange_fail(err, "the textures lack %.4s", poly.texture);
                return 0;
            }
            Texture *t = &a->t[a->n++];
            memcpy(t->name, poly.texture, NFS2_GEO_TEXTURE);
            t->pixels = entry.payload, t->w = entry.width, t->h = entry.height;
        }
    return 1;
}

/* the textures in rows of a sheet `width` wide, the tallest first, one texel apart; returns the height used */
static int shelves(Atlas *a, int width)
{
    int order[TEXTURES];
    for (int i = 0; i < a->n; i++) {
        int k = i;
        for (; k > 0 && a->t[order[k - 1]].h < a->t[i].h; k--) order[k] = order[k - 1];
        order[k] = i;
    }
    int x = 0, y = 0, row = 0;
    for (int i = 0; i < a->n; i++) {
        Texture *t = &a->t[order[i]];
        if (x + t->w > width) x = 0, y += row + 1, row = 0;
        t->x = x, t->y = y;
        x += t->w + 1;
        row = t->h > row ? t->h : row;
    }
    return y + row;
}

static int place(Atlas *a, ExchangeError *err)
{
    int first = 256;
    for (int i = 0; i < a->n; i++)
        while (a->t[i].w > first) first *= 2;   /* no wider than ATLAS_WIDEST / 2 (read_textures) */
    for (int width = first; width <= ATLAS_WIDEST; width *= 2) {
        const int used = shelves(a, width);
        if (used > width) continue;
        int height = 1;
        while (height < used) height *= 2;
        a->width = width, a->height = height;
        return 1;
    }
    exchange_fail(err, "the car's textures do not fit in one picture");
    return 0;
}

/* the sheet as the 32-bit top-down TGA nfs3_model_make reads: alpha 0 clear, PAINT_ALPHA paint (grey, the green's level), else solid */
static uint8_t *picture(const Atlas *a, size_t *len)
{
    *len = TGA_HEADER + (size_t)a->width * (size_t)a->height * 4;
    uint8_t *tga = calloc(1, *len);
    if (tga == NULL) return NULL;
    tga[2] = 2;
    tga[12] = (uint8_t)a->width, tga[13] = (uint8_t)(a->width >> 8), tga[14] = (uint8_t)a->height, tga[15] = (uint8_t)(a->height >> 8);
    tga[16] = 32, tga[17] = 0x28;
    for (int i = 0; i < a->n; i++) {
        const Texture *t = &a->t[i];
        for (int y = 0; y < t->h; y++)
            for (int x = 0; x < t->w; x++) {
                const uint8_t *c = a->palette + 4 * (size_t)t->pixels[y * t->w + x];
                uint8_t *o = tga + TGA_HEADER + 4 * ((size_t)(t->y + y) * (size_t)a->width + (size_t)(t->x + x));   /* BGRA, as TGA and the palette are */
                if (c[3] == 0) continue;
                if (c[1] >= GREEN_LEAST && c[0] * PAINT_PURITY < c[1] && c[2] * PAINT_PURITY < c[1]) o[0] = o[1] = o[2] = c[1], o[3] = PAINT_ALPHA;
                else memcpy(o, c, 3), o[3] = SOLID_ALPHA;
            }
    }
    return tga;
}

static const Texture *texture_of(const Atlas *a, const char *name)
{
    for (int i = 0; i < a->n; i++)
        if (memcmp(a->t[i].name, name, 4) == 0) return &a->t[i];
    return NULL;   /* every polygon's texture was read */
}

/* the part's place is the middle of its mesh: a GEO part's position is not (a rear wheel's stands near the car's middle, its side in the
 * vertices), and a wheel's side and axle are told from its place */
static void centre_part(Nfs3Car *car, Nfs3Part *part)
{
    float (*v)[3] = &car->vertices[part->first_vertex];
    for (int k = 0; k < 3; k++) {
        float low = part->vertices > 0 ? v[0][k] : 0, high = low;
        for (int i = 1; i < part->vertices; i++) low = v[i][k] < low ? v[i][k] : low, high = v[i][k] > high ? v[i][k] : high;
        part->centre[k] = (low + high) / 2;
        for (int i = 0; i < part->vertices; i++) v[i][k] -= part->centre[k];
    }
}

static void vertex_of(const Nfs2GeoPart *in, uint32_t i, float out[3])
{
    int16_t xyz[3];
    nfs2_geo_vertex(in, i, xyz);
    for (int k = 0; k < 3; k++) out[k] = (float)xyz[k] / 256.0f + (float)in->pos[k] / 65536.0f;
}

/* the polygon's triangles, its corners at the vertices `at` of the part being filled */
static void add_polygon(Nfs3Car *car, const Atlas *a, const Nfs2GeoPolygon *poly, const int at[4])
{
    const Texture *t = texture_of(a, poly->texture);
    const float left = ((float)t->x + 0.5f) / (float)a->width, right = ((float)(t->x + t->w) - 0.5f) / (float)a->width;
    const float top = 1 - ((float)t->y + 0.5f) / (float)a->height, bottom = 1 - ((float)(t->y + t->h) - 0.5f) / (float)a->height;
    const float u[4] = { left, right, right, left }, v[4] = { bottom, bottom, top, top };   /* the disc lists a wall's low corners first */
    /* listed clockwise seen from outside, unless mirrored */
    static const int QUAD[2][2][3] = { { { 0, 2, 1 }, { 0, 3, 2 } }, { { 0, 1, 2 }, { 0, 2, 3 } } };
    for (int n = 0; n < (poly->flags & TRIANGLE ? 1 : 2); n++) {
        Nfs3Triangle *tri = &car->triangles[car->n_triangles++];
        for (int k = 0; k < 3; k++) {
            const int corner = QUAD[(poly->flags & MIRRORED) != 0][n][k];
            tri->v[k] = at[corner], tri->u[k] = u[corner], tri->t[k] = v[corner];
        }
    }
}

/* the corner (front first, left first: +z is the front, -x the left) a polygon of the traffic's wheels stands at */
static int corner_of(const Nfs2GeoPart *in, const Nfs2GeoPolygon *poly)
{
    float x = 0, z = 0;
    for (int k = 0; k < 4; k++) {
        float v[3];
        vertex_of(in, poly->v[k], v);
        x += v[0], z += v[2];
    }
    return (z > 0 ? 0 : 2) + (x > 0);
}

/* one more Nfs3Part named `name` of the GEO parts `first` to `last` */
static void add_part(Nfs3Car *car, const char *name, const Nfs2Geo *geo, const Atlas *a, int first, int last)
{
    Nfs3Part *out = &car->parts[car->n_parts++];
    snprintf(out->name, sizeof out->name, "%s", name);
    out->first_vertex = car->n_vertices, out->first_triangle = car->n_triangles;
    for (int p = first; p <= last; p++) {
        const Nfs2GeoPart *in = &geo->part[p];
        const int base = car->n_vertices - out->first_vertex;
        for (uint32_t i = 0; i < in->vertices; i++) vertex_of(in, i, car->vertices[car->n_vertices++]);
        for (uint32_t i = 0; i < in->polygons; i++) {
            Nfs2GeoPolygon poly;
            nfs2_geo_polygon(in, i, &poly);
            const int at[4] = { base + poly.v[0], base + poly.v[1], base + poly.v[2], base + poly.v[3] };
            add_polygon(car, a, &poly, at);
        }
    }
    out->vertices = car->n_vertices - out->first_vertex;
    out->triangles = car->n_triangles - out->first_triangle;
    centre_part(car, out);
}

/* the wheel at `corner` out of the traffic's part with all four, with vertices of its own; none when the part has none there */
static void add_traffic_wheel(Nfs3Car *car, const Nfs2Geo *geo, const Atlas *a, int corner)
{
    const Nfs2GeoPart *in = &geo->part[TRAFFIC_WHEELS];
    Nfs3Part *out = &car->parts[car->n_parts];
    snprintf(out->name, sizeof out->name, "wheel");
    out->first_vertex = car->n_vertices, out->first_triangle = car->n_triangles;
    for (uint32_t i = 0; i < in->polygons; i++) {
        Nfs2GeoPolygon poly;
        nfs2_geo_polygon(in, i, &poly);
        if (corner_of(in, &poly) != corner) continue;
        int at[4];
        for (int k = 0; k < 4; k++) {
            at[k] = car->n_vertices - out->first_vertex;
            vertex_of(in, poly.v[k], car->vertices[car->n_vertices++]);
        }
        add_polygon(car, a, &poly, at);
    }
    out->vertices = car->n_vertices - out->first_vertex;
    out->triangles = car->n_triangles - out->first_triangle;
    if (out->vertices == 0) return;
    car->n_parts++;
    centre_part(car, out);
}

/* the four wheels, two parts a corner, named by where they stand */
static void add_wheels(Nfs3Car *car, const Nfs2Geo *geo, const Atlas *a, int traffic)
{
    for (int corner = 0; corner < WHEELS && traffic; corner++) add_traffic_wheel(car, geo, a, corner);
    if (traffic) return;
    for (int corner = 0; corner < WHEELS; corner++) {
        const int first = WHEEL_PART + 2 * corner;
        if (geo->part[first].vertices != 0) add_part(car, "wheel", geo, a, first, first + 1);
    }
}

/* the choices the car offers, hue, saturation and brightness in 0..255 as an FCE has them: ours, not the disc's */
static void colours(Nfs3Car *car)
{
    static const struct { const char *name; Nfs3Colour colour; } OURS[] = { { "Red", { 0, 230, 200, 0 } }, { "Yellow", { 36, 230, 235, 0 } },
        { "Blue", { 160, 220, 170, 0 } }, { "Silver", { 0, 0, 190, 0 } }, { "Black", { 0, 0, 40, 0 } } };
    car->n_colours = (int)(sizeof OURS / sizeof OURS[0]);
    for (int i = 0; i < car->n_colours; i++) {
        car->primary[i] = OURS[i].colour;
        snprintf(car->colour_name[i], sizeof car->colour_name[i], "%s", OURS[i].name);
    }
}

/* the traffic's wheels are painted whole on its sides and the disc's wheel part is a black backing, so the wheel drawn over them is clear */
static int clear_wheel(Nfs3Model *model)
{
    PngImage wheel = { 0 };
    if (png_read(model->wheel, model->wheel_len, &wheel) != PNG_OK) return 0;
    memset(wheel.pixels, 0, 4 * (size_t)wheel.width * wheel.height);
    uint8_t *clear = NULL;
    size_t len = 0;
    const int ok = png_write_rgba(wheel.pixels, wheel.width, wheel.height, &clear, &len) == PNG_OK;
    png_free(wheel.pixels);
    if (ok) png_free(model->wheel), model->wheel = clear, model->wheel_len = len;
    return ok;
}

int nfs2_model_make(const Nfs2Geo *geo, const uint8_t *qfs, size_t qfs_len, Nfs3Model *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    Atlas *a = calloc(1, sizeof *a);
    size_t vertices = 0, triangles = 0, len = 0;
    for (int p = 0; p < NFS2_GEO_PARTS; p++) vertices += geo->part[p].vertices, triangles += 2 * (size_t)geo->part[p].polygons;
    int traffic = 1;
    for (int p = 0; p < NEAR_PARTS + 2 * WHEELS; p++) traffic &= geo->part[p].vertices == 0;
    /* the traffic's body is in both its levels, and each polygon of its wheels has its own vertices */
    if (traffic) vertices = 2 * vertices + 4 * (size_t)geo->part[TRAFFIC_WHEELS].polygons, triangles *= 2;
    Nfs3Car *car = calloc(1, sizeof *car);
    uint8_t *tga = NULL;
    int ok = a != NULL && car != NULL;
    if (ok) {
        car->vertices = malloc((vertices + 1) * sizeof *car->vertices);
        car->triangles = calloc(triangles + 1, sizeof *car->triangles);
        ok = car->vertices != NULL && car->triangles != NULL;
    }
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && read_textures(geo, qfs, qfs_len, a, err) && place(a, err);
    if (ok && (tga = picture(a, &len)) == NULL) { exchange_fail(err, "out of memory"); ok = 0; }
    if (ok) {
        add_part(car, "high body", geo, a, traffic ? TRAFFIC_BODY : 0, traffic ? FAR_PART + 1 : NEAR_PARTS - 1);
        add_part(car, "med body", geo, a, traffic ? TRAFFIC_BODY : FAR_PART, traffic ? FAR_PART + 1 : FAR_PART);
        add_wheels(car, geo, a, traffic);
        colours(car);
        ok = nfs3_model_make(car, tga, len, 0, NULL, out, err);
        if (ok && traffic && !clear_wheel(out)) { exchange_fail(err, "out of memory"); nfs3_model_free(out); ok = 0; }
    }
    if (car != NULL) free(car->vertices), free(car->triangles);
    free(car), free(a), free(tga);
    return ok;
}

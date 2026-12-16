/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The car importer's wheels from one picture (CarImportIn.wheel_png): the tyre frames, and the dark disc by each wheel and wall
 * across each axle, copied from the donor and laid on the model's wheels. See car_import.h. */
#include "formats/car_import_internal.h"
#include "formats/car_wheel_art.h"
#include "formats/png.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int ci_wheel_pictures(const CarImportIn *in, int size, FileSet *out, ExchangeError *err)
{
    static const char *const NAMES[CAR_WHEEL_FRAMES] = { "tyr1", "tyr2", "tyr3", "tyr4" };
    PngImage img;
    const PngResult r = png_read(in->wheel_png, in->wheel_png_len, &img);
    if (r != PNG_OK) { exchange_fail(err, "the wheel picture: %s", png_result_str(r)); return 0; }
    const size_t texels = (size_t)img.width * img.height;
    uint8_t *rgba = malloc(texels * 4), *frame = malloc((size_t)size * size * 4);
    int ok = rgba != NULL && frame != NULL;
    for (size_t i = 0; ok && i < texels; i++) {
        if (img.indexed) memcpy(rgba + 4 * i, img.palette + 3 * img.pixels[i], 3), rgba[4 * i + 3] = 255;
        else memcpy(rgba + 4 * i, img.pixels + 4 * i, 4);
    }
    for (int k = 0; ok && k < CAR_WHEEL_FRAMES; k++) {
        car_wheel_frame(rgba, (int)img.width, (int)img.height, k, size, frame);
        uint8_t *png = NULL;
        size_t len = 0;
        ok = png_write_rgba(frame, (uint32_t)size, (uint32_t)size, &png, &len) == PNG_OK && fileset_add_owned(out, NAMES[k], png, len);
        if (!ok) png_free(png);
    }
    if (!ok) exchange_fail(err, "out of memory");
    free(rgba), free(frame);
    png_free(img.pixels);
    return ok;
}

/* vertices' extents: the outer |x|, the sides' signs, y and z */
typedef struct { int32_t x, y0, y1, z0, z1; int left, rear; } Box;

static Box box_of(const MeshVertex *v, const uint32_t *index, uint32_t first, uint32_t n)
{
    Box b = { 0, INT32_MAX, INT32_MIN, INT32_MAX, INT32_MIN, 0, 0 };
    int64_t x = 0, z = 0;
    for (uint32_t i = 0; i < n; i++) {
        const MeshVertex p = v[index != NULL ? index[i] : first + i];
        const int32_t out = abs(p.x);
        b.x = out > b.x ? out : b.x, x += p.x, z += p.z;
        b.y0 = p.y < b.y0 ? p.y : b.y0, b.y1 = p.y > b.y1 ? p.y : b.y1;
        b.z0 = p.z < b.z0 ? p.z : b.z0, b.z1 = p.z > b.z1 ? p.z : b.z1;
    }
    b.left = x < 0, b.rear = z < 0;
    return b;
}

static int tyre_polygon(const MeshDesc *d, const MeshDescPolygon *p)
{
    const char *label = d->textures[p->texture].label;
    return strncmp(label, "frntires", sizeof d->textures[0].label) == 0 || strncmp(label, "rertires", sizeof d->textures[0].label) == 0;
}

/* the donor's wheel on the side `left` (-1: either) and end `rear`, its box; 0 without one */
static int donor_wheel(const MeshDesc *d, int left, int rear, Box *out)
{
    for (uint32_t i = 0; i < d->polygon_count; i++) {
        const MeshDescPolygon *p = &d->polygons[i];
        if (!tyre_polygon(d, p)) continue;
        uint32_t index[4];
        for (int k = 0; k < (p->flags & 7); k++) index[k] = p->vertex[k];
        *out = box_of(d->vertices, index, 0, p->flags & 7);
        if (out->rear == rear && (left < 0 || out->left == left)) return 1;
    }
    return 0;
}

/* the mesh's reference to the donor's `t`, added once */
static int ref_of(MeshDesc *m, const MeshTexture *t, ExchangeError *err)
{
    for (uint32_t i = 0; i < m->texture_count; i++)
        if (memcmp(&m->textures[i], t, sizeof *t) == 0) return (int)i;
    if (m->texture_count >= MESH_MAX_TEXTURES) { exchange_fail(err, "more than %d textures", MESH_MAX_TEXTURES); return -1; }
    if (!ci_grow((void **)&m->textures, m->texture_count + 1, sizeof *m->textures, err)) return -1;
    m->textures[m->texture_count] = *t;
    return (int)m->texture_count++;
}

int ci_wheel_backs(const MeshDesc *donor, const uint8_t *donor_group, const uint32_t first[4], const uint32_t count[4],
                   MeshDesc *out, uint8_t **group, ExchangeError *err)
{
    for (uint32_t i = 0; i < donor->polygon_count; i++) {
        const MeshDescPolygon *from = &donor->polygons[i];
        const MeshTexture *t = &donor->textures[from->texture];
        const int disc = strncmp(t->name, "circ", sizeof t->name) == 0, wall = strncmp(t->name, "shad", sizeof t->name) == 0;
        const int n = from->flags & 7;
        if (!disc && !wall) continue;
        uint32_t index[4];
        for (int k = 0; k < n; k++) index[k] = from->vertex[k];
        const Box was = box_of(donor->vertices, index, 0, (uint32_t)n);
        Box theirs, ours = { 0 };
        if (!donor_wheel(donor, disc ? was.left : -1, was.rear, &theirs) || theirs.y1 == theirs.y0 || theirs.x == 0) continue;
        int found = 0;
        for (int w = 0; w < 4 && !found; w++) {
            ours = box_of(out->vertices, NULL, first[w], count[w]);
            found = ours.rear == was.rear && (wall || ours.left == was.left);
        }
        if (!found) continue;
        const double scale = (double)(ours.y1 - ours.y0) / (theirs.y1 - theirs.y0);
        const int ref = ref_of(out, t, err);
        if (ref < 0 || !ci_grow((void **)&out->vertices, out->vertex_count + 4, sizeof *out->vertices, err) ||
            !ci_grow((void **)&out->uvs, out->uv_count + 4, sizeof *out->uvs, err) ||
            !ci_grow((void **)&out->polygons, out->polygon_count + 1, sizeof *out->polygons, err) ||
            !ci_grow((void **)group, out->polygon_count + 1, 1, err))
            return 0;
        MeshDescPolygon p = *from;
        p.texture = (uint8_t)ref;
        for (int k = 0; k < n; k++) {
            const MeshVertex v = donor->vertices[from->vertex[k]];
            /* a disc keeps its distance in from the wheel, in wheel heights; a wall its share of the half track */
            const double x = disc ? ours.x - (theirs.x - abs(v.x)) * scale : (double)ours.x * abs(v.x) / theirs.x;
            p.vertex[k] = out->vertex_count;
            out->vertices[out->vertex_count++] = (MeshVertex){
                (int32_t)lround(v.x < 0 ? -x : x),
                (int32_t)lround(ours.y0 + (v.y - theirs.y0) * scale),
                (int32_t)lround((ours.z0 + ours.z1) / 2.0 + (v.z - (theirs.z0 + theirs.z1) / 2.0) * scale),
            };
            if (from->has_uv) p.uv[k] = out->uv_count, out->uvs[out->uv_count++] = donor->uvs[from->uv[k]];
        }
        (*group)[out->polygon_count] = donor_group[i] < 3 ? donor_group[i] : 1;
        out->polygons[out->polygon_count++] = p;
    }
    return 1;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs3.h. Every count and offset is checked against the buffer before it is used: the files come from outside. */
#include "formats/nfs3.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    HEAD = 0x1F04,   /* the header's size; the three tables' offsets count from its end */
    N_TRIANGLES = 0x04, N_VERTICES = 0x08, VERTEX_TABLE = 0x10, NORMAL_TABLE = 0x14, TRIANGLE_TABLE = 0x18, HALF_SIZE = 0x28,
    N_DUMMIES = 0x34, DUMMY_AT = 0x38, N_PARTS = 0xF8, PART_CENTRE = 0xFC, PART_FIRST_VERTEX = 0x3FC, PART_VERTICES = 0x4FC,
    PART_FIRST_TRIANGLE = 0x5FC, PART_TRIANGLES = 0x6FC, N_PRIMARY = 0x7FC, PRIMARY = 0x800, N_SECONDARY = 0x900, SECONDARY = 0x904,
    DUMMY_NAMES = 0xA04, PART_NAMES = 0xE04, NAME_STRIDE = 64, COLOUR_STRIDE = 16, POINT = 12,
    TRIANGLE = 56, CORNERS = 4, FLAGS = 28, U = 32, T = 44,
    MOST = 1 << 16   /* no car comes near: bounds the allocations */
};

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }

static float lef(const uint8_t *p)
{
    const uint32_t u = le32(p);
    float f;
    memcpy(&f, &u, sizeof f);
    return isfinite(f) ? f : 0.0f;
}

static void point(const uint8_t *p, float out[3])
{
    for (int k = 0; k < 3; k++) out[k] = lef(p + 4 * k);
}

/* the file's table at header offset `at`: `count` records of `stride` bytes, NULL when they do not fit */
static const uint8_t *table(const uint8_t *data, size_t size, size_t at, size_t count, size_t stride)
{
    const size_t offset = le32(data + at), room = size - HEAD;
    if (offset > room || count > (room - offset) / stride) return NULL;
    return data + HEAD + offset;
}

static void colours(const uint8_t *data, size_t at, Nfs3Colour *out, int n)
{
    for (int i = 0; i < n; i++) {
        const uint8_t *c = data + at + (size_t)i * COLOUR_STRIDE;
        out[i] = (Nfs3Colour){ (int)le32(c), (int)le32(c + 4), (int)le32(c + 8), (int)le32(c + 12) };
    }
}

static int parse(const uint8_t *data, size_t size, Nfs3Car *car, ExchangeError *err)
{
    if (size < HEAD) { exchange_fail(err, "car.fce: cut short, %u bytes", (unsigned)size); return 0; }
    const uint32_t triangles = le32(data + N_TRIANGLES), vertices = le32(data + N_VERTICES), parts = le32(data + N_PARTS);
    const uint32_t dummies = le32(data + N_DUMMIES), primary = le32(data + N_PRIMARY), secondary = le32(data + N_SECONDARY);
    if (vertices == 0 || vertices > MOST || triangles == 0 || triangles > MOST || parts == 0 || parts > NFS3_PARTS || dummies > NFS3_DUMMIES || primary > NFS3_COLOURS ||
        secondary > NFS3_COLOURS) {
        exchange_fail(err, "car.fce: not an FCE3 mesh (%u vertices, %u triangles, %u parts)", (unsigned)vertices, (unsigned)triangles, (unsigned)parts);
        return 0;
    }
    const uint8_t *v = table(data, size, VERTEX_TABLE, vertices, POINT), *n = table(data, size, NORMAL_TABLE, vertices, POINT);
    const uint8_t *t = table(data, size, TRIANGLE_TABLE, triangles, TRIANGLE);
    if (v == NULL || n == NULL || t == NULL) { exchange_fail(err, "car.fce: cut short, a table runs past its end"); return 0; }
    car->n_vertices = (int)vertices, car->n_triangles = (int)triangles, car->n_parts = (int)parts, car->n_dummies = (int)dummies, car->n_colours = (int)primary;
    car->vertices = malloc(vertices * sizeof *car->vertices);
    car->normals = malloc(vertices * sizeof *car->normals);
    car->triangles = malloc(triangles * sizeof *car->triangles);
    if (car->vertices == NULL || car->normals == NULL || car->triangles == NULL) { exchange_fail(err, "car.fce: out of memory"); return 0; }
    point(data + HALF_SIZE, car->half);
    for (uint32_t i = 0; i < vertices; i++) point(v + (size_t)i * POINT, car->vertices[i]), point(n + (size_t)i * POINT, car->normals[i]);
    for (uint32_t i = 0; i < triangles; i++) {
        const uint8_t *r = t + (size_t)i * TRIANGLE;
        Nfs3Triangle *out = &car->triangles[i];
        out->page = le32(r), out->flags = le32(r + FLAGS);
        for (int k = 0; k < 3; k++) {
            const uint32_t corner = le32(r + CORNERS + 4 * k);
            out->v[k] = corner < MOST ? (int)corner : MOST;   /* checked against its part below */
            out->u[k] = lef(r + U + 4 * k), out->t[k] = lef(r + T + 4 * k);
        }
    }
    for (uint32_t i = 0; i < parts; i++) {
        const uint32_t first_v = le32(data + PART_FIRST_VERTEX + 4 * i), n_v = le32(data + PART_VERTICES + 4 * i);
        const uint32_t first_t = le32(data + PART_FIRST_TRIANGLE + 4 * i), n_t = le32(data + PART_TRIANGLES + 4 * i);
        if (first_v > vertices || n_v > vertices - first_v || first_t > triangles || n_t > triangles - first_t) {
            exchange_fail(err, "car.fce: part %u runs past the mesh", (unsigned)i);
            return 0;
        }
        for (uint32_t k = first_t; k < first_t + n_t; k++)
            for (int c = 0; c < 3; c++)
                if ((uint32_t)car->triangles[k].v[c] >= n_v) { exchange_fail(err, "car.fce: triangle %u has a corner outside its part", (unsigned)k); return 0; }
        Nfs3Part *part = &car->parts[i];
        part->first_vertex = (int)first_v, part->vertices = (int)n_v, part->first_triangle = (int)first_t, part->triangles = (int)n_t;
        point(data + PART_CENTRE + (size_t)i * POINT, part->centre);
        memcpy(part->name, data + PART_NAMES + (size_t)i * NAME_STRIDE, NAME_STRIDE);   /* name[64] stays 0 */
    }
    for (uint32_t i = 0; i < dummies; i++) {
        point(data + DUMMY_AT + (size_t)i * POINT, car->dummies[i].at);
        memcpy(car->dummies[i].name, data + DUMMY_NAMES + (size_t)i * NAME_STRIDE, NAME_STRIDE);
    }
    colours(data, PRIMARY, car->primary, (int)primary);
    colours(data, SECONDARY, car->secondary, (int)secondary);
    return 1;
}

int nfs3_fce_read(const uint8_t *data, size_t size, Nfs3Car *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    if (parse(data, size, out, err)) return 1;
    nfs3_car_free(out);
    return 0;
}

void nfs3_car_free(Nfs3Car *car)
{
    free(car->vertices), free(car->normals), free(car->triangles);
    memset(car, 0, sizeof *car);
}

/* the line at `*i` without its end of line or trailing blanks; `*i` moves past it. 0 at the end */
static int next_line(const uint8_t *text, size_t size, size_t *i, const uint8_t **line, size_t *n)
{
    if (*i >= size) return 0;
    size_t end = *i;
    while (end < size && text[end] != '\n') end++;
    *line = text + *i, *n = end - *i, *i = end + 1;
    while (*n > 0 && ((*line)[*n - 1] == '\r' || (*line)[*n - 1] == ' ' || (*line)[*n - 1] == '\t')) (*n)--;
    return 1;
}

int nfs3_carp_values(const uint8_t *text, size_t size, int tag, double *out, int cap)
{
    char want[16];
    const int w = snprintf(want, sizeof want, "(%d)", tag);
    size_t i = 0, n = 0;
    const uint8_t *line = NULL;
    while (next_line(text, size, &i, &line, &n)) {
        if (n < (size_t)w || memcmp(line + n - (size_t)w, want, (size_t)w) != 0) continue;
        if (!next_line(text, size, &i, &line, &n)) return 0;
        int count = 0;
        for (size_t at = 0; at < n;) {
            char number[32];
            size_t len = 0;
            while (at < n && line[at] != ',') {
                if (len + 1 < sizeof number) number[len++] = (char)line[at];
                at++;
            }
            at++;
            number[len] = '\0';
            char *end = NULL;
            const double value = strtod(number, &end);
            if (end == number) break;
            if (count < cap) out[count] = value;
            count++;
        }
        return count;
    }
    return 0;
}

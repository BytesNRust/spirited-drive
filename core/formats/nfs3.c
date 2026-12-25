/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs3.h. Every count and offset is checked against the buffer before it is used: the files come from outside. */
#include "formats/nfs3.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    FCE4_MAGIC = 0x00101014, NAME_STRIDE = 64, POINT = 12, TRIANGLE = 56, CORNERS = 4, FLAGS = 28, U = 32, T = 44,
    MOST = 1 << 16   /* no car comes near: bounds the allocations */
};

/* Where each header field is. FCE3 is Need for Speed III; FCE4 (High Stakes) opens with a version word, has a longer header and four-byte
 * colours; the tables' offsets count from the header's end in both. */
typedef struct {
    size_t head, n_triangles, n_vertices, vertex_table, normal_table, triangle_table, half_size, n_dummies, dummy_at, n_parts,
        part_centre, part_first_vertex, part_vertices, part_first_triangle, part_triangles, n_primary, primary, colour_stride,
        n_secondary, secondary,   /* 0: not read */
        dummy_names, part_names;
} Layout;

static const Layout FCE3 = { 0x1F04, 0x04, 0x08, 0x10, 0x14, 0x18, 0x28, 0x34, 0x38, 0xF8, 0xFC, 0x3FC, 0x4FC, 0x5FC, 0x6FC,
                             0x7FC, 0x800, 16, 0x900, 0x904, 0xA04, 0xE04 };
static const Layout FCE4 = { 0x2038, 0x08, 0x0C, 0x14, 0x18, 0x1C, 0x4C, 0x58, 0x5C, 0x11C, 0x120, 0x420, 0x520, 0x620, 0x720,
                             0x820, 0x824, 4, 0, 0, 0xA28, 0xE28 };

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
static const uint8_t *table(const uint8_t *data, size_t size, size_t head, size_t at, size_t count, size_t stride)
{
    const size_t offset = le32(data + at), room = size - head;
    if (offset > room || count > (room - offset) / stride) return NULL;
    return data + head + offset;
}

static void colours(const uint8_t *data, const Layout *at, size_t from, Nfs3Colour *out, int n)
{
    for (int i = 0; i < n; i++) {
        const uint8_t *c = data + from + (size_t)i * at->colour_stride;
        if (at->colour_stride == 4) out[i] = (Nfs3Colour){ c[0], c[1], c[2], c[3] };
        else out[i] = (Nfs3Colour){ (int)le32(c), (int)le32(c + 4), (int)le32(c + 8), (int)le32(c + 12) };
    }
}

/* High Stakes' part names (":HB", ":HLFW"...) as Need for Speed III words them, so that one importer serves both. A truck's middle
 * wheels keep their own names: the car the game drives has four. */
static void word_part(char name[NFS3_NAME])
{
    const char *const n = name;
    if (strcmp(n, ":HB") == 0) { strcpy(name, "high body"); return; }
    if (strcmp(n, ":MB") == 0) { strcpy(name, "medium body"); return; }
    if (strlen(n) != 5 || n[0] != ':' || (n[1] != 'H' && n[1] != 'M') || (n[2] != 'L' && n[2] != 'R') || (n[3] != 'F' && n[3] != 'R') ||
        n[4] != 'W')
        return;
    char code[5];
    memcpy(code, n + 1, sizeof code);
    snprintf(name, NFS3_NAME, "%s %s", code[0] == 'M' ? "medium wheel" : "wheel", code);
}

static int parse(const uint8_t *data, size_t size, Nfs3Car *car, ExchangeError *err)
{
    const int high_stakes = size >= 4 && le32(data) == FCE4_MAGIC;
    const Layout *at = high_stakes ? &FCE4 : &FCE3;
    if (size < at->head) { exchange_fail(err, "car.fce: cut short, %u bytes", (unsigned)size); return 0; }
    const uint32_t triangles = le32(data + at->n_triangles), vertices = le32(data + at->n_vertices), parts = le32(data + at->n_parts);
    const uint32_t dummies = le32(data + at->n_dummies), primary = le32(data + at->n_primary);
    const uint32_t secondary = at->n_secondary != 0 ? le32(data + at->n_secondary) : 0;
    if (vertices == 0 || vertices > MOST || triangles == 0 || triangles > MOST || parts == 0 || parts > NFS3_PARTS || dummies > NFS3_DUMMIES || primary > NFS3_COLOURS ||
        secondary > NFS3_COLOURS) {
        exchange_fail(err, "car.fce: not a car mesh (%u vertices, %u triangles, %u parts)", (unsigned)vertices, (unsigned)triangles, (unsigned)parts);
        return 0;
    }
    const uint8_t *v = table(data, size, at->head, at->vertex_table, vertices, POINT), *n = table(data, size, at->head, at->normal_table, vertices, POINT);
    const uint8_t *t = table(data, size, at->head, at->triangle_table, triangles, TRIANGLE);
    if (v == NULL || n == NULL || t == NULL) { exchange_fail(err, "car.fce: cut short, a table runs past its end"); return 0; }
    car->n_vertices = (int)vertices, car->n_triangles = (int)triangles, car->n_parts = (int)parts, car->n_dummies = (int)dummies, car->n_colours = (int)primary;
    car->high_stakes = high_stakes;
    car->tga_mark_wrong = !high_stakes;   /* NFS III never reads the mark, and some of its cars carry it over rows stored bottom first */
    car->vertices = malloc(vertices * sizeof *car->vertices);
    car->normals = malloc(vertices * sizeof *car->normals);
    car->triangles = malloc(triangles * sizeof *car->triangles);
    if (car->vertices == NULL || car->normals == NULL || car->triangles == NULL) { exchange_fail(err, "car.fce: out of memory"); return 0; }
    point(data + at->half_size, car->half);
    for (uint32_t i = 0; i < vertices; i++) point(v + (size_t)i * POINT, car->vertices[i]), point(n + (size_t)i * POINT, car->normals[i]);
    for (uint32_t i = 0; i < triangles; i++) {
        const uint8_t *r = t + (size_t)i * TRIANGLE;
        Nfs3Triangle *out = &car->triangles[i];
        out->page = le32(r), out->flags = le32(r + FLAGS);
        for (int k = 0; k < 3; k++) {
            const uint32_t corner = le32(r + CORNERS + 4 * k);
            out->v[k] = corner < MOST ? (int)corner : MOST;   /* checked against its part below */
            const float v_of_picture = lef(r + T + 4 * k);   /* High Stakes counts V from the picture's top, NFS III from its bottom */
            out->u[k] = lef(r + U + 4 * k), out->t[k] = high_stakes ? 1.0f - v_of_picture : v_of_picture;
        }
    }
    for (uint32_t i = 0; i < parts; i++) {
        const uint32_t first_v = le32(data + at->part_first_vertex + 4 * i), n_v = le32(data + at->part_vertices + 4 * i);
        const uint32_t first_t = le32(data + at->part_first_triangle + 4 * i), n_t = le32(data + at->part_triangles + 4 * i);
        if (first_v > vertices || n_v > vertices - first_v || first_t > triangles || n_t > triangles - first_t) {
            exchange_fail(err, "car.fce: part %u runs past the mesh", (unsigned)i);
            return 0;
        }
        for (uint32_t k = first_t; k < first_t + n_t; k++)
            for (int c = 0; c < 3; c++)
                if ((uint32_t)car->triangles[k].v[c] >= n_v) { exchange_fail(err, "car.fce: triangle %u has a corner outside its part", (unsigned)k); return 0; }
        Nfs3Part *part = &car->parts[i];
        part->first_vertex = (int)first_v, part->vertices = (int)n_v, part->first_triangle = (int)first_t, part->triangles = (int)n_t;
        point(data + at->part_centre + (size_t)i * POINT, part->centre);
        memcpy(part->name, data + at->part_names + (size_t)i * NAME_STRIDE, NAME_STRIDE);   /* name[64] stays 0 */
        if (high_stakes) word_part(part->name);
    }
    for (uint32_t i = 0; i < dummies; i++) {
        point(data + at->dummy_at + (size_t)i * POINT, car->dummies[i].at);
        memcpy(car->dummies[i].name, data + at->dummy_names + (size_t)i * NAME_STRIDE, NAME_STRIDE);
    }
    colours(data, at, at->primary, car->primary, (int)primary);
    colours(data, at, at->secondary, car->secondary, (int)secondary);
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

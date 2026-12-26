/* Pop-up headlights drawn on a car that has none (car_popup.h). */
#include "formats/car_popup.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FACE_MOST = 4095, CORNERS_MOST = 4 * CAR_POPUP_FACES_MAX };

/* a whole number at *at, spaces round it; 0 when there is none in low..high */
static int number(const char **at, int low, int high, int *out)
{
    const char *p = *at + strspn(*at, " ");
    if (*p < '0' || *p > '9') return 0;
    char *end = NULL;
    const long n = strtol(p, &end, 10);
    if (n < low || n > high) return 0;
    *out = (int)n;
    *at = end + strspn(end, " ");
    return 1;
}

static int has_face(const CarPopup *p, int face)
{
    for (int i = 0; i < p->count; i++)
        if (p->face[i] == face) return 1;
    return 0;
}

int car_popup_parse(const char *value, CarPopup *out)
{
    CarPopup p = { 0 };
    const char *at = value;
    if (!number(&at, CAR_POPUP_ANGLE_MIN, CAR_POPUP_ANGLE_MAX, &p.angle) || *at++ != ',' || !number(&at, 0, 100, &p.hinge) || *at++ != ';') return 0;
    do {
        int from = 0, to = 0;
        if (!number(&at, 0, FACE_MOST, &from)) return 0;
        to = from;
        if (*at == '-' && (at++, !number(&at, from, FACE_MOST, &to))) return 0;
        for (int f = from; f <= to; f++) {
            if (p.count == CAR_POPUP_FACES_MAX || has_face(&p, f)) return 0;
            p.face[p.count++] = (uint16_t)f;
        }
    } while (*at == ',' && at++);
    if (*at != '\0') return 0;
    *out = p;
    return 1;
}

int car_popup_format(const CarPopup *p, char *out, size_t size)
{
    int n = snprintf(out, size, "%d,%d;", p->angle, p->hinge);
    if (n < 0 || (size_t)n >= size || p->count == 0) return 0;
    size_t used = (size_t)n;
    for (int i = 0, last; i < p->count; i = last + 1) {
        for (last = i; last + 1 < p->count && p->face[last + 1] == p->face[last] + 1; last++) { }
        const char *const comma = i > 0 ? "," : "";
        n = last > i ? snprintf(out + used, size - used, "%s%d-%d", comma, p->face[i], p->face[last]) : snprintf(out + used, size - used, "%s%d", comma, p->face[i]);
        if (n < 0 || (size_t)n >= size - used) return 0;
        used += (size_t)n;
    }
    return 1;
}

int car_popup_file(const char *text, size_t size, CarPopup *out)
{
    for (size_t from = 0, to; from < size; from = to + 1) {
        for (to = from; to < size && text[to] != '\n'; to++) { }
        char line[CAR_POPUP_TEXT_MAX + 16];
        size_t n = to - from;
        if (n > 0 && text[from + n - 1] == '\r') n--;
        if (n >= sizeof line) continue;
        memcpy(line, text + from, n);
        line[n] = '\0';
        const char *at = line + strspn(line, " ");
        if (strncmp(at, "popup", 5) != 0) continue;
        at += 5 + strspn(at + 5, " ");
        if (*at == '=') return car_popup_parse(at + 1, out);
    }
    return 0;
}

/* the marked faces' own vertices, each once; `slot` of a vertex is its place here */
typedef struct {
    uint32_t vertex[CORNERS_MOST];
    uint32_t n;
} Lid;

static uint32_t slot(const Lid *lid, uint32_t vertex)
{
    uint32_t i = 0;
    while (i < lid->n && lid->vertex[i] != vertex) i++;
    return i;
}

static int corners(const MeshDescPolygon *p) { return p->flags & 7; }

/* 1 when a marked face runs b -> a: the edge a -> b is inside the lid */
static int inside(const MeshDesc *m, const CarPopup *p, uint32_t a, uint32_t b)
{
    for (int i = 0; i < p->count; i++) {
        const MeshDescPolygon *q = &m->polygons[p->face[i]];
        for (int k = 0, n = corners(q); k < n; k++)
            if (q->vertex[k] == b && q->vertex[(k + 1) % n] == a) return 1;
    }
    return 0;
}

/* where the hinge runs: across the car at `hinge` hundredths from the lid's rear edge to its front one, at the rear edge's height */
static void hinge_of(const MeshDesc *m, const Lid *lid, int hinge, int32_t *y, int32_t *z)
{
    MeshVertex rear = m->vertices[lid->vertex[0]];
    int32_t front = rear.z;
    for (uint32_t i = 1; i < lid->n; i++) {
        const MeshVertex v = m->vertices[lid->vertex[i]];
        if (v.z < rear.z || (v.z == rear.z && v.y > rear.y)) rear = v;
        if (v.z > front) front = v.z;
    }
    *y = rear.y;
    *z = rear.z + (int32_t)((int64_t)(front - rear.z) * hinge / 100);
}

/* `list` with room for `more` after its `count`; 0 and the list as it was */
static int grow(void **list, size_t count, size_t more, size_t size)
{
    void *const now = realloc(*list, (count + more) * size);
    if (now != NULL) *list = now;
    return now != NULL;
}

/* a new polygon in every group that draws `source` */
static void join_groups(MeshDesc *m, uint32_t source, uint32_t added)
{
    for (uint32_t g = 0; g < m->group_count; g++) {
        MeshDescGroup *group = &m->groups[g];
        for (uint32_t i = 0; i < group->count; i++)
            if (group->polygons[i] == source) {
                group->polygons[group->count++] = added;
                break;
            }
    }
}

/* every array with room for what a lid of `faces` faces adds */
static int room(MeshDesc *m, uint32_t faces, uint32_t n)
{
    const size_t polygons = faces + (size_t)4 * faces;   /* the holes and, at most, a wall an edge */
    if (!grow((void **)&m->vertices, m->vertex_count, 4 * (size_t)n, sizeof *m->vertices) || !grow((void **)&m->uvs, m->uv_count, 1, sizeof *m->uvs) ||
        !grow((void **)&m->polygons, m->polygon_count, polygons, sizeof *m->polygons) || !grow((void **)&m->parts, m->part_count, 1, sizeof *m->parts))
        return 0;
    for (uint32_t g = 0; g < m->group_count; g++)
        if (!grow((void **)&m->groups[g].polygons, m->groups[g].count, polygons, sizeof(uint32_t))) return 0;
    return 1;
}

int car_popup_apply(MeshDesc *m, const CarPopup *p, int dark, int u, int v, ExchangeError *err)
{
    Lid lid = { .n = 0 };
    for (uint32_t i = 0; i < m->part_count; i++)
        if (strncmp(m->parts[i].name, "popup", sizeof m->parts[i].name) == 0) return exchange_fail(err, "the car has pop-up headlights already"), 0;
    for (int i = 0; i < p->count; i++) {
        if (p->face[i] >= m->polygon_count) return exchange_fail(err, "face %d is not there: the car has %u", p->face[i], m->polygon_count), 0;
        const MeshDescPolygon *q = &m->polygons[p->face[i]];
        if (corners(q) < 3 || corners(q) > 4) return exchange_fail(err, "face %d has no area", p->face[i]), 0;
        for (int k = 0; k < corners(q); k++)
            if (slot(&lid, q->vertex[k]) == lid.n) lid.vertex[lid.n++] = q->vertex[k];
    }
    if (lid.n == 0) return exchange_fail(err, "no face is marked"), 0;
    const uint32_t n = lid.n;
    MeshDescPart part = { .name = "popup", .count = 2 * n };
    part.vertices = malloc(2 * (size_t)n * sizeof *part.vertices);
    if (part.vertices == NULL || !room(m, (uint32_t)p->count, n)) {
        free(part.vertices);
        return exchange_fail(err, "out of memory"), 0;
    }

    /* after the mesh's vertices: the raised copies, the holes' corners, and both's offsets to where they are with the lid up */
    int32_t hy = 0, hz = 0;
    hinge_of(m, &lid, p->hinge, &hy, &hz);
    const double turn = (double)p->angle * 3.14159265358979323846 / 180.0;
    const uint32_t top = m->vertex_count, hole = top + n;
    part.first_offset_vertex = hole + n;
    for (uint32_t i = 0; i < n; i++) {
        const MeshVertex was = m->vertices[lid.vertex[i]];
        const double dy = was.y - hy, dz = was.z - hz;
        m->vertices[top + i] = was;
        m->vertices[hole + i] = (MeshVertex){ was.x, hy, hz };
        m->vertices[part.first_offset_vertex + i] =
            (MeshVertex){ 0, (int32_t)lround(hy + dy * cos(turn) + dz * sin(turn)) - was.y, (int32_t)lround(hz + dz * cos(turn) - dy * sin(turn)) - was.z };
        m->vertices[part.first_offset_vertex + n + i] = (MeshVertex){ 0, was.y - hy, was.z - hz };
        part.vertices[i] = top + i, part.vertices[n + i] = hole + i;
    }
    m->vertex_count += 4 * n;

    if (dark >= 0) m->uvs[m->uv_count++] = (MeshUv){ u, v };
    for (int i = 0; i < p->count; i++) {
        const uint32_t at = p->face[i];
        MeshDescPolygon under = m->polygons[at];
        for (int k = 0; k < corners(&under); k++) under.vertex[k] = hole + slot(&lid, under.vertex[k]);
        if (dark >= 0) {
            under.texture = (uint8_t)dark, under.has_uv = 1;
            for (int k = 0; k < 4; k++) under.uv[k] = m->uv_count - 1;
        }
        join_groups(m, at, m->polygon_count);
        m->polygons[m->polygon_count++] = under;
    }
    for (int i = 0; i < p->count; i++) {
        const uint32_t at = p->face[i];
        const MeshDescPolygon face = m->polygons[at];
        for (int k = 0, sides = corners(&face); k < sides; k++) {
            const int k2 = (k + 1) % sides;
            const uint32_t a = face.vertex[k], b = face.vertex[k2], ia = slot(&lid, a), ib = slot(&lid, b);
            const MeshVertex up_a = m->vertices[part.first_offset_vertex + ia], up_b = m->vertices[part.first_offset_vertex + ib];
            if (inside(m, p, a, b) || (up_a.y == 0 && up_a.z == 0 && up_b.y == 0 && up_b.z == 0)) continue;   /* shared, or on the hinge */
            MeshDescPolygon wall = face;
            wall.flags = (uint8_t)((face.flags & ~7) | 4);
            wall.vertex[0] = top + ib, wall.vertex[1] = top + ia, wall.vertex[2] = a, wall.vertex[3] = b;
            wall.uv[0] = face.uv[k2], wall.uv[1] = face.uv[k], wall.uv[2] = face.uv[k], wall.uv[3] = face.uv[k2];
            join_groups(m, at, m->polygon_count);
            m->polygons[m->polygon_count++] = wall;
        }
    }
    /* last, so that inside() read the faces as they were */
    for (int i = 0; i < p->count; i++) {
        MeshDescPolygon *q = &m->polygons[p->face[i]];
        for (int k = 0; k < corners(q); k++) q->vertex[k] = top + slot(&lid, q->vertex[k]);
    }
    m->parts[m->part_count++] = part;
    return 1;
}

/* The reference of `d` that draws the bank's dark shape, added when the mesh has none, and the middle of that shape; -1 without one. */
static int dark_texture(const Fsh *bank, MeshDesc *d, int *u, int *v)
{
    uint32_t index = 0;
    FshEntry e;
    if (bank == NULL || fsh_find(bank, "shad", &index) != FSH_OK || fsh_entry(bank, index, &e) != FSH_OK) return -1;
    *u = e.width / 2, *v = e.height / 2;
    for (uint32_t i = 0; i < d->texture_count; i++)
        if (memcmp(d->textures[i].name, "shad", 4) == 0) return (int)i;
    if (d->texture_count >= MESH_MAX_TEXTURES) return -1;
    MeshTexture *const more = realloc(d->textures, ((size_t)d->texture_count + 1) * sizeof *more);
    if (more == NULL) return -1;
    d->textures = more;
    more[d->texture_count] = (MeshTexture){ .name = { 's', 'h', 'a', 'd' } };
    return (int)d->texture_count++;
}

int car_popup_mesh(const Mesh *mesh, const Fsh *bank, const CarPopup *popup, Mesh *out, uint8_t **bytes, ExchangeError *err)
{
    MeshDesc d;
    if (!mesh_describe(mesh, &d, err)) return 0;
    int u = 0, v = 0;
    const int dark = dark_texture(bank, &d, &u, &v);
    uint8_t *built = NULL;
    size_t size = 0;
    int ok = car_popup_apply(&d, popup, dark, u, v, err) && mesh_build(&d, &built, &size, err);
    mesh_desc_free(&d);
    if (ok && mesh_open(out, &(Chunk){ .kind = CHUNK_KIND_MESH, .data = built, .size = size }) != MESH_OK)
        ok = 0, (void)exchange_fail(err, "the car with its lids does not open");
    if (!ok) {
        free(built);
        return 0;
    }
    *bytes = built;
    return 1;
}

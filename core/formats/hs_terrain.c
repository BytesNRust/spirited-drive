#include "formats/hs_terrain.h"

#include "formats/hs_road.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    BLOCK_HEADER = 1512,
    POLYGON = 13,
    CHUNKS = 6,
    FINEST = 2,             /* the chunk at 16 */
    MARKS = 3,              /* the chunk at 24: flat things laid on the road, the lane lines among them */
    LINE_TEXTURE = 2048,    /* a lane line's texture: this and its number, "lin0".."lin9" of the disc's effects file */
    LINE_KINDS = 10,
    RECORD = 52,            /* of an object with vertices of its own */
    SCENERY = 4,            /* the chunks at 28 and 36: what stands on the land (walls, rails, trees, house fronts), of the block's own vertices */
    RECORDS_PER_BLOCK = 8,
    VERTICES = 4000,        /* of a block, and as many polygons of a chunk: more is a damaged file (the disc's have a few hundred) */
    SEARCH = 20000          /* how far a block's polygons, or the next block's vertices, are looked for */
};

static const int COUNT_AT[CHUNKS] = { 0, 8, 16, 24, 28, 36 };

typedef struct {
    int vertices, polygons[CHUNKS], total;
} Block;

static unsigned u16(const uint8_t *p) { return (unsigned)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static float number(const uint8_t *p)
{
    const uint32_t bits = u32(p);
    float v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

/* 1 when `count` points at p are all where the road is: what else lies in a block reads as numbers out of all measure, tiny ones, or a run of zeros */
static int vertices_at(const uint8_t *p, int count, const double *road)
{
    static const double REACH[3] = { 300, 150, 300 };
    for (int i = 0; i < count; ++i, p += 12) {
        int zeros = 0;
        for (int k = 0; k < 3; ++k) {
            const float v = number(p + 4 * k);
            if (!isfinite(v) || (v != 0 && fabsf(v) < 1e-20f) || fabs(v - road[k]) > REACH[k]) return 0;
            zeros += v == 0;
        }
        if (zeros == 3) return 0;
    }
    return 1;
}

/* 1 when the polygons at p are polygons of a block of `vertices`: every corner one of its vertices, at least three of them different, and the three flag
 * bytes as the disc's are (the first a multiple of 4, the second of the bits 1, 32 and 128). Without the flags, the list before the polygons, which ends in
 * zeros, reads as polygons two bytes early: every first corner vertex 0, every texture a corner's number. */
static int polygons_at(const uint8_t *p, int count, int vertices)
{
    for (int i = 0; i < count; ++i, p += POLYGON) {
        unsigned v[4];
        int same = 0;
        for (int k = 0; k < 4; ++k) {
            v[k] = u16(p + 2 * k);
            if (v[k] >= (unsigned)vertices) return 0;
            for (int j = 0; j < k; ++j)
                if (v[j] == v[k]) {
                    ++same;
                    break;
                }
        }
        if (same > 1 || (p[10] & 0x03) != 0 || (p[11] & 0x5e) != 0) return 0;
    }
    return 1;
}

static int block_header(const uint8_t *p, Block *block)
{
    const uint32_t vertices = u32(p + 88);
    if (vertices > VERTICES) return 0;
    *block = (Block){ .vertices = (int)vertices };
    for (int i = 0; i < CHUNKS; ++i) {
        const uint32_t count = u32(p + COUNT_AT[i]);
        if (count > VERTICES) return 0;
        block->polygons[i] = (int)count;
        block->total += (int)count;
    }
    return 1;
}

/* colours: a vertex's 4 bytes, past its block's vertices */
static void add_quads(const uint8_t *polygons, int count, const uint8_t *vertices, const uint8_t *colours, Nfs3Frd *frd)
{
    for (int i = 0; i < count; ++i, polygons += POLYGON) {
        Nfs3Quad *q = &frd->quads[frd->quad_count++];
        *q = (Nfs3Quad){ .texture = (uint16_t)u16(polygons + 8), .texture_flags = (uint16_t)u16(polygons + 10) };
        for (int c = 0; c < 4; ++c) {
            for (int k = 0; k < 3; ++k) q->corner[c][k] = number(vertices + 12 * u16(polygons + 2 * c) + 4 * k);
            q->shade[c] = nfs3_brightness(colours + 4 * u16(polygons + 2 * c));
        }
    }
}

static int is_line(const uint8_t *polygon) { return u16(polygon + 8) - LINE_TEXTURE < LINE_KINDS; }

static void add_lines(const uint8_t *polygons, int count, const uint8_t *vertices, Nfs3Frd *frd)
{
    for (int i = 0; i < count; ++i, polygons += POLYGON) {
        if (!is_line(polygons)) continue;
        const unsigned kind = u16(polygons + 8) - LINE_TEXTURE;
        Nfs3Quad *q = &frd->marks[frd->mark_count++];
        *q = (Nfs3Quad){ .texture = (uint16_t)kind };
        for (int c = 0; c < 4; ++c)
            for (int k = 0; k < 3; ++k) q->corner[c][k] = number(vertices + 12 * u16(polygons + 2 * c) + 4 * k);
    }
}

/* the picture's corner (0 the top left, then clockwise) an upright polygon's first vertex takes when its two highest neighbours are its top edge: the solid
 * objects' polygons, and the blocks' own with a flag, whose meaning is not read */
static unsigned turn_of(const uint8_t *polygon, const uint8_t *vertices)
{
    float c[4][3];
    for (int k = 0; k < 4; ++k)
        for (int axis = 0; axis < 3; ++axis) c[k][axis] = number(vertices + 12 * u16(polygon + 2 * k) + 4 * axis);
    const float a[3] = { c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2] }, b[3] = { c[3][0] - c[1][0], c[3][1] - c[1][1], c[3][2] - c[1][2] };
    const float nx = a[1] * b[2] - a[2] * b[1], ny = a[2] * b[0] - a[0] * b[2], nz = a[0] * b[1] - a[1] * b[0];
    if (ny * ny > (nx * nx + ny * ny + nz * nz) / 4) return 0;          /* lying: as it comes */
    unsigned top = 0;
    for (unsigned k = 1; k < 4; ++k)
        if (c[k][1] + c[(k + 1) % 4][1] > c[top][1] + c[(top + 1) % 4][1]) top = k;
    return top;
}

static unsigned root_of(unsigned *parent, unsigned v)
{
    while (parent[v] != v) v = parent[v] = parent[parent[v]];
    return v;
}

/* a chunk of scenery polygons into objects: those that share corners are one. Its corners are kept as its own, from the middle of its foot. 0 out of memory */
static int add_scenery(const uint8_t *polygons, int count, const uint8_t *vertices, int vertex_count, Nfs3Frd *frd)
{
    unsigned *parent = malloc(((size_t)vertex_count + 1) * sizeof *parent), *to = malloc(((size_t)vertex_count + 1) * sizeof *to),
             *used = malloc(((size_t)vertex_count + 1) * sizeof *used);
    int ok = parent != NULL && to != NULL && used != NULL;
    for (int v = 0; ok && v < vertex_count; ++v) parent[v] = (unsigned)v;
    for (int i = 0; ok && i < count; ++i)
        for (int k = 1; k < 4; ++k)
            parent[root_of(parent, u16(polygons + i * POLYGON + 2 * k))] = root_of(parent, u16(polygons + i * POLYGON));
    for (int first = 0; ok && first < count; ++first) {
        const unsigned group = root_of(parent, u16(polygons + first * POLYGON));
        int said = is_line(polygons + first * POLYGON);   /* a lane line laid among the scenery is frd's mark, no object */
        for (int i = 0; i < first; ++i) said |= !is_line(polygons + i * POLYGON) && root_of(parent, u16(polygons + i * POLYGON)) == group;
        if (said) continue;
        memset(to, 0xff, ((size_t)vertex_count + 1) * sizeof *to);
        int polygon_count = 0, used_count = 0;
        for (int i = first; i < count; ++i) {
            if (is_line(polygons + i * POLYGON) || root_of(parent, u16(polygons + i * POLYGON)) != group) continue;
            ++polygon_count;
            for (int k = 0; k < 4; ++k) {
                const unsigned v = u16(polygons + i * POLYGON + 2 * k);
                if (to[v] == UINT32_MAX) to[v] = (unsigned)used_count, used[used_count++] = v;
            }
        }
        Nfs3Object *o = nfs3_frd_add_object(frd, used_count, polygon_count);
        if (o == NULL) { ok = 0; break; }
        float low[3], high[3];
        for (int v = 0; v < used_count; ++v)
            for (int axis = 0; axis < 3; ++axis) {
                const float x = o->vertices[v][axis] = number(vertices + 12 * used[v] + 4 * axis);
                if (v == 0 || x < low[axis]) low[axis] = x;
                if (v == 0 || x > high[axis]) high[axis] = x;
            }
        o->position[0] = (low[0] + high[0]) / 2.0, o->position[1] = low[1], o->position[2] = (low[2] + high[2]) / 2.0;
        for (int v = 0; v < used_count; ++v)
            for (int axis = 0; axis < 3; ++axis) o->vertices[v][axis] = (float)(o->vertices[v][axis] - o->position[axis]);
        for (int i = first, n = 0; i < count; ++i) {
            const uint8_t *p = polygons + i * POLYGON;
            if (is_line(p) || root_of(parent, u16(p)) != group) continue;
            Nfs3Polygon *q = &o->polygons[n++];
            for (int k = 0; k < 4; ++k) q->vertex[k] = (uint16_t)to[u16(p + 2 * k)];
            /* a flag says the picture is turned on the polygon; with none, the vertices' order is the whole answer */
            q->texture = (uint16_t)(4 * (u16(p + 8) % (UINT16_MAX / 4)) + (p[10] == 0 ? 0 : turn_of(p, vertices)));
        }
    }
    free(parent), free(to), free(used);
    return ok;
}

/* 1 when the 52 bytes at p are an object's record: type 2 or 4, its place, and its three lists as long as its counts say, one after the other */
static int record_at(const uint8_t *p)
{
    const uint32_t type = u32(p), vertices = u32(p + 32), polygons = u32(p + 44);
    if ((type != 2 && type != 4) || u32(p + 24) != 0 || u32(p + 28) != 0 || vertices == 0 || vertices > VERTICES || polygons == 0 || polygons > VERTICES
        || u32(p + 40) != u32(p + 36) + 12 * vertices || u32(p + 48) != u32(p + 40) + 4 * vertices)
        return 0;
    for (int k = 0; k < 3; ++k)
        if (!(fabsf(number(p + 12 + 4 * k)) < 1e5f)) return 0;   /* not a number too */
    return 1;
}

/* one object of a record into frd, its lists at `at`. -1 when what is there is not them, 0 out of memory */
static int add_solid(const uint8_t *record, const uint8_t *at, Nfs3Frd *frd)
{
    const int vertices = (int)u32(record + 32), polygons = (int)u32(record + 44);
    const uint8_t *first = at + 16 * (size_t)vertices;
    for (int i = 0; i < 3 * vertices; ++i)
        if (!(fabsf(number(at + 4 * i)) < 1e5f)) return -1;
    for (int i = 0; i < polygons; ++i)
        for (int k = 0; k < 4; ++k)
            if (u16(first + i * POLYGON + 2 * k) >= (unsigned)vertices) return -1;
    Nfs3Object *o = nfs3_frd_add_object(frd, vertices, polygons);
    if (o == NULL) return 0;
    for (int k = 0; k < 3; ++k) o->position[k] = number(record + 12 + 4 * k);
    for (int i = 0; i < 3 * vertices; ++i) o->vertices[i / 3][i % 3] = number(at + 4 * i);
    for (int i = 0; i < polygons; ++i) {
        const uint8_t *p = first + i * POLYGON;
        for (int k = 0; k < 4; ++k) o->polygons[i].vertex[k] = (uint16_t)u16(p + 2 * k);
        o->polygons[i].texture = (uint16_t)(4 * (u16(p + 8) % (UINT16_MAX / 4)) + turn_of(p, at));
    }
    return 1;
}

/* the objects with vertices of their own, wherever they are past the road: a list is its records, then each one's vertices, colours and polygons in order.
 * The program's addresses in the records say where one list of records ends. 0 out of memory */
static int read_solids(const uint8_t *data, size_t size, size_t at, Nfs3Frd *frd)
{
    while (at + RECORD <= size) {
        if (!record_at(data + at)) {
            ++at;
            continue;
        }
        size_t count = 1;
        while (at + (count + 1) * RECORD <= size && record_at(data + at + count * RECORD)) {
            const uint8_t *last = data + at + (count - 1) * RECORD;
            if (u32(last + RECORD + 36) != u32(last + 48) + POLYGON * u32(last + 44)) break;
            ++count;
        }
        size_t lists = at + count * RECORD;
        for (size_t i = 0; i < count; ++i) {
            const uint8_t *record = data + at + i * RECORD;
            const size_t length = 16 * (size_t)u32(record + 32) + POLYGON * (size_t)u32(record + 44);
            if (length > size - lists) break;
            const int added = add_solid(record, data + lists, frd);
            if (added == 0) return 0;
            if (added < 0) break;
            lists += length;
        }
        at += count * RECORD;
    }
    return 1;
}

/* the finest quads and the scenery of every block into frd, whose quads have room for theirs */
static int read_blocks(const uint8_t *data, size_t size, const Block *blocks, int count, const Nfs3RoadPoint *road, int records, size_t at, Nfs3Frd *frd,
                       ExchangeError *err)
{
    for (int b = 0; b < count; ++b) {
        const Block *block = &blocks[b];
        const size_t lists = at + 16 * (size_t)block->vertices;          /* past the vertices and their colours */
        const size_t length = (size_t)block->total * POLYGON;
        if (lists > size || length > size - lists) {
            exchange_fail(err, "block %d ends past the file", b);
            return 0;
        }
        /* only the chunks up to the finest are checked: in a few blocks what a later chunk's count points at is not polygons */
        const int told = block->polygons[0] + block->polygons[1] + block->polygons[FINEST];
        size_t found = 0, next = lists + length;
        for (size_t p = lists; told > 0 && p <= size - length && p - lists < SEARCH; ++p)
            if (polygons_at(data + p, told, block->vertices)) {
                found = p;
                next = p + length;
                break;
            }
        if (found != 0)
            add_quads(data + found + (size_t)(block->polygons[0] + block->polygons[1]) * POLYGON, block->polygons[FINEST], data + at, data + at + 12 * (size_t)block->vertices, frd);
        if (found != 0) {
            const size_t marks = found + (size_t)(block->polygons[0] + block->polygons[1] + block->polygons[FINEST]) * POLYGON;
            const int n = block->polygons[MARKS];
            if (marks <= size && (size_t)n * POLYGON <= size - marks && polygons_at(data + marks, n, block->vertices))
                add_lines(data + marks, n, data + at, frd);
        }
        if (found != 0) {
            size_t p = found;
            for (int chunk = 0; chunk < SCENERY; ++chunk) p += (size_t)block->polygons[chunk] * POLYGON;
            for (int chunk = SCENERY; chunk < CHUNKS; ++chunk) {
                const int n = block->polygons[chunk];
                const size_t bytes = (size_t)n * POLYGON;
                if (p <= size && bytes <= size - p && polygons_at(data + p, n, block->vertices)) {
                    add_lines(data + p, n, data + at, frd);
                    if (!add_scenery(data + p, n, data + at, block->vertices, frd)) {
                        exchange_fail(err, "out of memory");
                        return 0;
                    }
                }
                p += bytes;
            }
        }
        if (b + 1 == count) break;

        const int record = (b + 1) * RECORDS_PER_BLOCK;
        const Nfs3RoadPoint *near = &road[record + 4 < records ? record + 4 : records - 1];
        const int vertices = blocks[b + 1].vertices;
        const size_t need = 12 * (size_t)vertices;
        size_t p = next;
        while (need <= size && p <= size - need && p - next < SEARCH && !vertices_at(data + p, vertices, near->position)) ++p;
        if (need > size || p > size - need || p - next >= SEARCH) {
            exchange_fail(err, "block %d is not where it should be", b + 1);
            return 0;
        }
        at = p;
    }
    return 1;
}

int hs_terrain_read(const uint8_t *data, size_t size, Nfs3Frd *frd, ExchangeError *err)
{
    *frd = (Nfs3Frd){0};
    Nfs3RoadPoint *road = NULL;
    int records = 0;
    if (!hs_road_read(data, size, &road, &records, err)) return 0;

    /* hs_road_read checked the head: the road is whole and there are (records + 7) / 8 blocks */
    const int count = (records - 1) / RECORDS_PER_BLOCK + 1;
    const size_t headers = 36 + 84 * (size_t)records;
    const size_t start = headers + (size_t)count * BLOCK_HEADER;
    Block *blocks = calloc((size_t)count, sizeof *blocks);
    int ok = blocks != NULL, quads = 0, marks = 0;
    if (!ok) exchange_fail(err, "out of memory");
    if (ok && start > size) {
        ok = 0;
        exchange_fail(err, "the file is cut short: no blocks after the road");
    }
    for (int b = 0; ok && b < count; ++b) {
        ok = block_header(data + headers + (size_t)b * BLOCK_HEADER, &blocks[b]);
        if (!ok) exchange_fail(err, "block %d's header is not one", b);
        else quads += blocks[b].polygons[FINEST], marks += blocks[b].polygons[MARKS];
        for (int chunk = SCENERY; ok && chunk < CHUNKS; ++chunk) marks += blocks[b].polygons[chunk];
    }
    if (ok && quads > 0 && (frd->quads = malloc((size_t)quads * sizeof *frd->quads)) == NULL) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    if (ok && marks > 0 && (frd->marks = malloc((size_t)marks * sizeof *frd->marks)) == NULL) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    ok = ok && read_blocks(data, size, blocks, count, road, records, start, frd, err);
    if (ok && !read_solids(data, size, start, frd)) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    free(blocks);
    free(road);
    if (!ok) nfs3_frd_free(frd);
    return ok;
}

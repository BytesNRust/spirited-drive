#include "formats/nfs3_frd.h"

#include <stdlib.h>
#include <string.h>

enum { FILE_HEADER = 28, MAX_BLOCKS = 500, BLOCK_HEAD = 12 + 4 * 12, NEIGHBOURS = 0x12C * 4, COUNTS = 8, VERTEX = 12, VERTEX_SHADE = 4,
       POLYGON = 14, POLYGON_DATA = 8, SURFACE_AT = 1, CHUNKS = 7, FINE_FIRST = 4, FINE_LAST = 5, LANE_CHUNK = 6, OBJECT_CHUNKS = 4, OBJECT_PLACED = 4, OBJECT_ANIMATED = 3, KEYFRAME = 20,
       TEXTURE = 47 };

/* the file read from front to back; a read past its end sets `bad` and returns NULL (or 0) from then on */
typedef struct {
    const uint8_t *data;
    size_t size, at;
    int bad;
} Cursor;

typedef struct {
    const uint8_t *vertices;
    const uint8_t *shading;     /* 4 bytes a vertex: blue, green, red, alpha */
    uint32_t count;
    const uint8_t *surfaces;    /* 8 bytes a polygon of the finest chunk */
    uint32_t surface_count;
} Block;

static const uint8_t *take(Cursor *c, uint64_t bytes)
{
    if (c->bad || bytes > c->size - c->at) {
        c->bad = 1;
        return NULL;
    }
    const uint8_t *p = c->data + c->at;
    c->at += (size_t)bytes;
    return p;
}

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)u16(p) | (uint32_t)u16(p + 2) << 16; }
static float f32(const uint8_t *p)
{
    const uint32_t bits = u32(p);
    float v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

static uint32_t next_u32(Cursor *c)
{
    const uint8_t *p = take(c, 4);
    return p != NULL ? u32(p) : 0;
}

static void read_block(Cursor *c, Block *block)
{
    take(c, BLOCK_HEAD);
    block->count = next_u32(c);
    take(c, 5 * 4);                             /* how many of them each level of detail uses */
    block->vertices = take(c, (uint64_t)block->count * VERTEX);
    block->shading = take(c, (uint64_t)block->count * VERTEX_SHADE);
    take(c, NEIGHBOURS);
    uint32_t n[COUNTS];
    for (int i = 0; i < COUNTS; ++i) n[i] = next_u32(c);
    /* n: start position, positions, polygons, road, extra objects, polygon objects, sounds, lights */
    take(c, (uint64_t)n[1] * 8);
    block->surface_count = n[2];
    block->surfaces = take(c, (uint64_t)n[2] * POLYGON_DATA);
    take(c, (uint64_t)n[3] * 12 + (uint64_t)n[4] * 20 + (uint64_t)n[5] * 20 + (uint64_t)n[6] * 16
                + (uint64_t)n[7] * 16);
}

/* appends `count` polygons of `block` (`finest`: they have their surfaces). A corner that is not one of its vertices leaves the polygon out
 * with `droppable` (a lane mark, decoration) and is refused without. 0 when refused or out of memory */
static int add_quads(Nfs3Quad **list, int *n, const Block *block, const uint8_t *polygons, uint32_t count, int finest, int droppable)
{
    Nfs3Quad *grown = realloc(*list, ((size_t)*n + count) * sizeof *grown);
    if (grown == NULL) return 0;
    *list = grown;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *p = polygons + (size_t)i * POLYGON;
        Nfs3Quad *q = &grown[*n];
        int k = 0;
        for (; k < 4; ++k) {
            const uint32_t v = u16(p + 2 * k);
            if (v >= block->count) break;
            for (int axis = 0; axis < 3; ++axis) q->corner[k][axis] = f32(block->vertices + (size_t)v * VERTEX + 4 * axis);
            const uint8_t *s = block->shading + (size_t)v * VERTEX_SHADE;
            q->shade[k] = (uint8_t)((114 * s[0] + 587 * s[1] + 299 * s[2] + 500) / 1000);
        }
        if (k < 4) {
            if (!droppable) return 0;
            continue;
        }
        q->texture = u16(p + 8);
        q->texture_flags = u16(p + 10);
        q->flags = p[12];
        q->surface = finest && i < block->surface_count ? block->surfaces[(size_t)i * POLYGON_DATA + SURFACE_AT] : 0;
        ++*n;
    }
    return 1;
}

Nfs3Object *nfs3_frd_add_object(Nfs3Frd *frd, int vertex_count, int polygon_count)
{
    Nfs3Object *grown = realloc(frd->objects, ((size_t)frd->object_count + 1) * sizeof *grown);
    if (grown == NULL) return NULL;
    frd->objects = grown;
    Nfs3Object *o = &frd->objects[frd->object_count++];
    memset(o, 0, sizeof *o);
    o->vertices = calloc((size_t)vertex_count + 1, sizeof *o->vertices);
    o->polygons = calloc((size_t)polygon_count + 1, sizeof *o->polygons);
    if (o->vertices == NULL || o->polygons == NULL) return NULL;
    o->vertex_count = vertex_count, o->polygon_count = polygon_count;
    return o;
}

/* an object with `vertex_count` vertices and `polygon_count` polygons, its corners read from `polygons` and checked; NULL on a corner that
 * is not there or out of memory */
static Nfs3Object *add_object(Nfs3Frd *frd, uint32_t vertex_count, const uint8_t *polygons, uint32_t polygon_count)
{
    Nfs3Object *o = nfs3_frd_add_object(frd, (int)vertex_count, (int)polygon_count);
    if (o == NULL) return NULL;
    for (uint32_t i = 0; i < polygon_count; ++i) {
        const uint8_t *p = polygons + (size_t)i * POLYGON;
        for (int k = 0; k < 4; ++k) {
            o->polygons[i].vertex[k] = u16(p + 2 * k);
            if (o->polygons[i].vertex[k] >= vertex_count) return NULL;
        }
        o->polygons[i].texture = u16(p + 8);
    }
    return o;
}

/* a block's own object: its corners are the block's vertices; they are kept as their own, from the middle of their foot */
static int add_block_object(Nfs3Frd *frd, const Block *block, const uint8_t *polygons, uint32_t count)
{
    uint32_t *to = malloc(((size_t)block->count + 1) * sizeof *to);
    uint8_t *renumbered = malloc((size_t)count * POLYGON);
    float (*used)[3] = malloc(((size_t)block->count + 1) * sizeof *used);
    uint32_t used_count = 0;
    int ok = to != NULL && renumbered != NULL && used != NULL;
    if (ok) {
        memset(to, 0xff, ((size_t)block->count + 1) * sizeof *to);
        memcpy(renumbered, polygons, (size_t)count * POLYGON);
    }
    for (uint32_t i = 0; ok && i < count; ++i)
        for (int k = 0; ok && k < 4; ++k) {
            uint8_t *at = renumbered + (size_t)i * POLYGON + 2 * k;
            const uint32_t v = u16(at);
            if (v >= block->count) { ok = 0; break; }
            if (to[v] == UINT32_MAX) {
                for (int axis = 0; axis < 3; ++axis) used[used_count][axis] = f32(block->vertices + (size_t)v * VERTEX + 4 * axis);
                to[v] = used_count++;
            }
            at[0] = (uint8_t)to[v], at[1] = (uint8_t)(to[v] >> 8);
        }
    Nfs3Object *o = ok ? add_object(frd, used_count, renumbered, count) : NULL;
    ok = o != NULL;
    if (ok) {
        float low[3], high[3];
        memcpy(low, used[0], sizeof low), memcpy(high, used[0], sizeof high);
        for (uint32_t v = 1; v < used_count; ++v)
            for (int axis = 0; axis < 3; ++axis) {
                if (used[v][axis] < low[axis]) low[axis] = used[v][axis];
                if (used[v][axis] > high[axis]) high[axis] = used[v][axis];
            }
        o->position[0] = (low[0] + high[0]) / 2.0, o->position[1] = low[1], o->position[2] = (low[2] + high[2]) / 2.0;
        for (uint32_t v = 0; v < used_count; ++v)
            for (int axis = 0; axis < 3; ++axis) o->vertices[v][axis] = (float)(used[v][axis] - o->position[axis]);
    }
    free(to), free(renumbered), free(used);
    return ok;
}

/* a block's polygons: the finest chunks go to frd, the rest is walked over, and its own objects go to frd */
static int read_polygons(Cursor *c, const Block *block, Nfs3Frd *frd)
{
    for (int chunk = 0; chunk < CHUNKS; ++chunk) {
        const uint32_t count = next_u32(c);
        if (count == 0) continue;
        if (next_u32(c) != count) return 0;
        const uint8_t *polygons = take(c, (uint64_t)count * POLYGON);
        if (polygons == NULL) return 0;
        if (chunk >= FINE_FIRST && chunk <= FINE_LAST && !add_quads(&frd->quads, &frd->quad_count, block, polygons, count, chunk == FINE_FIRST, 0)) return 0;
        if (chunk == LANE_CHUNK && !add_quads(&frd->marks, &frd->mark_count, block, polygons, count, 0, 1)) return 0;
    }
    for (int chunk = 0; chunk < OBJECT_CHUNKS; ++chunk) {
        if (next_u32(c) == 0) continue;
        const uint32_t objects = next_u32(c);
        for (uint32_t i = 0; i < objects && !c->bad; ++i) {
            if (next_u32(c) != 1) continue;    /* the other types are listed after the blocks */
            const uint32_t count = next_u32(c);
            const uint8_t *polygons = take(c, (uint64_t)count * POLYGON);
            if (polygons == NULL || (count > 0 && !add_block_object(frd, block, polygons, count))) return 0;
        }
    }
    return !c->bad;
}

/* one of the lists after the blocks: objects with vertices of their own */
static int read_objects(Cursor *c, Nfs3Frd *frd)
{
    const uint32_t count = next_u32(c);
    for (uint32_t i = 0; i < count && !c->bad; ++i) {
        const uint32_t type = next_u32(c);
        take(c, 8);
        double position[3] = { 0, 0, 0 };
        if (type == OBJECT_PLACED) {
            const uint8_t *p = take(c, 12 + 4);
            if (p == NULL) return 0;
            for (int axis = 0; axis < 3; ++axis) position[axis] = f32(p + 4 * axis);
        } else if (type == OBJECT_ANIMATED) {
            const uint8_t *head = take(c, 9 * 2 + 1 + 1 + 2 + 2);
            if (head == NULL) return 0;
            const uint32_t frames = u16(head + 20);
            const uint8_t *keys = take(c, (uint64_t)frames * KEYFRAME);
            if (keys == NULL) return 0;
            for (int axis = 0; axis < 3 && frames > 0; ++axis) position[axis] = (int32_t)u32(keys + 4 * axis) / 65536.0;
        } else return 0;
        const uint32_t vertex_count = next_u32(c);
        const uint8_t *vertices = take(c, (uint64_t)vertex_count * VERTEX);
        take(c, (uint64_t)vertex_count * VERTEX_SHADE);
        const uint32_t polygon_count = next_u32(c);
        const uint8_t *polygons = take(c, (uint64_t)polygon_count * POLYGON);
        if (vertices == NULL || polygons == NULL) return 0;
        Nfs3Object *o = add_object(frd, vertex_count, polygons, polygon_count);
        if (o == NULL) return 0;
        memcpy(o->position, position, sizeof o->position);
        for (uint32_t v = 0; v < vertex_count; ++v)
            for (int axis = 0; axis < 3; ++axis) o->vertices[v][axis] = f32(vertices + (size_t)v * VERTEX + 4 * axis);
    }
    return !c->bad;
}

static int read_textures(Cursor *c, Nfs3Frd *frd)
{
    const uint32_t count = next_u32(c);
    const uint8_t *records = take(c, (uint64_t)count * TEXTURE);
    if (records == NULL || count == 0) return 0;
    frd->textures = malloc((size_t)count * sizeof *frd->textures);
    if (frd->textures == NULL) return 0;
    frd->texture_count = (int)count;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *r = records + (size_t)i * TEXTURE;
        Nfs3Texture *t = &frd->textures[i];
        t->width = u16(r);
        t->height = u16(r + 2);
        for (int k = 0; k < 8; ++k) t->uv[k] = f32(r + 8 + 4 * k);
        t->lane = r[44] != 0;
        t->bitmap = u16(r + 45);
    }
    for (int i = 0; i < frd->quad_count; ++i)
        if (frd->quads[i].texture >= count) return 0;
    int marks = 0;
    for (int i = 0; i < frd->mark_count; ++i) {
        if (frd->marks[i].texture < count && frd->textures[frd->marks[i].texture].lane) frd->marks[marks++] = frd->marks[i];
    }
    frd->mark_count = marks;
    for (int i = 0; i < frd->object_count; ++i)
        for (int p = 0; p < frd->objects[i].polygon_count; ++p)
            if (frd->objects[i].polygons[p].texture >= count) return 0;
    return 1;
}

static int read_file(Cursor *c, Block *blocks, Nfs3Frd *frd)
{
    take(c, FILE_HEADER);
    const uint32_t last = next_u32(c);
    if (c->bad || last >= MAX_BLOCKS) return 0;
    const uint32_t count = last + 1;
    for (uint32_t b = 0; b < count && !c->bad; ++b) read_block(c, &blocks[b]);
    if (c->bad) return 0;
    for (uint32_t b = 0; b < count; ++b)
        if (!read_polygons(c, &blocks[b], frd)) return 0;
    for (uint32_t list = 0; list < 4 * count + 1; ++list)
        if (!read_objects(c, frd)) return 0;
    return read_textures(c, frd);
}

int nfs3_frd_read(const uint8_t *data, size_t size, Nfs3Frd *frd, ExchangeError *err)
{
    memset(frd, 0, sizeof *frd);
    Block *blocks = malloc(MAX_BLOCKS * sizeof *blocks);
    if (blocks == NULL) {
        exchange_fail(err, "out of memory");
        return 0;
    }
    Cursor c = {data, size, 0, 0};
    const int ok = read_file(&c, blocks, frd);
    free(blocks);
    if (!ok) {
        nfs3_frd_free(frd);
        exchange_fail(err, "not the .FRD of a Need for Speed III track, or a damaged one");
    }
    return ok;
}

void nfs3_frd_free(Nfs3Frd *frd)
{
    for (int i = 0; i < frd->object_count; ++i) free(frd->objects[i].vertices), free(frd->objects[i].polygons);
    free(frd->objects);
    free(frd->quads);
    free(frd->marks);
    free(frd->textures);
    memset(frd, 0, sizeof *frd);
}

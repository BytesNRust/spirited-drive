#include "formats/nfs3_frd.h"

#include <stdlib.h>
#include <string.h>

enum { FILE_HEADER = 28, MAX_BLOCKS = 500, BLOCK_HEAD = 12 + 4 * 12, NEIGHBOURS = 0x12C * 4, COUNTS = 8, VERTEX = 12, VERTEX_SHADE = 4,
       POLYGON = 14, CHUNKS = 7, FINE_FIRST = 4, FINE_LAST = 5, OBJECT_CHUNKS = 4, OBJECT_PLACED = 4, OBJECT_ANIMATED = 3, KEYFRAME = 20,
       TEXTURE = 47 };

/* the file read from front to back; a read past its end sets `bad` and returns NULL (or 0) from then on */
typedef struct {
    const uint8_t *data;
    size_t size, at;
    int bad;
} Cursor;

typedef struct {
    const uint8_t *vertices;
    uint32_t count;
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
    take(c, (uint64_t)block->count * VERTEX_SHADE + NEIGHBOURS);
    uint32_t n[COUNTS];
    for (int i = 0; i < COUNTS; ++i) n[i] = next_u32(c);
    /* n: start position, positions, polygons, road, extra objects, polygon objects, sounds, lights */
    take(c, (uint64_t)n[1] * 8 + (uint64_t)n[2] * 8 + (uint64_t)n[3] * 12 + (uint64_t)n[4] * 20 + (uint64_t)n[5] * 20 + (uint64_t)n[6] * 16
                + (uint64_t)n[7] * 16);
}

/* appends `count` polygons of `block`; 0 when a corner is not one of its vertices, or out of memory */
static int add_quads(Nfs3Frd *frd, const Block *block, const uint8_t *polygons, uint32_t count)
{
    Nfs3Quad *grown = realloc(frd->quads, ((size_t)frd->quad_count + count) * sizeof *grown);
    if (grown == NULL) return 0;
    frd->quads = grown;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *p = polygons + (size_t)i * POLYGON;
        Nfs3Quad *q = &frd->quads[frd->quad_count];
        for (int k = 0; k < 4; ++k) {
            const uint32_t v = u16(p + 2 * k);
            if (v >= block->count) return 0;
            for (int axis = 0; axis < 3; ++axis) q->corner[k][axis] = f32(block->vertices + (size_t)v * VERTEX + 4 * axis);
        }
        q->texture = u16(p + 8);
        q->texture_flags = u16(p + 10);
        q->flags = p[12];
        ++frd->quad_count;
    }
    return 1;
}

/* a block's polygons: the finest chunks go to frd, the rest and its objects' are walked over */
static int read_polygons(Cursor *c, const Block *block, Nfs3Frd *frd)
{
    for (int chunk = 0; chunk < CHUNKS; ++chunk) {
        const uint32_t count = next_u32(c);
        if (count == 0) continue;
        if (next_u32(c) != count) return 0;
        const uint8_t *polygons = take(c, (uint64_t)count * POLYGON);
        if (polygons == NULL) return 0;
        if (chunk >= FINE_FIRST && chunk <= FINE_LAST && !add_quads(frd, block, polygons, count)) return 0;
    }
    for (int chunk = 0; chunk < OBJECT_CHUNKS; ++chunk) {
        if (next_u32(c) == 0) continue;
        const uint32_t objects = next_u32(c);
        for (uint32_t i = 0; i < objects && !c->bad; ++i)
            if (next_u32(c) == 1) take(c, (uint64_t)next_u32(c) * POLYGON);
    }
    return !c->bad;
}

static int skip_objects(Cursor *c)
{
    const uint32_t count = next_u32(c);
    for (uint32_t i = 0; i < count && !c->bad; ++i) {
        const uint32_t type = next_u32(c);
        take(c, 8);
        if (type == OBJECT_PLACED) take(c, 12 + 4);
        else if (type == OBJECT_ANIMATED) {
            const uint8_t *head = take(c, 9 * 2 + 1 + 1 + 2 + 2);
            if (head != NULL) take(c, (uint64_t)u16(head + 20) * KEYFRAME);
        } else return 0;
        take(c, (uint64_t)next_u32(c) * (VERTEX + VERTEX_SHADE));
        take(c, (uint64_t)next_u32(c) * POLYGON);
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
        if (!skip_objects(c)) return 0;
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
    free(frd->quads);
    free(frd->textures);
    memset(frd, 0, sizeof *frd);
}

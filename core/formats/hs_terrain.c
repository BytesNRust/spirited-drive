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

static void add_quads(const uint8_t *polygons, int count, const uint8_t *vertices, Nfs3Frd *frd)
{
    for (int i = 0; i < count; ++i, polygons += POLYGON) {
        Nfs3Quad *q = &frd->quads[frd->quad_count++];
        *q = (Nfs3Quad){ .texture = (uint16_t)u16(polygons + 8) };
        for (int c = 0; c < 4; ++c)
            for (int k = 0; k < 3; ++k) q->corner[c][k] = number(vertices + 12 * u16(polygons + 2 * c) + 4 * k);
    }
}

/* the finest quads of every block into frd, whose quads have room for them */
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
            add_quads(data + found + (size_t)(block->polygons[0] + block->polygons[1]) * POLYGON, block->polygons[FINEST], data + at, frd);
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
    int ok = blocks != NULL, quads = 0;
    if (!ok) exchange_fail(err, "out of memory");
    if (ok && start > size) {
        ok = 0;
        exchange_fail(err, "the file is cut short: no blocks after the road");
    }
    for (int b = 0; ok && b < count; ++b) {
        ok = block_header(data + headers + (size_t)b * BLOCK_HEADER, &blocks[b]);
        if (ok) quads += blocks[b].polygons[FINEST];
        else exchange_fail(err, "block %d's header is not one", b);
    }
    if (ok && quads > 0 && (frd->quads = malloc((size_t)quads * sizeof *frd->quads)) == NULL) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    ok = ok && read_blocks(data, size, blocks, count, road, records, start, frd, err);
    free(blocks);
    free(road);
    if (!ok) nfs3_frd_free(frd);
    return ok;
}

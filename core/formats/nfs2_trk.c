#include "formats/nfs2_trk.h"

#include <stdlib.h>
#include <string.h>

enum { HEADER = 0x20, SUPER_COUNT_AT = 0x18, BLOCK_COUNT_AT = 0x1c, SUPER_HEADER = 12, REF = 12, COUNTS_AT = 68, VERTEX_AT = 88, VERTEX = 6, POLY = 8, MAX_BLOCKS = 4096 };
/* the block's counts, u16 each, from COUNTS_AT; the polygons before the high ones are coarser copies */
enum { SHARED, LOW_VERTICES, MEDIUM_VERTICES, HIGH_VERTICES, LOW, LOW_EXTRA, MEDIUM, MEDIUM_EXTRA, HIGH, HIGH_EXTRA, COUNTS };

typedef struct {
    const uint8_t *data, *refs;
    size_t size;
    int blocks;
} Trk;

typedef struct {
    const uint8_t *vertices, *polys;   /* polys: the high ones */
    int shared, vertex_count, poly_count;
} Block;

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static int parse_block(const Trk *trk, size_t at, Block *block)
{
    if (at > trk->size || trk->size - at < VERTEX_AT) return 0;
    int counts[COUNTS];
    for (int i = 0; i < COUNTS; ++i) counts[i] = u16(trk->data + at + COUNTS_AT + 2 * i);
    const int skipped = counts[LOW] + counts[LOW_EXTRA] + counts[MEDIUM] + counts[MEDIUM_EXTRA];
    block->shared = counts[SHARED];
    block->vertex_count = counts[SHARED] + counts[HIGH_VERTICES];
    block->poly_count = counts[HIGH] + counts[HIGH_EXTRA];
    const size_t need = (size_t)VERTEX * block->vertex_count + (size_t)POLY * (skipped + block->poly_count);
    if (need > trk->size - at - VERTEX_AT) return 0;
    block->vertices = trk->data + at + VERTEX_AT;
    block->polys = block->vertices + (size_t)VERTEX * block->vertex_count + (size_t)POLY * skipped;
    return 1;
}

/* a vertex in metres; a shared one is measured from the next block's reference point */
static void corner(const Trk *trk, const Block *block, int index, int b, float out[3])
{
    const uint8_t *ref = trk->refs + (size_t)REF * (index < block->shared ? (b + 1) % trk->blocks : b);
    for (int k = 0; k < 3; ++k)
        out[k] = (float)(((double)(int32_t)u32(ref + 4 * k) + (double)(int16_t)u16(block->vertices + VERTEX * index + 2 * k) * 256.0) / 65536.0);
}

static int add_block(const Trk *trk, const Block *block, int b, Nfs3Quad *quads)
{
    for (int q = 0; q < block->poly_count; ++q) {
        const uint8_t *p = block->polys + (size_t)POLY * q;
        Nfs3Quad quad = { .texture = u16(p) };
        for (int c = 0; c < 4; ++c) {
            if (p[4 + c] >= block->vertex_count) return 0;
            corner(trk, block, p[4 + c], b, quad.corner[c]);
        }
        if (quads != NULL) quads[q] = quad;
    }
    return 1;
}

static int each_block(const Trk *trk, uint32_t supers, int (*fn)(void *context, size_t at, int block), void *context)
{
    int b = 0;
    for (uint32_t s = 0; s < supers; ++s) {
        const size_t super = u32(trk->data + HEADER + 4 * s);
        if (super > trk->size || trk->size - super < SUPER_HEADER) return 0;
        const uint32_t count = u32(trk->data + super + 4);
        if (count > (uint32_t)(trk->blocks - b) || count > (trk->size - super - SUPER_HEADER) / 4) return 0;
        for (uint32_t j = 0; j < count; ++j, ++b) {
            const size_t offset = u32(trk->data + super + SUPER_HEADER + 4 * j);
            if (offset > trk->size - super || !fn(context, super + offset, b)) return 0;
        }
    }
    return b == trk->blocks;
}

/* the header read into *trk: its superblocks' number, 0 when it is not a usable .TRK */
static uint32_t open_trk(Trk *trk, const uint8_t *data, size_t size)
{
    const uint32_t supers = u32(data + SUPER_COUNT_AT), blocks = u32(data + BLOCK_COUNT_AT);
    *trk = (Trk){ .data = data, .size = size, .blocks = (int)blocks };
    if (blocks == 0 || blocks > MAX_BLOCKS || supers == 0 || supers > blocks || size - HEADER < (size_t)4 * supers + (size_t)REF * blocks) return 0;
    trk->refs = data + HEADER + (size_t)4 * supers;
    return supers;
}

static int is_trk(const uint8_t *data, size_t size) { return size >= HEADER && memcmp(data, "TRAC", 4) == 0; }

int nfs2_trk_each_block(const uint8_t *data, size_t size, int (*fn)(void *context, size_t at, int block), void *context)
{
    Trk trk;
    const uint32_t supers = is_trk(data, size) ? open_trk(&trk, data, size) : 0;
    return supers != 0 && each_block(&trk, supers, fn, context);
}

typedef struct {
    const Trk *trk;
    Nfs3Quad *quads;   /* NULL: only counted */
    long total;
} Walk;

static int walk_block(void *context, size_t at, int b)
{
    Walk *w = context;
    Block block;
    if (!parse_block(w->trk, at, &block)) return 0;
    if (!add_block(w->trk, &block, b, w->quads != NULL ? w->quads + w->total : NULL)) return 0;
    w->total += block.poly_count;
    return (size_t)w->total <= w->trk->size / POLY;   /* blocks laid over each other: a damaged file */
}

/* Every block of every superblock: the number of high polygons, -1 when something does not fit; with `quads`, they are written there. */
static long walk(const Trk *trk, uint32_t supers, Nfs3Quad *quads)
{
    Walk w = { trk, quads, 0 };
    return each_block(trk, supers, walk_block, &w) ? w.total : -1;
}

int nfs2_trk_read(const uint8_t *data, size_t size, Nfs3Frd *ground, ExchangeError *err)
{
    *ground = (Nfs3Frd){0};
    if (!is_trk(data, size)) {
        exchange_fail(err, "not a Need for Speed II track (.TRK)");
        return 0;
    }
    Trk trk;
    const uint32_t supers = open_trk(&trk, data, size);
    const long count = supers != 0 ? walk(&trk, supers, NULL) : -1;
    if (count <= 0) {
        exchange_fail(err, "the .TRK is damaged");
        return 0;
    }
    Nfs3Quad *quads = malloc((size_t)count * sizeof *quads);
    if (quads == NULL) {
        exchange_fail(err, "out of memory");
        return 0;
    }
    (void)walk(&trk, supers, quads);   /* the same bytes: it cannot fail now */
    ground->quads = quads;
    ground->quad_count = (int)count;
    return 1;
}

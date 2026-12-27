#include "formats/nfs2_objects.h"

#include "formats/nfs2_trk.h"

#include <stdlib.h>
#include <string.h>

enum {
    EXTRA_HEADER = 8, SHAPE_HEADER = 8, VERTEX = 6, POLYGON = 8, PLACEMENT_HEADER = 4, POSITION = 12, MOVING_HEADER = 8, FRAME = 20,
    TYPE_SHAPES = 8, TYPE_STANDING = 7, TYPE_STANDING_B = 18, TYPE_STANDING_C = 19, CLASS_STANDING = 1, CLASS_MOVING = 3, CLASS_SMALL = 4,
    TRK_EXTRA_COUNT_AT = 8, TRK_TABLE_AT = 64, TRK_BLOCK_HEADER = 68,
    COL_HEADER = 16, COL_VERSION = 11, MOST = 1 << 16, MOST_VERTICES = 256
};

static unsigned u16(const uint8_t *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* a group of extra blocks that share their shapes: a .TRK block's, or the .COL's */
typedef struct {
    const uint8_t *data;   /* where the offsets count from */
    size_t size;           /* from there to the end of the file */
    const uint8_t *table;
    unsigned count;
} Group;

typedef struct {
    const uint8_t *data;   /* its records */
    size_t size;
    unsigned records;
    int type;
} Extra;

static int extra_at(const Group *g, unsigned i, Extra *e)
{
    const size_t at = u32(g->table + 4 * i);
    if (at > g->size || g->size - at < EXTRA_HEADER) return 0;
    const size_t size = u32(g->data + at);
    if (size < EXTRA_HEADER || size > g->size - at) return 0;
    *e = (Extra){ g->data + at + EXTRA_HEADER, size - EXTRA_HEADER, u16(g->data + at + 6), g->data[at + 4] };
    return 1;
}

/* room for one more in *items; NULL when there is none */
static void *grow(void **items, int count, size_t each)
{
    if (count >= MOST) return NULL;
    if ((count & (count - 1)) == 0) {   /* 0 and the powers of two: double */
        void *more = realloc(*items, (size_t)(count ? 2 * count : 1) * each);
        if (more == NULL) return NULL;
        *items = more;
    }
    return (char *)*items + (size_t)count * each;
}

static int corners(const uint8_t *v)
{
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        int seen = 0;
        for (int k = 0; k < i; ++k) seen |= v[k] == v[i];
        n += !seen;
    }
    return n;
}

static int add_shape(Nfs2Objects *o, const uint8_t *r, size_t size)
{
    const int vertices = (int)u16(r + 4), polygons = (int)u16(r + 6);
    if (vertices > MOST_VERTICES || (size_t)VERTEX * vertices + (size_t)POLYGON * polygons > size - SHAPE_HEADER) return 0;
    Nfs2Shape *s = grow((void **)&o->shapes, o->shape_count, sizeof *s);
    if (s == NULL) return 0;
    *s = (Nfs2Shape){ .vertex_count = vertices };
    ++o->shape_count;
    s->vertices = malloc((size_t)vertices * sizeof *s->vertices + 1);
    s->polygons = malloc((size_t)polygons * sizeof *s->polygons + 1);
    if (s->vertices == NULL || s->polygons == NULL) return 0;
    const uint8_t *p = r + SHAPE_HEADER;
    for (int v = 0; v < vertices; ++v, p += VERTEX)
        for (int k = 0; k < 3; ++k) s->vertices[v][k] = (float)(int16_t)u16(p + 2 * k) / 256.0f;
    for (int q = 0; q < polygons; ++q, p += POLYGON) {
        for (int c = 0; c < 4; ++c)
            if (p[4 + c] >= vertices) return 0;
        if (corners(p + 4) < 3) continue;
        s->polygons[s->polygon_count++] = (Nfs2Polygon){ (uint16_t)u16(p), (uint16_t)u16(p + 2), { p[4], p[5], p[6], p[7] }, 0 };
    }
    return 1;
}

static int read_shapes(Nfs2Objects *o, const Extra *e)
{
    size_t at = 0;
    for (unsigned i = 0; i < e->records; ++i) {
        if (e->size - at < SHAPE_HEADER) return 0;
        const size_t size = u32(e->data + at);
        if (size < SHAPE_HEADER || size > e->size - at || !add_shape(o, e->data + at, size)) return 0;
        at += size;
    }
    return 1;
}

static int add_placement(Nfs2Objects *o, const uint8_t *position, int shape)
{
    Nfs2Placement *p = grow((void **)&o->placements, o->placement_count, sizeof *p);
    if (p == NULL) return 0;
    for (int k = 0; k < 3; ++k) p->position[k] = (int32_t)u32(position + 4 * k) / 65536.0;
    p->shape = shape;
    p->anchor = 0;
    p->apart = 0;
    ++o->placement_count;
    return 1;
}

/* the placements of the shapes [first, first + shapes) */
static int read_placements(Nfs2Objects *o, const Extra *e, int first, int shapes)
{
    size_t at = 0;
    for (unsigned i = 0; i < e->records; ++i) {
        if (e->size - at < PLACEMENT_HEADER) return 0;
        const uint8_t *r = e->data + at;
        const size_t size = u16(r);
        if (size < PLACEMENT_HEADER || size > e->size - at) return 0;
        at += size;
        const int klass = r[2], shape = r[3];
        size_t position;
        if (klass == CLASS_STANDING || klass == CLASS_SMALL) {
            position = PLACEMENT_HEADER;
        } else if (klass == CLASS_MOVING) {
            if (size < MOVING_HEADER) return 0;
            const size_t frames = u16(r + 4);
            if (frames == 0 || frames > (size - MOVING_HEADER) / FRAME) return 0;
            position = MOVING_HEADER;
        } else {
            continue;
        }
        if (size < position + POSITION || shape >= shapes || !add_placement(o, r + position, first + shape)) return 0;
    }
    return 1;
}

/* the group's shapes first: its placements name them by their place among them */
static int read_group(Nfs2Objects *o, const Group *g)
{
    const int first = o->shape_count;
    Extra e;
    for (unsigned i = 0; i < g->count; ++i) {
        if (!extra_at(g, i, &e)) return 0;
        if (e.type == TYPE_SHAPES && !read_shapes(o, &e)) return 0;
    }
    for (unsigned i = 0; i < g->count; ++i) {
        (void)extra_at(g, i, &e);
        if ((e.type == TYPE_STANDING || e.type == TYPE_STANDING_B || e.type == TYPE_STANDING_C) && !read_placements(o, &e, first, o->shape_count - first)) return 0;
    }
    return 1;
}

typedef struct {
    const uint8_t *data;
    size_t size;
    Nfs2Objects *out;
} Trk;

static int trk_block(void *context, size_t at, int block)
{
    (void)block;
    const Trk *trk = context;
    if (trk->size - at < TRK_BLOCK_HEADER) return 0;
    const uint8_t *b = trk->data + at;
    Group g = { b, trk->size - at, NULL, u16(b + TRK_EXTRA_COUNT_AT) };
    if (g.count == 0) return 1;
    const size_t table = (size_t)TRK_TABLE_AT + u32(b + TRK_TABLE_AT);
    if (table > g.size || (size_t)4 * g.count > g.size - table) return 0;
    g.table = b + table;
    return read_group(trk->out, &g);
}

static int read_col(Nfs2Objects *o, const uint8_t *col, size_t size)
{
    if (size < COL_HEADER || memcmp(col, "COLL", 4) != 0 || u32(col + 4) != COL_VERSION) return 0;
    const uint32_t blocks = u32(col + 12);
    if (blocks > (size - COL_HEADER) / 4) return 0;
    const Group g = { col + COL_HEADER, size - COL_HEADER, col + COL_HEADER, blocks };
    return read_group(o, &g);
}

int nfs2_objects_read(const uint8_t *trk, size_t trk_size, const uint8_t *col, size_t col_size, Nfs2Objects *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    Trk context = { trk, trk_size, out };
    if (nfs2_trk_each_block(trk, trk_size, trk_block, &context) && read_col(out, col, col_size)) return 1;
    nfs2_objects_free(out);
    exchange_fail(err, "the track's objects are damaged");
    return 0;
}

void nfs2_objects_free(Nfs2Objects *o)
{
    for (int i = 0; i < o->shape_count; ++i) free(o->shapes[i].vertices), free(o->shapes[i].polygons);
    free(o->shapes);
    free(o->placements);
    memset(o, 0, sizeof *o);
}

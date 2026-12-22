/* The objects of a Need for Speed II track, over a made-up .TRK and .COL. */
#include "formats/nfs2_objects.h"
#include "test.h"

#include <string.h>

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v & 0xffff), put16(p + 2, v >> 16); }
static void put_position(uint8_t *p, double x, double y, double z)
{
    put32(p, (uint32_t)(int32_t)(x * 65536)), put32(p + 4, (uint32_t)(int32_t)(y * 65536)), put32(p + 8, (uint32_t)(int32_t)(z * 65536));
}

/* an extra block of `count` records, `size` bytes of them already at b + 8; its whole size */
static size_t seal(uint8_t *b, int type, unsigned count, size_t size)
{
    put32(b, (uint32_t)(8 + size)), b[4] = (uint8_t)type, put16(b + 6, count);
    return 8 + size;
}

/* shapes: a square of 2 m (with a degenerate polygon after it), then a triangle; two bytes of padding after the first */
static size_t shapes(uint8_t *b)
{
    uint8_t *r = b + 8;
    static const int16_t square[4][3] = { { -256, 0, 0 }, { 256, 0, 0 }, { 256, 512, 0 }, { -256, 512, 0 } };
    put16(r + 4, 4), put16(r + 6, 2);
    for (int v = 0; v < 4; ++v)
        for (int k = 0; k < 3; ++k) put16(r + 8 + 6 * v + 2 * k, (uint16_t)square[v][k]);
    uint8_t *p = r + 8 + 24;
    put16(p, 3), put16(p + 2, 0xffff), p[4] = 0, p[5] = 1, p[6] = 2, p[7] = 3;
    put16(p + 8, 9), put16(p + 10, 0xffff), p[12] = 0, p[13] = 1, p[14] = 1, p[15] = 0;   /* two corners: skipped */
    const size_t first = 8 + 24 + 16 + 2;
    put32(r, (uint32_t)first);
    uint8_t *s = r + first;
    put16(s + 4, 3), put16(s + 6, 1);
    put16(s + 8 + 12 + 2, 256);
    p = s + 8 + 18;
    put16(p, 5), put16(p + 2, 6), p[4] = 0, p[5] = 1, p[6] = 2, p[7] = 2;
    put32(s, 8 + 18 + 8);
    return seal(b, 8, 2, first + 8 + 18 + 8);
}

/* a standing object of shape 1 at (10, 1, 20), a small one (class 4) of shape 0 at (-3, 0, 4) */
static size_t standing(uint8_t *b, int type)
{
    uint8_t *r = b + 8;
    put16(r, 16), r[2] = 1, r[3] = 1, put_position(r + 4, 10, 1, 20);
    put16(r + 16, 20), r[18] = 4, r[19] = 0, put_position(r + 20, -3, 0, 4);
    return seal(b, type, 2, 36);
}

/* a moving one of shape 0, two frames: the first at (7, 0, 8) */
static size_t moving(uint8_t *b, int type)
{
    uint8_t *r = b + 8;
    put16(r, 8 + 40), r[2] = 3, r[3] = 0, put16(r + 4, 2), put16(r + 6, 1);
    put_position(r + 8, 7, 0, 8), put_position(r + 28, 100, 0, 100);
    return seal(b, type, 1, 48);
}

enum { TRK_BLOCK = 0x20 + 4 + 12 + 16, TABLE = 96, EXTRAS = 4 };

/* a .TRK of one superblock of one block with the extra blocks 8, 7, 18 and 19; the block's first extra in *at. Its size. */
static size_t make_trk(uint8_t *d, size_t at[EXTRAS])
{
    memcpy(d, "TRAC", 4), put32(d + 0x18, 1), put32(d + 0x1c, 1), put32(d + 0x20, 0x20 + 4 + 12);
    uint8_t *super = d + 0x20 + 4 + 12;
    put32(super + 4, 1), put32(super + 12, 16);
    uint8_t *block = super + 16;
    put16(block + 8, EXTRAS), put16(block + 10, 0x1234);   /* the count is u16: what follows it is not part of it */
    put32(block + 64, TABLE - 64);
    size_t end = TABLE + 4 * EXTRAS;
    for (int i = 0; i < EXTRAS; ++i) {
        put32(block + TABLE + 4 * i, (uint32_t)end);
        at[i] = (size_t)(block - d) + end;
        end += i == 0 ? shapes(block + end) : i == 3 ? moving(block + end, 19) : standing(block + end, i == 1 ? 7 : 18);
    }
    return (size_t)(block - d) + end;
}

/* a .COL with its own shapes and one object of them */
static size_t make_col(uint8_t *d)
{
    memcpy(d, "COLL", 4), put32(d + 4, 11), put32(d + 12, 2);
    size_t end = 16 + 8;
    put32(d + 16, (uint32_t)(end - 16)), end += shapes(d + end);
    put32(d + 20, (uint32_t)(end - 16));
    uint8_t *r = d + end + 8;
    put16(r, 16), r[2] = 1, r[3] = 0, put_position(r + 4, 1, 2, 3);
    end += seal(d + end, 7, 1, 16);
    put32(d + 8, (uint32_t)end);
    return end;
}

static uint8_t trk[2048], col[1024];
static size_t trk_size, col_size, extra[EXTRAS];

static void make(void)
{
    memset(trk, 0, sizeof trk), memset(col, 0, sizeof col);
    trk_size = make_trk(trk, extra), col_size = make_col(col);
}

static void test_reads_both_files(void)
{
    make();
    Nfs2Objects o;
    ExchangeError err = {{0}};
    CHECK(nfs2_objects_read(trk, trk_size, col, col_size, &o, &err));
    CHECK(o.shape_count == 4 && o.placement_count == 6);
    if (o.shape_count != 4 || o.placement_count != 6) return;
    const Nfs2Shape *square = &o.shapes[0];
    CHECK(square->vertex_count == 4 && square->polygon_count == 1);
    CHECK(square->vertices[2][0] == 1.0f && square->vertices[2][1] == 2.0f && square->vertices[2][2] == 0.0f);
    CHECK(square->polygons[0].texture == 3 && square->polygons[0].back == NFS2_NO_BACK && square->polygons[0].vertex[3] == 3);
    CHECK(o.shapes[1].polygon_count == 1 && o.shapes[1].polygons[0].back == 6);
    CHECK(o.placements[0].shape == 1 && o.placements[0].position[0] == 10 && o.placements[0].position[1] == 1 && o.placements[0].position[2] == 20);
    CHECK(o.placements[1].shape == 0 && o.placements[1].position[0] == -3);
    CHECK(o.placements[4].shape == 0 && o.placements[4].position[0] == 7 && o.placements[4].position[2] == 8);
    CHECK(o.placements[5].shape == 2 && o.placements[5].position[1] == 2);   /* the .COL's object shows the .COL's shape */
    nfs2_objects_free(&o);
}

static int refused(size_t trk_cut)
{
    Nfs2Objects o;
    ExchangeError err = {{0}};
    const int ok = nfs2_objects_read(trk, trk_cut, col, col_size, &o, &err);
    const int empty = o.shapes == NULL && o.placements == NULL && o.shape_count == 0;
    nfs2_objects_free(&o);
    return !ok && empty && strstr(err.message, "damaged") != NULL;
}

static void test_refusals(void)
{
    make(), put32(trk + extra[0] + 8, 0);   /* a shape of no size: the walk would not move */
    CHECK(refused(trk_size));
    make(), put16(trk + extra[0] + 8 + 4, 5000);   /* more vertices than the record holds */
    CHECK(refused(trk_size));
    make(), trk[extra[0] + 8 + 8 + 24 + 7] = 4;   /* a polygon's vertex past them */
    CHECK(refused(trk_size));
    make(), trk[extra[1] + 8 + 3] = 2;   /* a shape the block does not have */
    CHECK(refused(trk_size));
    make(), put16(trk + extra[1] + 8, 0);
    CHECK(refused(trk_size));
    make(), put16(trk + extra[3] + 8 + 4, 300);   /* frames past the record */
    CHECK(refused(trk_size));
    make(), put32(trk + extra[2], 100000);   /* an extra block past the file */
    CHECK(refused(trk_size));
    make();
    CHECK(refused(trk_size - 1));
}

int main(void)
{
    test_reads_both_files();
    test_refusals();
    return TEST_REPORT();
}

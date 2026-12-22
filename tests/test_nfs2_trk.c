/* The ground of an NFS II track (core/formats/nfs2_trk.c): a .TRK made here (one superblock, two blocks) is read; only the finest polygons become quads,
 * a block's shared vertices are placed from the next block's reference point, and a file that is not one is refused. No NFS II data. */
#include "formats/nfs2_trk.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* a block: 2 shared and 3 own vertices (an odd number: the polygons follow with no padding), one low, one medium and two high polygons */
enum { SHARED = 2, OWN = 3, VERTICES = SHARED + OWN, POLYS = 4, VERTEX_AT = 88, POLY_AT = VERTEX_AT + 6 * VERTICES, BLOCK = POLY_AT + 8 * POLYS };
enum { REFS_AT = 0x20 + 4, SUPER_AT = REFS_AT + 2 * 12, BLOCKS_AT = 12 + 2 * 4, SIZE = SUPER_AT + BLOCKS_AT + 2 * BLOCK };

static void put_u16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }

static uint8_t *block_of(uint8_t *d, int k) { return d + SUPER_AT + BLOCKS_AT + k * BLOCK; }

static void put_vertex(uint8_t *block, int i, double x, double y, double z)
{
    uint8_t *v = block + VERTEX_AT + 6 * i;
    put_u16(v, (uint16_t)(int16_t)lround(x * 256)), put_u16(v + 2, (uint16_t)(int16_t)lround(y * 256)), put_u16(v + 4, (uint16_t)(int16_t)lround(z * 256));
}

static void put_poly(uint8_t *block, int i, unsigned texture, int a, int b, int c, int d)
{
    uint8_t *p = block + POLY_AT + 8 * i;
    put_u16(p, texture), put_u16(p + 2, 0xffff);
    p[4] = (uint8_t)a, p[5] = (uint8_t)b, p[6] = (uint8_t)c, p[7] = (uint8_t)d;
}

/* block 0's reference is (100, 10, 200), block 1's (500, 20, 600) */
static void track(uint8_t d[SIZE])
{
    memset(d, 0, SIZE);
    memcpy(d, "TRAC", 4);
    put_u32(d + 0x18, 1), put_u32(d + 0x1c, 2), put_u32(d + 0x20, SUPER_AT);
    static const int REF[2][3] = { { 100, 10, 200 }, { 500, 20, 600 } };
    for (int b = 0; b < 2; ++b)
        for (int k = 0; k < 3; ++k) put_u32(d + REFS_AT + 12 * b + 4 * k, (uint32_t)(REF[b][k] * 65536));
    uint8_t *super = d + SUPER_AT;
    put_u32(super, SIZE - SUPER_AT), put_u32(super + 4, 2);
    for (int b = 0; b < 2; ++b) {
        put_u32(super + 12 + 4 * b, BLOCKS_AT + b * BLOCK);
        uint8_t *block = block_of(d, b);
        put_u32(block, BLOCK), put_u32(block + 4, BLOCK);
        put_u16(block + 68, SHARED), put_u16(block + 74, OWN);
        put_u16(block + 76, 1), put_u16(block + 80, 1), put_u16(block + 84, 1), put_u16(block + 86, 1);
        for (int i = 0; i < VERTICES; ++i) put_vertex(block, i, i, -i / 4.0, 2 * i);
        put_poly(block, 0, 90, 0, 0, 0, 0);
        put_poly(block, 1, 91, 0, 0, 0, 0);
        put_poly(block, 2, 7, 0, 1, 3, 2);
        put_poly(block, 3, 8, 4, 3, 2, 1);
    }
}

static uint8_t data[SIZE];

static int at(const float c[3], double x, double y, double z) { return fabs(c[0] - x) < 0.01 && fabs(c[1] - y) < 0.01 && fabs(c[2] - z) < 0.01; }

static void check_reads(void)
{
    track(data);
    Nfs3Frd ground = {0};
    ExchangeError err = {0};
    CHECK(nfs2_trk_read(data, SIZE, &ground, &err));
    CHECK_EQ_INT(ground.quad_count, 4);   /* two high polygons in each block; the coarser copies are left out */
    if (ground.quad_count == 4) {
        const Nfs3Quad *q = &ground.quads[0];
        CHECK_EQ_INT(q->texture, 7);
        CHECK(at(q->corner[0], 500, 20, 600));        /* vertex 0, shared: from the next block */
        CHECK(at(q->corner[1], 501, 19.75, 602));     /* vertex 1, shared */
        CHECK(at(q->corner[2], 103, 9.25, 206));      /* vertex 3, the block's own */
        CHECK(at(q->corner[3], 102, 9.5, 204));
        CHECK_EQ_INT(ground.quads[1].texture, 8);
        CHECK(at(ground.quads[2].corner[0], 100, 10, 200));   /* the last block's next is the first */
    }
    nfs3_frd_free(&ground);
}

static void refused(const uint8_t *bytes, size_t size)
{
    Nfs3Frd ground = {0};
    ExchangeError err = {0};
    CHECK(!nfs2_trk_read(bytes, size, &ground, &err));
    CHECK(err.message[0] != '\0');
    CHECK(ground.quads == NULL && ground.quad_count == 0);
}

static void check_refusals(void)
{
    track(data), data[0] = 'C';
    refused(data, SIZE);
    track(data), put_u32(data + 0x18, 0xffffffffu);
    refused(data, SIZE);
    track(data), put_u32(data + 0x1c, 3);                       /* the superblocks hold two */
    refused(data, SIZE);
    track(data), put_u32(data + 0x20, SIZE - 4);
    refused(data, SIZE);
    track(data), put_u32(data + SUPER_AT + 12, 0xfffffff0u);
    refused(data, SIZE);
    track(data), put_u16(block_of(data, 1) + 86, 2000);         /* more polygons than the file holds */
    refused(data, SIZE);
    track(data), block_of(data, 0)[POLY_AT + 8 * 2 + 5] = VERTICES;   /* a corner past the vertices */
    refused(data, SIZE);
}

/* every cut and every byte flipped: no read past the end (run under ASan) */
static void check_damaged(void)
{
    track(data);
    for (size_t size = 0; size < SIZE; ++size) {
        uint8_t *cut = malloc(size ? size : 1);
        memcpy(cut, data, size);
        refused(cut, size);
        free(cut);
    }
    for (size_t i = 0; i < SIZE; ++i) {
        track(data), data[i] ^= 0xff;
        Nfs3Frd ground = {0};
        ExchangeError err = {0};
        nfs2_trk_read(data, SIZE, &ground, &err);
        nfs3_frd_free(&ground);
    }
}

int main(void)
{
    check_reads();
    check_refusals();
    check_damaged();
    return TEST_REPORT();
}

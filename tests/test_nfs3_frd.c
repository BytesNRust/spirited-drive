/* The scenery of an NFS III track (core/formats/nfs3_frd.c): a two-block .FRD made here is read, and its finest quads and textures come out; the coarse copies,
 * lane marks are walked over; its objects and surfaces come out too. Cut short or pointing outside itself, it is refused. No NFS III data. */
#include "formats/nfs3_frd.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

typedef struct { uint8_t data[16384]; size_t size; } File;

static void zeros(File *f, size_t n) { f->size += n; }
static void put_u8(File *f, unsigned v) { f->data[f->size++] = (uint8_t)v; }
static void put_u16(File *f, unsigned v) { put_u8(f, v & 0xff), put_u8(f, v >> 8); }
static void put_u32(File *f, uint32_t v) { put_u16(f, v & 0xffff), put_u16(f, v >> 16); }
static void put_float(File *f, float v) { uint32_t bits; memcpy(&bits, &v, 4); put_u32(f, bits); }

enum { BLOCKS = 2, VERTICES = 8 };

/* what the objects' polygons say: their last corner and texture, a block's own and a listed one */
static int lane_corner, lane_texture = 1;   /* block 0's lane mark's first corner and texture */
static int own_corner = 3, own_texture, listed_corner = 3, listed_texture;

/* block b's vertex k is at (100b + k, 10 + k, 20k) */
static void block_data(File *f, int b)
{
    zeros(f, 12 + 4 * 12);                  /* centre and bounding box */
    put_u32(f, VERTICES);
    zeros(f, 5 * 4);
    for (int k = 0; k < VERTICES; ++k) put_float(f, (float)(100 * b + k)), put_float(f, (float)(10 + k)), put_float(f, (float)(20 * k));
    for (int k = 0; k < VERTICES; ++k) {    /* each vertex's baked light, blue green red alpha: vertex 0 red only, the rest grey */
        const unsigned grey = k == 0 ? 0 : 100u + 10u * (unsigned)k;
        put_u8(f, grey), put_u8(f, grey), put_u8(f, k == 0 ? 100 : grey), put_u8(f, 255);
    }
    zeros(f, 0x12C * 4);
    const uint32_t counts[8] = {0, 2, 3, 1, 1, 1, 1, 1};    /* start, positions, polygons, road, xobj, polyobj, sound, light */
    for (int i = 0; i < 8; ++i) put_u32(f, counts[i]);
    zeros(f, 2 * 8);
    for (int i = 0; i < 3; ++i) put_u8(f, 0), put_u8(f, 0x41u + (unsigned)i), zeros(f, 6);    /* what each polygon of chunk 4 is made of */
    zeros(f, 1 * 12 + 20 + 20 + 16 + 16);
}

static void polygon(File *f, int v0, int v1, int v2, int v3, int texture, int texture_flags, int flags)
{
    put_u16(f, (unsigned)v0), put_u16(f, (unsigned)v1), put_u16(f, (unsigned)v2), put_u16(f, (unsigned)v3);
    put_u16(f, (unsigned)texture), put_u16(f, (unsigned)texture_flags), put_u8(f, (unsigned)flags), put_u8(f, 0);
}

static void chunk(File *f, int count, int texture)
{
    put_u32(f, (uint32_t)count);
    if (count == 0) return;
    put_u32(f, (uint32_t)count);
    for (int i = 0; i < count; ++i) polygon(f, i, i + 1, i + 2, i + 3, texture, 0x0102, 64);
}

/* `texture` is what block 1's quad in chunk 5 wears, `vertex` its first corner */
static void make(File *f, int texture, int vertex)
{
    memset(f, 0, sizeof *f);
    zeros(f, 28);
    put_u32(f, BLOCKS - 1);
    for (int b = 0; b < BLOCKS; ++b) block_data(f, b);
    for (int b = 0; b < BLOCKS; ++b) {
        for (int c = 0; c < 4; ++c) chunk(f, c == 2 ? 1 : 0, 0);        /* coarse */
        chunk(f, 2, 1);                                                /* chunk 4: finest */
        if (b == 1) put_u32(f, 1), put_u32(f, 1), polygon(f, vertex, 1, 2, 3, texture, 0, 0);
        else chunk(f, 0, 0);
        if (b == 0) put_u32(f, 1), put_u32(f, 1), polygon(f, lane_corner, 1, 2, 3, lane_texture, 0, 0);   /* lanes: block 0's wears a lane's picture */
        else chunk(f, 1, 0);
        for (int o = 0; o < 4; ++o) {
            if (b || o) { put_u32(f, 0); continue; }
            put_u32(f, 1), put_u32(f, 2);                               /* one polygon among two objects */
            put_u32(f, 7);
            put_u32(f, 1), put_u32(f, 1), polygon(f, 0, 1, 2, own_corner, own_texture, 0, 0);
        }
    }
    for (int list = 0; list < 4 * BLOCKS + 1; ++list) {
        if (list > 1) { put_u32(f, 0); continue; }
        put_u32(f, 1), put_u32(f, list == 0 ? 4 : 3), put_u32(f, 0), put_u32(f, 0);
        if (list == 0) put_float(f, 5), put_float(f, 6), put_float(f, 7), put_u32(f, 0);    /* a place and a number */
        else {                                                          /* two animation frames: a place 16.16 and a turn each */
            zeros(f, 9 * 2), put_u8(f, 3), put_u8(f, 0), put_u16(f, 2), put_u16(f, 1);
            put_u32(f, 3 * 65536), put_u32(f, 4 * 65536), put_u32(f, 5 * 65536), zeros(f, 8 + 20);
        }
        put_u32(f, 4);
        for (int k = 0; k < 4; ++k) put_float(f, (float)k), put_float(f, (float)(2 * k)), put_float(f, (float)(3 * k));
        zeros(f, 4 * 4);
        put_u32(f, 1), polygon(f, 0, 1, 2, listed_corner, listed_texture, 0, 0);
    }
    put_u32(f, 2);
    for (int i = 0; i < 2; ++i) {
        put_u16(f, 64), put_u16(f, 32), put_u32(f, 1);
        for (int k = 0; k < 8; ++k) put_float(f, (float)(k + i));
        put_u32(f, 0), put_u8(f, (unsigned)i), put_u16(f, (unsigned)(5 + i));
    }
}

static int refused(const File *f, size_t size)
{
    uint8_t *cut = malloc(size ? size : 1);    /* its own allocation: ASan sees a read past the end */
    memcpy(cut, f->data, size);
    Nfs3Frd frd;
    ExchangeError err = {0};
    const int ok = nfs3_frd_read(cut, size, &frd, &err);
    free(cut);
    const int empty = frd.quads == NULL && frd.marks == NULL && frd.textures == NULL && frd.objects == NULL;
    nfs3_frd_free(&frd);
    return !ok && empty && err.message[0] != '\0';
}

int main(void)
{
    static File f;
    make(&f, 0, 4);
    Nfs3Frd frd;
    ExchangeError err = {0};
    const int ok = nfs3_frd_read(f.data, f.size, &frd, &err);
    CHECK(ok);
    CHECK(frd.quad_count == 5);                 /* 2 finest a block, and one of chunk 5 */
    CHECK(frd.texture_count == 2);
    if (ok && frd.quad_count == 5 && frd.texture_count == 2) {
        const Nfs3Quad *q = &frd.quads[1];      /* block 0, second: corners 1..4 */
        CHECK(q->corner[0][0] == 1 && q->corner[0][1] == 11 && q->corner[0][2] == 20 && q->corner[3][0] == 4);
        CHECK(q->texture == 1 && q->texture_flags == 0x0102 && q->flags == 64);
        CHECK(frd.quads[2].corner[0][0] == 100 && frd.quads[4].corner[0][0] == 104);
        const Nfs3Texture *t = &frd.textures[1];
        CHECK(t->width == 64 && t->height == 32 && t->lane == 1 && t->bitmap == 6 && t->uv[0] == 1 && t->uv[7] == 8);
        CHECK(frd.textures[0].lane == 0 && frd.textures[0].bitmap == 5);
        /* how light each corner is (the eye's weighting of its baked colour) */
        CHECK(frd.quads[0].shade[0] == 30 && frd.quads[0].shade[1] == 110 && q->shade[3] == 140);
        CHECK(frd.quads[0].surface == 0x41 && q->surface == 0x42 && frd.quads[4].surface == 0);    /* chunk 5 says none */
        CHECK(frd.object_count == 3);
        /* the lane marks apart: chunk 6's quads with a lane's picture */
        CHECK(frd.mark_count == 1 && frd.marks[0].texture == 1 && frd.marks[0].corner[0][0] == 0 && frd.marks[0].corner[3][0] == 3);
    }
    if (ok && frd.object_count == 3) {
        /* a block's own: the corners are its vertices, said from the middle of their foot */
        const Nfs3Object *o = &frd.objects[0];
        CHECK(o->polygon_count == 1 && o->vertex_count == 4 && o->position[0] == 1.5 && o->position[1] == 10 && o->position[2] == 30);
        CHECK(o->vertex_count == 4 && o->vertices[0][0] == -1.5f && o->vertices[0][1] == 0 && o->vertices[0][2] == -30);
        CHECK(o->polygon_count == 1 && o->polygons[0].vertex[3] == 3 && o->polygons[0].texture == 0);
        /* after the blocks: a fixed one, and a moving one at its first frame */
        const Nfs3Object *fixed = &frd.objects[1], *moving = &frd.objects[2];
        CHECK(fixed->position[0] == 5 && fixed->position[1] == 6 && fixed->position[2] == 7);
        CHECK(fixed->vertex_count == 4 && fixed->vertices[1][0] == 1 && fixed->vertices[1][1] == 2 && fixed->vertices[1][2] == 3);
        CHECK(moving->position[0] == 3 && moving->position[1] == 4 && moving->position[2] == 5 && moving->polygon_count == 1);
    }
    nfs3_frd_free(&frd);

    size_t survived = 0;
    for (size_t size = 0; size < f.size; ++size) survived += !refused(&f, size);
    CHECK(survived == 0);
    /* a lane mark that points outside itself is left out: the track is read without it */
    int *const lane_said[] = { &lane_corner, &lane_texture };
    const int lane_was[] = { 0, 1 }, lane_wrong[] = { VERTICES, 2 };
    for (int i = 0; i < 2; ++i) {
        *lane_said[i] = lane_wrong[i];
        make(&f, 0, 4);
        const int read = nfs3_frd_read(f.data, f.size, &frd, &err);
        CHECK(read && frd.quad_count == 5 && frd.mark_count == 0);
        nfs3_frd_free(&frd);
        *lane_said[i] = lane_was[i];
    }
    make(&f, 2, 4);
    CHECK(refused(&f, f.size));                 /* a texture that is not there */
    make(&f, 0, VERTICES);
    CHECK(refused(&f, f.size));                 /* a corner that is not there */
    int *const said[] = { &own_corner, &listed_corner, &own_texture, &listed_texture };
    const int wrong[] = { VERTICES, 4, 2, 2 };
    for (int i = 0; i < 4; ++i) {
        const int right = *said[i];
        *said[i] = wrong[i];
        make(&f, 0, 4);
        CHECK(refused(&f, f.size));             /* an object pointing outside itself */
        *said[i] = right;
    }
    make(&f, 0, 4);
    f.data[28] = 0xff, f.data[29] = 0xff;
    CHECK(refused(&f, f.size));                 /* more blocks than a track has */
    return TEST_REPORT();
}

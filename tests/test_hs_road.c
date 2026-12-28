/* The virtual road of a High Stakes track (core/formats/hs_road.c): an .FRD's head made here is read; cut short, of another game or with numbers that are not
 * numbers, it is refused. No High Stakes data.
 * `--disc DIR [--median-fence | --median-pillar | --road-only | --no-pictures | --no-scenery | --no-lines | --no-solids | --no-sky]` writes a made-up disc's DIR/DATA/TRACKS/PARK/TR.FRD, TR0.QFS, SKY.QFS and TR.INI and DIR/DATA/GAMEART/SFX.FSH (both folders must exist): a circle, with a bank beside it unless
 * --road-only, for studio_hs_track.sh. */
#include "formats/hs_road.h"
#include "formats/hs_terrain.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RECORDS = 12, HEAD = 36, RECORD = 84, SIZE = HEAD + RECORDS * RECORD };

static uint8_t file[SIZE];

static void put_u32(size_t at, uint32_t v) { for (int i = 0; i < 4; ++i) file[at + i] = (uint8_t)(v >> (8 * i)); }
static void put_float(size_t at, float v) { uint32_t bits; memcpy(&bits, &v, 4); put_u32(at, bits); }

/* record i: at (i, 2i, 3i), going along z, right along -x... walls 10 + i and 20 + i metres out */
static void make(void)
{
    memset(file, 0, sizeof file);
    put_u32(0, 0xbeef0058u);
    put_u32(28, 1);              /* two blocks of 8 */
    put_u32(32, RECORDS);
    for (int i = 0; i < RECORDS; ++i) {
        const size_t at = HEAD + (size_t)i * RECORD;
        const float v[14] = { (float)i, (float)(2 * i), (float)(3 * i), 0, 1, 0, 0, 0, 1, 1, 0, 0, (float)(10 + i), (float)(20 + i) };
        for (int k = 0; k < 14; ++k) put_float(at + 4 * (size_t)k, v[k]);
    }
}

/* The land of make()'s road: two blocks, each a header of 1512 bytes and then its vertices, their colours, lists this reader does not know, and the
 * polygons of chunk 0 (a coarse one) and 16 (the finest); block 0 ends with polygons of something else. */
enum { BLOCK_HEAD = 1512, LAND_SIZE = SIZE + 2 * BLOCK_HEAD + 2048 };

static uint8_t land[LAND_SIZE];

/* what the disc has in 8 of its ~2800 blocks: a flag of the second byte, and a later chunk that is not polygons where its count says */
static int odd_flag, odd_chunk;

static uint8_t wall_flag;   /* the scenery wall's first flag byte */
static size_t land_u16(size_t at, uint16_t v) { land[at] = (uint8_t)v, land[at + 1] = (uint8_t)(v >> 8); return at + 2; }

static size_t land_polygon(size_t at, int first, uint16_t texture)
{
    for (int i = 0; i < 4; ++i) at = land_u16(at, (uint16_t)(first + i));
    at = land_u16(at, texture);
    return at + 3;
}

static size_t land_block(size_t at, int block)
{
    const float x = (float)(block * 8);
    const float corner[8][3] = { { x - 5, 1, 0 }, { x + 5, 1, 0 }, { x + 5, 2, 20 }, { x - 5, 2, 20 },
                                 { x - 50, 9, 0 }, { x + 50, 9, 0 }, { x + 50, 9, 20 }, { x - 50, 9, 20 } };
    const size_t head = SIZE + (size_t)block * BLOCK_HEAD;
    for (int k = 0; k < 4; ++k) land[head + 88 + k] = (uint8_t)(8u >> (8 * k));
    land[head + 0] = 1, land[head + 16] = 1;
    for (int i = 0; i < 8; ++i)
        for (int k = 0; k < 3; ++k) {
            uint32_t bits;
            memcpy(&bits, &corner[i][k], 4);
            for (int b = 0; b < 4; ++b) land[at + (size_t)(12 * i + 4 * k + b)] = (uint8_t)(bits >> (8 * b));
        }
    at += 8 * 12;
    for (int i = 0; i < 8; ++i, at += 4) {                                    /* each vertex's colour, B G R A: greys, and one that is not */
        memset(land + at, 10 * (i + 1), 3), land[at + 3] = 255;
        if (i == 1) land[at] = 200, land[at + 1] = 100, land[at + 2] = 50;
    }
    at += 40;                                   /* a run of zeros: not polygons, not vertices */
    memset(land + at, 0xfe, 14), at += 16;       /* the list before the polygons ends in zeros: two bytes early they read as polygons too */
    at = land_polygon(at, 4, 7);
    at = land_polygon(at, 0, 9);
    land[at - 3] = 0x30;                                                          /* this quad's picture is turned */
    if (odd_flag) land[at - 2] = 0x20;
    if (odd_chunk && block == 0) land[head + 24] = 1;
    if (!odd_chunk) {                                                           /* chunk 24: a lane line in block 0, something else flat in block 1 */
        at = land_polygon(at, 0, block == 0 ? 2053 : 97);
        land[head + 24] = 1;
    }
    static const uint16_t WALL[4] = { 0, 1, 5, 4 };                                 /* an upright polygon of the scenery's chunk */
    for (int i = 0; i < 4; ++i) at = land_u16(at, WALL[i]);
    at = land_u16(at, 3);
    land[at] = wall_flag, at += 3;
    land[head + 36] = 1;
    if (block == 1) at = land_polygon(at, 0, 2050), land[head + 36] = 2;            /* and a lane line laid among the scenery */
    if (block == 0) memset(land + at, 0xee, 39), at += 39;
    return at;
}

static void put_bytes(uint8_t *out, uint32_t v, int count) { for (int i = 0; i < count; ++i) out[i] = (uint8_t)(v >> (8 * i)); }

/* an object with vertices of its own: a record of 52 bytes (its type, place and counts, and where the disc's program held the three lists), then its vertices
 * from that place, their colours and its polygons. Returns the bytes written */
static size_t solid(uint8_t *out, const float *place, const float (*vertex)[3], int vertices, uint16_t texture)
{
    enum { MEMORY = 0x1000 };
    memset(out, 0, 52);
    put_bytes(out, 2, 4);
    for (int k = 0; k < 3; ++k) {
        uint32_t bits;
        memcpy(&bits, &place[k], 4);
        put_bytes(out + 12 + 4 * k, bits, 4);
    }
    put_bytes(out + 32, (uint32_t)vertices, 4), put_bytes(out + 36, MEMORY, 4), put_bytes(out + 40, MEMORY + 12u * (unsigned)vertices, 4);
    put_bytes(out + 44, 1, 4), put_bytes(out + 48, MEMORY + 16u * (unsigned)vertices, 4);
    uint8_t *at = out + 52;
    for (int i = 0; i < vertices; ++i, at += 12)
        for (int k = 0; k < 3; ++k) {
            uint32_t bits;
            memcpy(&bits, &vertex[i][k], 4);
            put_bytes(at + 4 * k, bits, 4);
        }
    memset(at, 0x7f, 4 * (size_t)vertices), at += 4 * vertices;
    memset(at, 0, 13);
    for (int i = 0; i < 4; ++i) put_bytes(at + 2 * i, (uint32_t)i, 2);
    put_bytes(at + 8, texture, 2);
    return (size_t)(at + 13 - out);
}

static size_t solids_at;     /* where make_land's object starts */

static size_t make_land(void)
{
    make();
    memset(land, 0, sizeof land);
    memcpy(land, file, SIZE);
    size_t at = SIZE + 2 * BLOCK_HEAD;
    for (int block = 0; block < 2; ++block) at = land_block(at, block);
    static const float PLACE[3] = { 4, 1, 6 }, TREE[4][3] = { { -3, 0, 0 }, { 3, 0, 0 }, { 3, 9, 0 }, { -3, 9, 0 } };
    solids_at = at;
    return at + solid(land + at, PLACE, TREE, 4, 11);
}

static void check_land(void)
{
    size_t size = make_land();
    Nfs3Frd frd;
    ExchangeError err = {{0}};
    CHECK(hs_terrain_read(land, size, &frd, &err));
    CHECK_EQ_INT(frd.quad_count, 2);
    if (frd.quad_count == 2) {
        CHECK(frd.quads[0].corner[0][0] == -5 && frd.quads[0].corner[2][1] == 2 && frd.quads[0].corner[2][2] == 20);
        CHECK(frd.quads[1].corner[0][0] == 3 && frd.quads[1].corner[1][0] == 13);
        CHECK(frd.quads[1].corner[3][0] == 3 && frd.quads[1].corner[3][2] == 20);
        CHECK_EQ_INT(frd.quads[1].texture, 9);
        CHECK_EQ_INT(frd.quads[1].texture_flags, 0x30);
        CHECK_EQ_INT(frd.quads[0].shade[0], 10);                                    /* the disc's baked light, as its brightness */
        CHECK_EQ_INT(frd.quads[0].shade[1], 96);
        CHECK_EQ_INT(frd.quads[1].shade[3], 40);
    }
    nfs3_frd_free(&frd);

    CHECK(hs_terrain_read(file, SIZE, &frd, &err) == 0 && frd.quad_count == 0 && frd.quads == NULL);   /* no headers */
    size = make_land(), land[SIZE + 88 + 2] = 0x40;                                                  /* vertices without end */
    CHECK(hs_terrain_read(land, size, &frd, &err) == 0 && frd.quads == NULL);
    size = make_land();                                                                              /* cut inside block 1 */
    CHECK(hs_terrain_read(land, solids_at - 200, &frd, &err) == 0 && frd.quads == NULL);
}

/* a flat polygon of chunk 24 whose texture is 2048..2057 is a lane line, "lin0".."lin9" of the disc's effects file; others are not */
static void check_lines(void)
{
    const size_t size = make_land();
    Nfs3Frd frd;
    ExchangeError err = {{0}};
    CHECK(hs_terrain_read(land, size, &frd, &err));
    CHECK_EQ_INT(frd.mark_count, 2);
    if (frd.mark_count == 2) {
        CHECK_EQ_INT(frd.marks[0].texture, 5);
        CHECK(frd.marks[0].corner[0][0] == -5 && frd.marks[0].corner[2][2] == 20);
        CHECK_EQ_INT(frd.marks[1].texture, 2);   /* the disc lays some lines among the scenery: they are lines all the same, and no object */
        CHECK(frd.marks[1].corner[0][0] == 3 && frd.marks[1].corner[2][2] == 20);
    }
    CHECK_EQ_INT(frd.object_count, 3);
    for (int i = 0; i < frd.object_count; ++i) CHECK_EQ_INT(frd.objects[i].polygon_count, 1);
    nfs3_frd_free(&frd);
}

/* a block's scenery polygons are objects of their own, one for each group sharing corners; a texture number says the picture and how it is turned on the
 * polygon. With no flag the disc's vertex order says it (signs' pictures are stored turned to match); with one, the upper edge is taken for its top: here
 * the third corner, the upper of the two that follow it along the top */
static void check_scenery(void)
{
    const size_t size = make_land();
    Nfs3Frd frd;
    ExchangeError err = {{0}};
    CHECK(hs_terrain_read(land, size, &frd, &err));
    CHECK_EQ_INT(frd.object_count, 3);
    if (frd.object_count == 3) {
        const Nfs3Object *o = &frd.objects[1];
        CHECK(o->polygon_count == 1 && o->vertex_count == 4);
        CHECK_EQ_INT(o->polygons[0].texture, 3 * 4);
        CHECK(o->position[0] == 8 && o->position[1] == 1 && o->position[2] == 0);
        CHECK(o->vertices[o->polygons[0].vertex[0]][0] == -5 && o->vertices[o->polygons[0].vertex[2]][0] == 50);
        CHECK(o->vertices[o->polygons[0].vertex[2]][1] == 8);
    }
    nfs3_frd_free(&frd);
    wall_flag = 12;
    const size_t flagged = make_land();
    wall_flag = 0;
    CHECK(hs_terrain_read(land, flagged, &frd, &err));
    CHECK_EQ_INT(frd.object_count, 3);
    if (frd.object_count == 3) CHECK_EQ_INT(frd.objects[1].polygons[0].texture, 3 * 4 + 2);
    nfs3_frd_free(&frd);
}

/* the objects with vertices of their own follow the blocks' own; one whose lists do not add up is not one */
static void check_solids(void)
{
    size_t size = make_land();
    Nfs3Frd frd;
    ExchangeError err = {{0}};
    CHECK(hs_terrain_read(land, size, &frd, &err));
    CHECK_EQ_INT(frd.object_count, 3);
    if (frd.object_count == 3) {
        const Nfs3Object *o = &frd.objects[2];
        CHECK(o->vertex_count == 4 && o->polygon_count == 1);
        CHECK(o->position[0] == 4 && o->position[1] == 1 && o->position[2] == 6);
        CHECK(o->vertices[2][0] == 3 && o->vertices[2][1] == 9);
        CHECK_EQ_INT(o->polygons[0].texture, 11 * 4 + 2);
    }
    nfs3_frd_free(&frd);
    size = make_land(), land[solids_at + 40] ^= 4;                                  /* colours that do not follow the vertices */
    CHECK(hs_terrain_read(land, size, &frd, &err));
    CHECK_EQ_INT(frd.object_count, 2);
    nfs3_frd_free(&frd);
    size = make_land();                                                             /* cut inside the object */
    CHECK(hs_terrain_read(land, size - 4, &frd, &err));
    CHECK_EQ_INT(frd.object_count, 2);
    nfs3_frd_free(&frd);
}

/* the finest polygons are read whatever the flag, and whatever follows them */
static void check_odd_blocks(void)
{
    for (int which = 0; which < 2; ++which) {
        odd_flag = which == 0, odd_chunk = which == 1;
        const size_t size = make_land();
        Nfs3Frd frd;
        ExchangeError err = {{0}};
        CHECK(hs_terrain_read(land, size, &frd, &err));
        CHECK_EQ_INT(frd.quad_count, 2);
        nfs3_frd_free(&frd);
    }
    odd_flag = odd_chunk = 0;
}

static int refused(size_t size)
{
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {{0}};
    const int ok = hs_road_read(file, size, &points, &count, &err);
    free(points);
    return !ok && err.message[0] != '\0';
}

/* a circle of 400 m, a record every 4.6 m or so, walls 12 m out; right = up x forward. With `hills`, each block has its land: the road's 24 m and, on the
 * outside, a bank rising 30 m; without, its headers say it has none */
/* TR0.QFS: an SHPI of three pictures, the polygons' textures 0..2 (their places; the names are something else), each 64 x 64 of one red under its own
 * palette; the land wears the second and third, as a disc's tracks wear many */
static int write_pictures(const char *dir)
{
    enum { COUNT = 3, SIDE = 64, FIRST = 16 + 8 * COUNT, PIC = 16 + SIDE * SIDE, EACH = PIC + 16 + 512, TOTAL = FIRST + COUNT * EACH };
    static uint8_t qfs[TOTAL];
    memcpy(qfs, "SHPI", 4), put_bytes(qfs + 4, TOTAL, 4), put_bytes(qfs + 8, COUNT, 4), memcpy(qfs + 12, "GIMX", 4);
    for (int i = 0; i < COUNT; ++i) {
        const int at = FIRST + i * EACH;
        char name[5];
        snprintf(name, sizeof name, "%04d", i + 1);
        memcpy(qfs + 16 + 8 * i, name, 4), put_bytes(qfs + 20 + 8 * i, (uint32_t)at, 4);
        qfs[at] = 0x7b, put_bytes(qfs + at + 1, PIC, 3), put_bytes(qfs + at + 4, SIDE, 2), put_bytes(qfs + at + 6, SIDE, 2);
        uint8_t *pal = qfs + at + PIC;
        pal[0] = 0x2d, put_bytes(pal + 4, 256, 2), put_bytes(pal + 6, 1, 2), put_bytes(pal + 16, 0xfc00, 2);
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/DATA/TRACKS/PARK/TR0.QFS", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 1;
    const int ok = fwrite(qfs, 1, sizeof qfs, f) == sizeof qfs;
    return fclose(f) == 0 && ok ? 0 : 1;
}

/* SFX.FSH: an SHPI of one lane line, "lin5": 16 x 16 of 32 bits, a white stripe down its middle */
static int write_lines(const char *dir)
{
    enum { SIDE = 16, FIRST = 24, TOTAL = FIRST + 16 + SIDE * SIDE * 4 };
    static uint8_t fsh[TOTAL];
    memcpy(fsh, "SHPI", 4), put_bytes(fsh + 4, TOTAL, 4), put_bytes(fsh + 8, 1, 4), memcpy(fsh + 12, "GIMX", 4);
    memcpy(fsh + 16, "lin5", 4), put_bytes(fsh + 20, FIRST, 4);
    fsh[FIRST] = 0x7d, put_bytes(fsh + FIRST + 1, TOTAL - FIRST, 3), put_bytes(fsh + FIRST + 4, SIDE, 2), put_bytes(fsh + FIRST + 6, SIDE, 2);
    for (int y = 0; y < SIDE; ++y)
        for (int x = 5; x < 11; ++x) put_bytes(fsh + FIRST + 16 + 4 * (y * SIDE + x), 0xffffffffu, 4);
    char path[1024];
    snprintf(path, sizeof path, "%s/DATA/GAMEART/SFX.FSH", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 1;
    const int ok = fwrite(fsh, 1, sizeof fsh, f) == sizeof fsh;
    return fclose(f) == 0 && ok ? 0 : 1;
}

/* SKY.QFS: the far land's eight pictures "HDC0".."HDC7", 64 x 64 of 32 bits, open above; and TR.INI's colours of the sky over them */
static int write_sky(const char *dir)
{
    enum { COUNT = 8, SIDE = 64, FIRST = 16 + 8 * COUNT, EACH = 16 + SIDE * SIDE * 4, TOTAL = FIRST + COUNT * EACH };
    static uint8_t qfs[TOTAL];
    memcpy(qfs, "SHPI", 4), put_bytes(qfs + 4, TOTAL, 4), put_bytes(qfs + 8, COUNT, 4), memcpy(qfs + 12, "GIMX", 4);
    for (int i = 0; i < COUNT; ++i) {
        const int at = FIRST + i * EACH;
        char name[5];
        snprintf(name, sizeof name, "HDC%d", i);
        memcpy(qfs + 16 + 8 * i, name, 4), put_bytes(qfs + 20 + 8 * i, (uint32_t)at, 4);
        qfs[at] = 0x7d, put_bytes(qfs + at + 1, EACH, 3), put_bytes(qfs + at + 4, SIDE, 2), put_bytes(qfs + at + 6, SIDE, 2);
        for (int p = SIDE * SIDE / 2; p < SIDE * SIDE; ++p) put_bytes(qfs + at + 16 + 4 * p, 0xff20c020u, 4);
    }
    static const char INI[] = "[strip]\r\nhrzSunColor=[200,40,200]\r\nhrzOppositeSunColor=[200,40,200]\r\nhrzSkyTopColor=[220,20,220]\r\n";
    static const struct { const char *name; const void *data; size_t size; } FILES[] = { { "SKY.QFS", qfs, TOTAL }, { "TR.INI", INI, sizeof INI - 1 } };
    for (int i = 0; i < 2; ++i) {
        char path[1024];
        snprintf(path, sizeof path, "%s/DATA/TRACKS/PARK/%s", dir, FILES[i].name);
        FILE *f = fopen(path, "wb");
        if (f == NULL) return 1;
        const int ok = fwrite(FILES[i].data, 1, FILES[i].size, f) == FILES[i].size;
        if (fclose(f) != 0 || !ok) return 1;
    }
    return 0;
}

static int write_disc(const char *dir, int hills, int pictures, int scenery, int lines, int solids, int fence, int pillar, int sky)
{
    enum { N = 544, BLOCKS = N / 8, V = 16, BLOCK = V * 16 + 4 * 13 };
    static uint8_t circle[HEAD + N * RECORD + BLOCKS * (BLOCK_HEAD + BLOCK) + 512];
    const double turn = 6.283185307179586;
    uint8_t *out = circle;
    memcpy(out, "\x58\x00\xef\xbe", 4);
    put_bytes(out + 28, BLOCKS - 1, 4), put_bytes(out + 32, N, 4);
    for (int i = 0; i < N; ++i) {
        const double t = turn * i / N, c = cos(t), s = sin(t);
        const float v[14] = { (float)(400 * c), 0, (float)(400 * s), 0, 1, 0, (float)-s, 0, (float)c, (float)c, 0, (float)s, 12, 12 };
        for (int k = 0; k < 14; ++k) {
            uint32_t bits;
            memcpy(&bits, &v[k], 4);
            put_bytes(out + HEAD + i * RECORD + 4 * k, bits, 4);
        }
    }
    size_t at = HEAD + N * RECORD + BLOCKS * BLOCK_HEAD;
    for (int b = 0; hills && b < BLOCKS; ++b) {
        uint8_t *head = out + HEAD + N * RECORD + b * BLOCK_HEAD;
        put_bytes(head + 88, V, 4), put_bytes(head + 16, 2, 4);
        static const double RADIUS[V] = { 388, 412, 413, 470, 388, 412, 413, 470, 425, 425, 425, 425, 399.6, 400.4, 400.4, 399.6 },
                            HEIGHT[V] = { 0, 0, 0, 30, 0, 0, 0, 30, 0, 0, 8, 8 }, ALONG[V] = { 0, 0, 0, 0, 1, 1, 1, 1, 0.25, 0.75, 0.75, 0.25, 0, 0, 1, 1 };
        for (int i = 0; i < V; ++i) {
            const double t = turn * (b + ALONG[i]) / BLOCKS;
            const float v[3] = { (float)(RADIUS[i] * cos(t)), (float)HEIGHT[i], (float)(RADIUS[i] * sin(t)) };
            for (int k = 0; k < 3; ++k) {
                uint32_t bits;
                memcpy(&bits, &v[k], 4);
                put_bytes(out + at + 12 * i + 4 * k, bits, 4);
            }
        }
        memset(out + at + V * 12, 0x7f, V * 4);
        static const int QUAD[2][4] = { { 0, 1, 5, 4 }, { 2, 3, 7, 6 } };
        for (int q = 0; q < 2; ++q)
            for (int k = 0; k < 4; ++k) put_bytes(out + at + V * 16 + 13 * q + 2 * k, (uint32_t)QUAD[q][k], 2);
        for (int q = 0; q < 2; ++q) put_bytes(out + at + V * 16 + 13 * q + 8, (uint32_t)q + 1, 2);
        uint8_t *next = out + at + V * 16 + 13 * 2;
        if (lines) {                                    /* a lane line down the middle */
            for (int k = 0; k < 4; ++k) put_bytes(next + 2 * k, (uint32_t)(12 + k), 2);
            put_bytes(next + 8, 2053, 2), put_bytes(head + 24, 1, 4);
            next += 13;
        }
        for (int k = 0; k < 4; ++k) put_bytes(next + 2 * k, (uint32_t)(8 + k), 2);   /* a board beside the road */
        if (scenery) put_bytes(head + 36, 1, 4);
        at += BLOCK;
    }
    if (solids) {                                      /* a board of its own beside the road */
        static const float PLACE[3] = { 418, 0, 30 }, BOARD[4][3] = { { 0, 0, -3 }, { 0, 0, 3 }, { 0, 6, 3 }, { 0, 6, -3 } };
        at += solid(out + at, PLACE, BOARD, 4, 1);
    }
    if (fence) {                                       /* a panel of a median's fence, 4 m from the middle of our road */
        static const float PLACE[3] = { 402.9f, 0, 30 }, PANEL[4][3] = { { 0, 0, -0.9f }, { 0, 0, 0.9f }, { 0, 1.5f, 0.9f }, { 0, 1.5f, -0.9f } };
        at += solid(out + at, PLACE, PANEL, 4, 1);
    }
    if (pillar) {                                      /* a pillar of a median: 3 m thick, 12 m tall, left of the middle of our road */
        static const float PLACE[3] = { 398.5f, 0, 30 }, FACE[4][3] = { { -1.5f, 0, 0 }, { 1.5f, 0, 0 }, { 1.5f, 12, 0 }, { -1.5f, 12, 0 } };
        at += solid(out + at, PLACE, FACE, 4, 1);
    }
    if (pictures && (write_pictures(dir) != 0 || write_lines(dir) != 0)) return 1;
    if (sky && write_sky(dir) != 0) return 1;
    char path[1024];
    snprintf(path, sizeof path, "%s/DATA/TRACKS/PARK/TR.FRD", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 1;
    const int ok = fwrite(circle, 1, at, f) == at;
    return fclose(f) == 0 && ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "--disc") == 0) {
        const char *without = argc > 3 ? argv[3] : "";
        const int hills = strcmp(without, "--road-only") != 0;
        return write_disc(argv[2], hills, hills && strcmp(without, "--no-pictures") != 0, strcmp(without, "--no-scenery") != 0, strcmp(without, "--no-lines") != 0,
                          strcmp(without, "--no-solids") != 0, strcmp(without, "--median-fence") == 0, strcmp(without, "--median-pillar") == 0,
                          strcmp(without, "--no-sky") != 0);
    }
    make();
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {{0}};
    CHECK(hs_road_read(file, sizeof file, &points, &count, &err));
    CHECK_EQ_INT(count, RECORDS);
    if (count == RECORDS) {
        const Nfs3RoadPoint *p = &points[5];
        CHECK(p->position[0] == 5 && p->position[1] == 10 && p->position[2] == 15);
        CHECK(p->forward[2] == 1 && p->right[0] == 1);
        CHECK(p->wall_left == 15 && p->wall_right == 25 && p->half == 0);
    }
    free(points);

    CHECK(refused(sizeof file - 1));
    CHECK(refused(20));
    make(), put_u32(0, 0x4c4c4f43u);          CHECK(refused(sizeof file));
    make(), put_u32(28, 7);                   CHECK(refused(sizeof file));   /* the blocks do not match the records */
    make(), put_u32(32, 3), put_u32(28, 0);   CHECK(refused(sizeof file));   /* too short a road */
    make(), put_u32(32, 0xffffffffu);         CHECK(refused(sizeof file));
    make(), put_float(HEAD + 4, NAN);         CHECK(refused(sizeof file));
    make(), put_float(HEAD + 48, INFINITY);   CHECK(refused(sizeof file));
    check_land();
    check_odd_blocks();
    check_scenery();
    check_lines();
    check_solids();
    return TEST_REPORT();
}

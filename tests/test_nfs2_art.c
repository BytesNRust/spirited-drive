/* The ground's pictures of an NFS II track (core/formats/nfs2_art.c): a .COL texture table and a .QFS made here are read, packed and not; an index past the
 * palette is see-through; what is not there is refused. No NFS II data. */
#include "formats/nfs2_art.h"
#include "formats/qfs.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void put_u16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }

/* "COLL", version 11, one block of `id` with two records of 10 bytes (numbers 7 and 1) */
enum { COL_SIZE = 16 + 4 + 8 + 20 };
static void col(uint8_t d[COL_SIZE], int id)
{
    memset(d, 0, COL_SIZE);
    memcpy(d, "COLL", 4);
    put_u32(d + 4, 11), put_u32(d + 8, COL_SIZE), put_u32(d + 12, 1), put_u32(d + 16, 4);
    put_u32(d + 20, 8 + 20);
    d[24] = (uint8_t)id;
    put_u16(d + 26, 2);
    put_u16(d + 28, 7), put_u16(d + 38, 1);
    d[31] = 5, d[41] = 3;   /* how each record's picture lies */
}

/* an SHPI as the disc's: its pictures, then "!pal" of 3 colours. A .COL's number is a picture's place in the file, not its name: a name can come twice, so
 * the names run behind the places from there on. Each picture is 2 x 2; place 1 has indices 0, 1, 2, 200, the others one colour */
enum { DIR = 16, PICTURES = 3, ENTRIES = PICTURES + 1, FIRST_PIC = DIR + ENTRIES * 8, PIC_BYTES = 16 + 4, PAL_BYTES = 16 + 9,
       PAL_AT = FIRST_PIC + PICTURES * PIC_BYTES, SHPI_SIZE = PAL_AT + PAL_BYTES };
static void shpi(uint8_t d[SHPI_SIZE])
{
    static const char NAMES[PICTURES][5] = { "0000", "0000", "0001" };
    static const uint8_t PIXELS[PICTURES][4] = { { 1, 1, 1, 1 }, { 0, 1, 2, 200 }, { 2, 2, 2, 2 } };
    memset(d, 0, SHPI_SIZE);
    memcpy(d, "SHPI", 4), put_u32(d + 4, SHPI_SIZE), put_u32(d + 8, ENTRIES), memcpy(d + 12, "GIMX", 4);
    for (int i = 0; i < PICTURES; ++i) {
        uint8_t *pic = d + FIRST_PIC + i * PIC_BYTES;
        memcpy(d + DIR + 8 * i, NAMES[i], 4), put_u32(d + DIR + 8 * i + 4, (uint32_t)(FIRST_PIC + i * PIC_BYTES));
        pic[0] = FSH_TYPE_BITMAP, pic[1] = PIC_BYTES, put_u16(pic + 4, 2), put_u16(pic + 6, 2);
        memcpy(pic + 16, PIXELS[i], 4);
    }
    memcpy(d + DIR + 8 * PICTURES, "!pal", 4), put_u32(d + DIR + 8 * PICTURES + 4, PAL_AT);
    d[PAL_AT] = FSH_TYPE_PALETTE_8BIT, d[PAL_AT + 1] = PAL_BYTES, put_u16(d + PAL_AT + 4, 3), put_u16(d + PAL_AT + 6, 1);
    static const uint8_t RGB[9] = { 255, 0, 0, 0, 255, 0, 10, 20, 30 };
    memcpy(d + PAL_AT + 16, RGB, sizeof RGB);
}

/* NFS III's: no palette, pictures taken by their place in the file whatever their name, of 16-bit pixels, the top bit for opaque, then 5 bits red, green, blue */
static void test_sixteen_bits(void)
{
    enum { AT = DIR + 8, SIZE = AT + 16 + 8 };
    uint8_t d[SIZE] = { 0 };
    memcpy(d, "SHPI", 4), put_u32(d + 4, SIZE), put_u32(d + 8, 1), memcpy(d + 12, "GIMX", 4);
    memcpy(d + DIR, "HOR1", 4), put_u32(d + DIR + 4, AT);
    d[AT] = 0x7e, d[AT + 1] = 24, put_u16(d + AT + 4, 2), put_u16(d + AT + 6, 2);
    put_u16(d + AT + 16, 0xfc00), put_u16(d + AT + 18, 0x83e0), put_u16(d + AT + 20, 0x801f), put_u16(d + AT + 22, 0x7fff);
    Nfs2Pictures p;
    ExchangeError err;
    uint32_t width = 0, height = 0;
    uint8_t *rgba = NULL;
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    CHECK(nfs2_picture_at(&p, 0, &width, &height, &rgba, &err));
    static const uint8_t WANT[16] = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 0, 0, 0, 0 };
    CHECK(width == 2 && height == 2 && rgba != NULL && memcmp(rgba, WANT, sizeof WANT) == 0);
    free(rgba);
    CHECK(!nfs2_picture_at(&p, 1, &width, &height, &rgba, &err) && rgba == NULL);
    nfs2_pictures_free(&p);
    put_u16(d + AT + 6, 3);    /* more rows than it holds */
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    CHECK(!nfs2_picture_at(&p, 0, &width, &height, &rgba, &err) && rgba == NULL);
    nfs2_pictures_free(&p);
}

/* where the polygon's four corners fall in the picture: as drawn, mirrored side to side, or turned a quarter either way */
static void test_turns(void)
{
    static const float AS_DRAWN[8] = { 0, 0, 1, 0, 1, 1, 0, 1 }, MIRRORED[8] = { 1, 0, 0, 0, 0, 1, 1, 1 };
    static const float QUARTER[8] = { 0, 0, 0, 1, 1, 1, 1, 0 }, BACK[8] = { 1, 1, 1, 0, 0, 0, 0, 1 };
    CHECK(memcmp(nfs2_turn_uv(5), AS_DRAWN, sizeof AS_DRAWN) == 0);
    CHECK(memcmp(nfs2_turn_uv(1), MIRRORED, sizeof MIRRORED) == 0);
    CHECK(memcmp(nfs2_turn_uv(3), QUARTER, sizeof QUARTER) == 0);
    CHECK(memcmp(nfs2_turn_uv(9), BACK, sizeof BACK) == 0);
    CHECK(memcmp(nfs2_turn_uv(0), AS_DRAWN, sizeof AS_DRAWN) == 0);
}

/* High Stakes': 8-bit pictures, each followed by its own palette of 256 16-bit colours (type 0x2d), the top bit for opaque */
static void test_own_palette(void)
{
    enum { AT = DIR + 8, PIC = 16 + 8, SIZE = AT + PIC + 16 + 512 };
    uint8_t d[SIZE] = { 0 };
    memcpy(d, "SHPI", 4), put_u32(d + 4, SIZE), put_u32(d + 8, 1), memcpy(d + 12, "GIMX", 4);
    memcpy(d + DIR, "0009", 4), put_u32(d + DIR + 4, AT);
    d[AT] = FSH_TYPE_BITMAP, d[AT + 1] = PIC, put_u16(d + AT + 4, 2), put_u16(d + AT + 6, 2);
    static const uint8_t PIXELS[4] = { 0, 1, 2, 255 };
    memcpy(d + AT + 16, PIXELS, 4);
    uint8_t *pal = d + AT + PIC;
    pal[0] = 0x2d, put_u16(pal + 4, 256), put_u16(pal + 6, 1);
    put_u16(pal + 16, 0xfc00), put_u16(pal + 18, 0x83e0), put_u16(pal + 20, 0x801f), put_u16(pal + 16 + 2 * 255, 0x7c1f);
    Nfs2Pictures p;
    ExchangeError err;
    uint32_t width = 0, height = 0;
    uint8_t *rgba = NULL;
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    CHECK(nfs2_picture_at(&p, 0, &width, &height, &rgba, &err));
    static const uint8_t WANT[16] = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 0, 0, 0, 0 };
    CHECK(width == 2 && height == 2 && rgba != NULL && memcmp(rgba, WANT, sizeof WANT) == 0);
    free(rgba);
    nfs2_pictures_free(&p);
    CHECK(nfs2_pictures_open(&p, d, sizeof d - 1, &err));    /* the palette cut short */
    CHECK(!nfs2_picture_at(&p, 0, &width, &height, &rgba, &err) && rgba == NULL);
    nfs2_pictures_free(&p);
    pal[0] = 0x2e;                                           /* not a palette */
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    CHECK(!nfs2_picture_at(&p, 0, &width, &height, &rgba, &err) && rgba == NULL);
    nfs2_pictures_free(&p);
}

/* High Stakes' too: a few pictures are 32-bit (type 0x7d), the bytes blue, green, red, alpha */
static void test_thirty_two_bits(void)
{
    enum { AT = DIR + 8, SIZE = AT + 16 + 8 };
    uint8_t d[SIZE] = { 0 };
    memcpy(d, "SHPI", 4), put_u32(d + 4, SIZE), put_u32(d + 8, 1), memcpy(d + 12, "GIMX", 4);
    memcpy(d + DIR, "0009", 4), put_u32(d + DIR + 4, AT);
    d[AT] = 0x7d, put_u16(d + AT + 4, 2), put_u16(d + AT + 6, 1);
    static const uint8_t PIXELS[8] = { 30, 20, 10, 255, 3, 2, 1, 0 };
    memcpy(d + AT + 16, PIXELS, sizeof PIXELS);
    Nfs2Pictures p;
    ExchangeError err;
    uint32_t width = 0, height = 0;
    uint8_t *rgba = NULL;
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    CHECK(nfs2_picture_at(&p, 0, &width, &height, &rgba, &err));
    static const uint8_t WANT[8] = { 10, 20, 30, 255, 0, 0, 0, 0 };
    CHECK(width == 2 && height == 1 && rgba != NULL && memcmp(rgba, WANT, sizeof WANT) == 0);
    free(rgba);
    nfs2_pictures_free(&p);
    CHECK(nfs2_pictures_open(&p, d, sizeof d - 1, &err));    /* cut short */
    CHECK(!nfs2_picture_at(&p, 0, &width, &height, &rgba, &err) && rgba == NULL);
    nfs2_pictures_free(&p);
}

/* High Stakes numbers its pictures past those of the mirrored track: a comment (type 0x6f) after the palette says "<mirrored>" */
static void test_mirrored_apart(void)
{
    enum { COUNT = 3, AT = 16 + 8 * COUNT, PIC = 16 + 8, PAL = 16 + 512, NOTE = 8 + 16, ONE = PIC + PAL + NOTE, SIZE = AT + COUNT * ONE };
    static uint8_t d[SIZE];
    static const char *const NOTES[COUNT] = { "<nonmirrored>", "<mirrored>", "<nonmirrored>" };
    memcpy(d, "SHPI", 4), put_u32(d + 4, SIZE), put_u32(d + 8, COUNT), memcpy(d + 12, "GIMX", 4);
    for (int i = 0; i < COUNT; ++i) {
        uint8_t *pic = d + AT + i * ONE, *pal = pic + PIC, *note = pal + PAL;
        memcpy(d + 16 + 8 * i, "0007", 4), put_u32(d + 16 + 8 * i + 4, AT + i * ONE);
        pic[0] = FSH_TYPE_BITMAP, pic[1] = PIC, put_u16(pic + 4, 2), put_u16(pic + 6, 2);
        pal[0] = 0x2d, pal[1] = PAL & 0xff, pal[2] = PAL >> 8, put_u16(pal + 4, 256), put_u16(pal + 6, 1);
        note[0] = 0x6f, memcpy(note + 8, NOTES[i], strlen(NOTES[i]));
    }
    Nfs2Pictures p;
    ExchangeError err;
    uint16_t places[4] = { 9, 9, 9, 9 };
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    hs_picture_places(&p, places, 4);
    CHECK(places[0] == 0 && places[1] == 2 && places[2] == UINT16_MAX && places[3] == UINT16_MAX);
    nfs2_pictures_free(&p);
    /* some tracks end the comment with a line break, not a zero */
    memcpy(d + AT + ONE + PIC + PAL + 8, "<mirrored>\r\n", 12);
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    hs_picture_places(&p, places, 4);
    CHECK(places[0] == 0 && places[1] == 2 && places[2] == UINT16_MAX);
    nfs2_pictures_free(&p);
    d[AT + PIC + 1] = 0xff, d[AT + PIC + 2] = 0xff, d[AT + PIC + 3] = 0xff;    /* a palette that says it ends past the file */
    CHECK(nfs2_pictures_open(&p, d, sizeof d, &err));
    hs_picture_places(&p, places, 2);
    CHECK(places[0] == 0 && places[1] == 2);
    nfs2_pictures_free(&p);
}

static void test_table(void)
{
    uint8_t d[COL_SIZE];
    ExchangeError err;
    uint16_t *numbers = NULL;
    uint8_t *turns = NULL;
    int count = 0;
    col(d, 2);
    CHECK(nfs2_col_textures(d, sizeof d, &numbers, &turns, &count, &err));
    CHECK(turns != NULL && turns[0] == 5 && turns[1] == 3);
    free(turns);
    CHECK(count == 2 && numbers != NULL && numbers[0] == 7 && numbers[1] == 1);
    free(numbers);
    CHECK(!nfs2_col_textures(d, sizeof d - 1, &numbers, &turns, &count, &err) && numbers == NULL);   /* the records cut short */
    col(d, 15);
    CHECK(!nfs2_col_textures(d, sizeof d, &numbers, &turns, &count, &err) && numbers == NULL);       /* no table */
}

static void check_picture(const uint8_t *data, size_t size)
{
    Nfs2Pictures p;
    ExchangeError err;
    uint32_t width = 0, height = 0;
    uint8_t *rgba = NULL;
    CHECK(nfs2_pictures_open(&p, data, size, &err));
    CHECK(nfs2_picture(&p, 1, &width, &height, &rgba, &err));
    static const uint8_t WANT[16] = { 255, 0, 0, 255, 0, 255, 0, 255, 10, 20, 30, 255, 0, 0, 0, 0 };
    CHECK(width == 2 && height == 2 && rgba != NULL && memcmp(rgba, WANT, sizeof WANT) == 0);
    free(rgba);
    CHECK(!nfs2_picture(&p, PICTURES, &width, &height, &rgba, &err) && rgba == NULL);   /* the palette is no picture */
    CHECK(!nfs2_picture(&p, ENTRIES, &width, &height, &rgba, &err) && rgba == NULL);
    nfs2_pictures_free(&p);
}

static void test_pictures(void)
{
    uint8_t d[SHPI_SIZE], packed[SHPI_SIZE * 2 + 64];
    size_t n = 0;
    shpi(d);
    check_picture(d, sizeof d);
    CHECK(qfs_compress(d, sizeof d, packed, sizeof packed, &n) == QFS_OK);
    check_picture(packed, n);
    Nfs2Pictures p;
    ExchangeError err;
    CHECK(!nfs2_pictures_open(&p, d, 8, &err));
}

int main(void)
{
    test_table();
    test_turns();
    test_pictures();
    test_sixteen_bits();
    test_own_palette();
    test_thirty_two_bits();
    test_mirrored_apart();
    return TEST_REPORT();
}

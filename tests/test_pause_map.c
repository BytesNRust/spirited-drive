/* The pause menu's map of an added track (pause_map.c): its points from the TRI's road, and its picture as a shape bank */
#include "tests/test.h"
#include "tests/fake_tri.h"

#include "formats/shape_bank.h"
#include "formats/shpi_build.h"
#include "game/frontend/pause_map.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SEGMENTS = 64, NODE_OFFSET = 0x98C, NODE_SIZE = 36, BLACK = 1, RED = 3, WHITE = 4 };

static uint8_t *file;
static size_t file_size;

static void put_node(uint32_t i, int32_t x, int32_t z)
{
    fake_tri_u32(file + NODE_OFFSET + NODE_SIZE * i + 8, (uint32_t)x);
    fake_tri_u32(file + NODE_OFFSET + NODE_SIZE * i + 16, (uint32_t)z);
}

/* a ring twice as wide (east) as tall (north): node 0 east, a quarter on north */
static int ring_tri(const char *path, int circuit, Tri *tri)
{
    if (!fake_tri_write(path, SEGMENTS)) return 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    fseek(f, 0, SEEK_END);
    file_size = (size_t)ftell(f);
    rewind(f);
    file = realloc(file, file_size);
    const int read = file != NULL && fread(file, 1, file_size, f) == file_size;
    fclose(f);
    if (!read) return 0;
    fake_tri_i16(file + 4, circuit ? SEGMENTS : 0);
    for (uint32_t i = 0; i <= SEGMENTS * 4; i++) {
        const double a = 2 * 3.14159265358979 * i / (SEGMENTS * 4);
        put_node(i, (int32_t)(cos(a) * 2000 * 65536), (int32_t)(sin(a) * 1000 * 65536));
    }
    return tri_open(tri, file, file_size) == TRI_OK;
}

static int screen_x(const PauseMap *m, int i) { return m->points[i][0]; }
static int screen_y(const PauseMap *m, int i) { return -m->points[i][1]; }

static void layout_fits_the_box(const Tri *tri)
{
    static PauseMap m, mirrored;
    CHECK(pause_map_layout(&m, tri, 0));
    CHECK_EQ_INT(m.map.count, SEGMENTS);
    CHECK_EQ_INT(m.map.divisor, 1);
    CHECK(m.map.points == (const int16_t (*)[2])m.points);
    for (int i = 0; i < m.map.count; i++) {
        CHECK(screen_x(&m, i) > PAUSE_MAP_X && screen_x(&m, i) < PAUSE_MAP_X + PAUSE_MAP_W);
        CHECK(screen_y(&m, i) > PAUSE_MAP_Y && screen_y(&m, i) < PAUSE_MAP_Y + PAUSE_MAP_H);
    }
    const int east = 0, north = SEGMENTS / 4, west = SEGMENTS / 2, south = SEGMENTS * 3 / 4;
    CHECK(screen_x(&m, east) > screen_x(&m, west));
    CHECK(screen_y(&m, north) < screen_y(&m, south));
    /* the shape is kept: twice as wide as tall */
    const int width = screen_x(&m, east) - screen_x(&m, west), height = screen_y(&m, south) - screen_y(&m, north);
    CHECK(width >= 2 * height - 3 && width <= 2 * height + 3);
    /* centred */
    CHECK(abs((screen_x(&m, east) + screen_x(&m, west)) / 2 - (PAUSE_MAP_X + PAUSE_MAP_W / 2)) <= 1);
    CHECK(abs((screen_y(&m, north) + screen_y(&m, south)) / 2 - (PAUSE_MAP_Y + PAUSE_MAP_H / 2)) <= 1);
    CHECK(pause_map_layout(&mirrored, tri, 1));
    CHECK(screen_x(&mirrored, east) < screen_x(&mirrored, west));
    CHECK_EQ_INT(screen_y(&mirrored, north), screen_y(&m, north));
}

static uint8_t *art_bank(size_t *size)
{
    static uint8_t pal[SHPI_PALETTE_BYTES];
    static const uint8_t colours[][3] = { { 255, 0, 255 }, { 0, 0, 0 }, { 24, 40, 40 }, { 230, 0, 0 }, { 255, 255, 255 } };
    for (size_t i = 0; i < sizeof colours / sizeof colours[0]; i++) memcpy(pal + 3 * i, colours[i], 3);
    ShpiDescEntry e = { 0 };
    memcpy(e.name, "!pal", 4);
    e.type = 0x24, e.width = 256, e.height = 3, e.data = pal, e.block_size = SHPI_BLOCK_AUTO;
    uint8_t *bank = NULL;
    ExchangeError err;
    return shpi_build(&e, 1, &bank, size, &err) ? bank : NULL;
}

static int16_t s16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }

static void bank_is_the_maps_picture(const Tri *tri, int circuit)
{
    static PauseMap m;
    CHECK(pause_map_layout(&m, tri, 0));
    size_t art_size = 0, size = 0;
    uint8_t *art = art_bank(&art_size), *bank = NULL;
    CHECK(art != NULL);
    CHECK(pause_map_bank(&m, circuit, art, art_size, &bank, &size));
    if (bank == NULL) { free(art); return; }
    CHECK(shape_bank_valid(bank, size));
    const uint8_t *shape = shape_bank_find(bank, (const uint8_t *)"0000");
    CHECK(shape != NULL);
    if (shape != NULL) {
        CHECK_EQ_INT(s16(shape + 4), PAUSE_MAP_W);
        CHECK_EQ_INT(s16(shape + 6), PAUSE_MAP_H);
        CHECK_EQ_INT(s16(shape + 0xc), PAUSE_MAP_X);
        CHECK_EQ_INT(s16(shape + 0xe), PAUSE_MAP_Y);
        const uint8_t *pixels = shape + 16;
        /* the road under a point between the dots; the border; the start's dot */
        const int i = m.map.count / 3;
        CHECK_EQ_INT(pixels[(screen_y(&m, i) - PAUSE_MAP_Y) * PAUSE_MAP_W + screen_x(&m, i) - PAUSE_MAP_X], RED);
        CHECK_EQ_INT(pixels[0], BLACK);
        CHECK_EQ_INT(pixels[(screen_y(&m, 0) - PAUSE_MAP_Y) * PAUSE_MAP_W + screen_x(&m, 0) - PAUSE_MAP_X], WHITE);
    }
    free(bank), free(art);
}

static void no_palette_no_picture(const Tri *tri)
{
    static PauseMap m;
    CHECK(pause_map_layout(&m, tri, 0));
    uint8_t *bank = NULL;
    size_t size = 0;
    CHECK(!pause_map_bank(&m, 1, NULL, 0, &bank, &size));
}

int main(void)
{
    Tri circuit, stage;
    CHECK(ring_tri("pause_map_circuit.tri", 1, &circuit));
    layout_fits_the_box(&circuit);
    bank_is_the_maps_picture(&circuit, 1);
    no_palette_no_picture(&circuit);
    CHECK(ring_tri("pause_map_stage.tri", 0, &stage));
    bank_is_the_maps_picture(&stage, 0);
    remove("pause_map_circuit.tri");
    remove("pause_map_stage.tri");
    free(file);
    return TEST_REPORT();
}

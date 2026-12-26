/* A car's palettes in its CFM's bank (car_model.h): a mod's car (fuzz/car_model.c) whose '!PAL' pointed outside its bank made the load
 * write 768 colours there; a palette is taken only when its colours and the area the tint reads are inside the bank */
#include "tests/test.h"

#include "game/race/car_model.h"
#include "game/race/race_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER = 16, DIR = 8, ENTRY = 16, PALETTE = 768 };

static uint8_t bank[HEADER + 2 * DIR + 2 * (ENTRY + PALETTE)];

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

/* '!PAL' and '!xxx', 256 x 3 palettes, at their offsets */
static size_t build(uint32_t pal_at, uint32_t own_at)
{
    memset(bank, 0, sizeof bank);
    memcpy(bank, "SHPI", 4), put32(bank + 4, sizeof bank), put32(bank + 8, 2), memcpy(bank + 12, "LN32", 4);
    memcpy(bank + HEADER, "!PAL", 4), put32(bank + HEADER + 4, pal_at);
    memcpy(bank + HEADER + DIR, "!xxx", 4), put32(bank + HEADER + DIR + 4, own_at);
    for (uint32_t at = HEADER + 2 * DIR; at + ENTRY <= sizeof bank; at += ENTRY + PALETTE)
        bank[at] = 0x24, put16(bank + at + 4, 256), put16(bank + at + 6, 3);
    return sizeof bank;
}

static const uint8_t PAL[4] = { '!', 'P', 'A', 'L' }, OWN[4] = { '!', 'x', 'x', 'x' };

/* A CD car's file as the race loads it, then with one shape of its high bank pointing outside the bank: refused */
static CarLoadResult load(const uint8_t *file, size_t size)
{
    static RaceState race;
    static Car car;
    static RacePalette pal;
    static CarLoad m;
    memset(&race, 0, sizeof race), memset(&car, 0, sizeof car), memset(&pal, 0, sizeof pal), memset(&m, 0, sizeof m);
    race.player = 0, race.models[0] = 200, race.cars[0] = &car;   /* 200: the player's set */
    uint8_t *copy = malloc(size);   /* the load changes its palettes in place */
    if (copy == NULL) return CAR_LOAD_FILE;
    memcpy(copy, file, size);
    const CarLoadResult r = car_load_setup(&car, &race, &pal, NULL, &m, copy, size, NULL);
    car_load_free(&m);
    free(copy);
    return r;
}

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void test_load_refuses_a_damaged_bank(void)
{
    const char *root = getenv("TNFS_DATA");
    char path[600];
    snprintf(path, sizeof path, "%s/SIMDATA/CARFAMS/ANSX.CFM", root != NULL ? root : TNFS_SOURCE_DIR "/original");
    static uint8_t file[4 << 20];
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "test_car_bank_shape: no %s, the real car skipped\n", path);
        return;
    }
    const size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    CHECK_EQ_INT(load(file, size), CAR_LOAD_OK);
    uint8_t *shpi = file + get32(file + 8 + 4 * 1);   /* child 1: the high bank */
    const uint32_t count = get32(shpi + 8);
    uint32_t i = 0;
    while (i < count && shpi[HEADER + DIR * i] == '!') i++;
    CHECK(i < count);
    put32(shpi + HEADER + DIR * i + 4, 0x7ffffff0);
    CHECK(load(file, size) != CAR_LOAD_OK);
}

int main(void)
{
    test_load_refuses_a_damaged_bank();
    const uint32_t first = HEADER + 2 * DIR, second = first + ENTRY + PALETTE;
    Fsh fsh;
    CHECK_EQ_INT(fsh_open(&fsh, bank, build(first, second)), FSH_OK);
    CHECK(car_model_bank_shape(&fsh, PAL) == bank + first);   /* in the bank: as before */
    CHECK(car_model_bank_shape(&fsh, OWN) == bank + second);

    CHECK_EQ_INT(fsh_open(&fsh, bank, build(first, 0x7ffffff0)), FSH_OK);   /* far past the bank */
    CHECK(car_model_bank_shape(&fsh, OWN) == NULL);
    const uint32_t late = second + ENTRY + 100;   /* a 0x24 palette whose 768 colours run past the end */
    CHECK_EQ_INT(fsh_open(&fsh, bank, build(first, late)), FSH_OK);
    bank[late] = 0x24, put16(bank + late + 4, 16), put16(bank + late + 6, 3);
    CHECK(car_model_bank_shape(&fsh, OWN) == NULL);
    CHECK_EQ_INT(fsh_open(&fsh, bank, build(first, second)), FSH_OK);
    put16(bank + second + 6, 40);   /* 256 x 40: the tint would read 10240 bytes of 768 */
    CHECK(car_model_bank_shape(&fsh, OWN) == NULL);
    CHECK(car_model_bank_shape(&fsh, PAL) == bank + first);

    /* the CD's own colours: a 256 x 1 bitmap of 256 bytes that ends the bank (WARRIOR.CFM's) */
    const size_t own_end = second + ENTRY + 256;
    build(first, second);
    bank[second] = 0x7B, put16(bank + second + 4, 256), put16(bank + second + 6, 1);
    CHECK_EQ_INT(fsh_open(&fsh, bank, own_end), FSH_OK);
    CHECK(car_model_bank_shape(&fsh, OWN) == bank + second);
    CHECK_EQ_INT(fsh_open(&fsh, bank, second + ENTRY + 60), FSH_OK);   /* fewer than the 0x17 colours the race reads */
    put16(bank + second + 4, 60);
    CHECK(car_model_bank_shape(&fsh, OWN) == NULL);
    return TEST_REPORT();
}

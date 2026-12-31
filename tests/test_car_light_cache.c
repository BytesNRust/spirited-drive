/* port: a car's lit table is drawn when the frame is flushed (light_cache.h): the tables of the cars after it, or a palette entry written by
 * one of their draws, must leave its bytes alone, or that car is drawn black. */
#include "game/race/light_cache.h"
#include "game/race/light_tint.h"
#include "game/sys/palette.h"
#include "test.h"

#include <string.h>

static LightCache cache;
static uint8_t rows[256];

static uint8_t *table_of(const uint8_t palette[768], int ratio, int *make)
{
    const int key[LIGHT_CACHE_KEY] = { ratio };
    return light_cache_table(&cache, palette, key, make, rows);
}

static const float DARKER[3] = { 0.5f, 0.5f, 0.6f };
static const uint8_t TONE[3] = { 200, 120, 40 };

static void fill(const uint8_t palette[768], uint8_t table[256], const uint8_t which[256])
{
    light_tint_lit_table_rows(palette, DARKER, 0, NULL, which, table);
    light_tint_car_tone_table_rows(palette, table, TONE, 50, which, table);
}

/* port (performance): a write to an entry the searches cannot pick (a brake lamp lit) moves only that row of every table: the others are not searched again, and the lamp out again finds the
 * table already made. The tables handed out before keep their bytes. */
static void test_lamp_write_patches(void)
{
    uint8_t palette[768], usable[256];
    for (int i = 0; i < 256; i++) palette[3 * i] = (uint8_t)i, palette[3 * i + 1] = (uint8_t)(255 - i), palette[3 * i + 2] = (uint8_t)(i * 7), usable[i] = 1;
    usable[90] = 0;
    palette_usable_set(usable);
    memset(&cache, 0, sizeof cache);
    int make;
    uint8_t *const off = table_of(palette, 1, &make);
    CHECK_EQ_INT(make, 1);
    fill(palette, off, NULL);
    uint8_t off_bytes[256];
    memcpy(off_bytes, off, 256);

    uint8_t lit[768];
    memcpy(lit, palette, sizeof lit);
    lit[3 * 90] = 255, lit[3 * 90 + 1] = 10, lit[3 * 90 + 2] = 10;
    uint8_t *const on = table_of(lit, 1, &make);
    CHECK_EQ_INT(make, 2);
    CHECK(on != off);
    for (int i = 0; i < 256; i++) CHECK_EQ_INT(rows[i], i == 90);
    CHECK_MEM(on, off_bytes, 256);   /* a copy, for the caller to refill those rows of */
    fill(lit, on, rows);
    uint8_t whole[256];
    fill(lit, whole, NULL);
    CHECK_MEM(on, whole, 256);
    CHECK_MEM(off, off_bytes, 256);

    CHECK(table_of(palette, 1, &make) == off);   /* the lamp out again */
    CHECK_EQ_INT(make, 0);
    CHECK(table_of(lit, 1, &make) == on);
    CHECK_EQ_INT(make, 0);

    usable[5] = 0;   /* what the searches may pick changed: every row may pick another */
    palette_usable_set(usable);
    table_of(palette, 1, &make);
    CHECK_EQ_INT(make, 1);
}

int main(void)
{
    uint8_t palette[768] = { 0 };
    int make;
    uint8_t *const first = table_of(palette, 1, &make);
    CHECK_EQ_INT(make, 1);
    memset(first, 7, 256);   /* the caller fills it; the car's polygons hold the pointer */
    CHECK(table_of(palette, 1, &make) == first);
    CHECK_EQ_INT(make, 0);

    palette[3 * 62] = 1;   /* the next car's draw writes its own entry */
    uint8_t *const second = table_of(palette, 1, &make);
    CHECK_EQ_INT(make, 1);   /* made again, from the palette as it is now */
    CHECK(second != first);
    CHECK_EQ_INT(first[62], 7);

    for (int car = 2; car < 32; car++) {   /* a tunnel: every car at its own ratio */
        uint8_t *const table = table_of(palette, car, &make);
        CHECK(table != first);
        memset(table, car, 256);
    }
    CHECK_EQ_INT(first[62], 7);
    test_lamp_write_patches();
    return TEST_REPORT();
}

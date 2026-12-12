/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The halo colour maps of the cars' lamps (flare_map.h): the same entries as a search per entry, made once per colour, again when the palette or the usable set changes */
#include "tests/test.h"

#include "game/sys/palette.h"
#include "game/viewer/flare_map.h"

#include <stdint.h>
#include <string.h>

static uint8_t pal[768], usable[256];

static void fill(unsigned seed)
{
    for (int i = 0; i < 768; i++) pal[i] = (uint8_t)((i * 37u + seed * 11u) ^ (i >> 3));
    for (int i = 0; i < 256; i++) usable[i] = i % 7 != 0;
}

/* the map a search for every entry gives: what the halo was made of before the cache */
static void expect(int skip, const int add[3])
{
    uint8_t got[256];
    flare_map_get(pal, usable, skip, add, got);
    int wrong = 0;
    for (int d = 0; d < 256; d++) {
        int rgb[3];
        for (int k = 0; k < 3; k++) rgb[k] = pal[3 * d + k] + add[k] > 255 ? 255 : pal[3 * d + k] + add[k];
        const uint8_t want = d == skip || !usable[d] ? (uint8_t)d : (uint8_t)palette_nearest(pal, usable, rgb[0], rgb[1], rgb[2]);
        wrong += got[d] != want;
    }
    CHECK_EQ_INT(wrong, 0);
}

static void test_made_once(void)
{
    fill(1);
    const int a[3] = { 90, 60, 10 }, b[3] = { 40, 0, 0 };
    const unsigned before = flare_map_built();
    expect(77, a);
    expect(77, a);
    CHECK_EQ_INT(flare_map_built() - before, 1);
    expect(77, b);   /* another colour */
    expect(78, a);   /* another lamp entry left alone */
    CHECK_EQ_INT(flare_map_built() - before, 3);
    expect(77, a);
    CHECK_EQ_INT(flare_map_built() - before, 3);
}

static void test_palette_and_usable_changes(void)
{
    fill(2);
    const int a[3] = { 120, 20, 5 };
    expect(77, a);
    const unsigned before = flare_map_built();
    pal[3 * 5] ^= 0x55;   /* a flash, a fade: one entry moved */
    expect(77, a);
    CHECK_EQ_INT(flare_map_built() - before, 1);
    usable[9] = 0;
    expect(77, a);
    CHECK_EQ_INT(flare_map_built() - before, 2);
}

static void test_more_colours_than_slots(void)
{
    fill(3);
    for (int round = 0; round < 2; round++)
        for (int i = 0; i < 3 * FLARE_MAP_SLOTS; i++) {
            const int add[3] = { i % 256, (i * 3) % 256, 7 };
            expect(77, add);
        }
}

int main(void)
{
    test_made_once();
    test_palette_and_usable_changes();
    test_more_colours_than_slots();
    return TEST_REPORT();
}

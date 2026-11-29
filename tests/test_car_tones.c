/* The Model window's shine tones (raster/car_tones.h): a car file's own palette gets a few free entries (unused ones, and near duplicates merged)
 * and the paint's lift tones in them, so the envmap's levels have more than one pale colour to take. No game data. */
#include "raster/car_envmap.h"
#include "raster/car_shine.h"
#include "raster/car_tones.h"
#include "test.h"

#include <stdint.h>
#include <string.h>

enum { PAINT = 10, PAINT_LIGHT = 11, LAMP = 12, KEPT = 40, UNUSED_A = 60, UNUSED_B = 61 };

static uint8_t expand(int six) { return (uint8_t)(six << 2 | six >> 4); }

static void set(uint8_t pal[768], int e, int r, int g, int b) { pal[3 * e] = expand(r), pal[3 * e + 1] = expand(g), pal[3 * e + 2] = expand(b); }

/* A palette as full as a car's own: two blues for the paint, the rest greys in near pairs, every entry used but two */
static void full_palette(uint8_t pal[768], uint32_t uses[256], uint8_t keep[256])
{
    for (int e = 0; e < 256; e++) {
        const int grey = e / 4 % 64;
        set(pal, e, grey, grey, (grey + e % 2) % 64);
        uses[e] = 5 + (uint32_t)e % 3;
        keep[e] = 0;
    }
    set(pal, PAINT, 7, 13, 25), uses[PAINT] = 4000;
    set(pal, PAINT_LIGHT, 9, 17, 32), uses[PAINT_LIGHT] = 2000;
    uses[UNUSED_A] = uses[UNUSED_B] = 0;
    keep[KEPT] = 1;
}

/* the distinct colours the paint's entry takes over the levels above the neutral one that a flat panel reaches */
static int highlight_colours(const uint8_t pal[768], int entry)
{
    uint8_t usable[256], emissive[256] = { 0 }, paint[CAR_SHINE_LEVELS][256], glass[CAR_SHINE_LEVELS][256];
    memset(usable, 1, sizeof usable);
    usable[255] = 0;
    car_shine_tables(pal, usable, emissive, paint, glass);
    int n = 0;
    uint8_t seen[CAR_SHINE_LEVELS][3];
    for (int l = CAR_SHINE_NEUTRAL + 1; l <= 11; l++) {
        const uint8_t *c = pal + 3 * paint[l][entry];
        int found = 0;
        for (int k = 0; k < n; k++) found |= memcmp(seen[k], c, 3) == 0;
        if (!found) memcpy(seen[n++], c, 3);
    }
    return n;
}

static int channel_gap(const uint8_t *a, const uint8_t *b)
{
    int most = 0;
    for (int k = 0; k < 3; k++) {
        const int d = a[k] > b[k] ? a[k] - b[k] : b[k] - a[k];
        if (d > most) most = d;
    }
    return most;
}

static void test_a_full_palette_gets_tones(void)
{
    uint8_t pal[768], keep[256];
    uint32_t uses[256];
    full_palette(pal, uses, keep);
    const int before = highlight_colours(pal, PAINT);
    CarTones t;
    car_tones_make(pal, uses, uses, keep, &t);
    CHECK(t.tones >= 3);
    CHECK(highlight_colours(t.palette, PAINT) >= before + 2);
    CHECK_EQ_INT(t.remap[PAINT], PAINT);
    CHECK_EQ_INT(t.remap[PAINT_LIGHT], PAINT_LIGHT);
    int changed = 0;
    for (int e = 0; e < 256; e++) {
        if (uses[e] == 0) continue;
        CHECK(channel_gap(pal + 3 * e, t.palette + 3 * t.remap[e]) <= CAR_TONES_MERGE_GAP);   /* a texel's colour moves a step or two at most */
        changed += t.remap[e] != e;
    }
    CHECK_EQ_INT(changed, t.merged);
    CHECK(t.merged <= CAR_TONES_ENTRIES);
}

static void test_the_kept_entries_stay(void)
{
    uint8_t pal[768], keep[256];
    uint32_t uses[256];
    full_palette(pal, uses, keep);
    CarTones t;
    car_tones_make(pal, uses, uses, keep, &t);
    CHECK_MEM(t.palette + 3 * KEPT, pal + 3 * KEPT, 3);
    CHECK_EQ_INT(t.remap[KEPT], KEPT);
    for (int e = 0xfa; e < 256; e++) {   /* the police lights, the brake lamp and the transparent one: never tones, never merged */
        CHECK_MEM(t.palette + 3 * e, pal + 3 * e, 3);
        CHECK_EQ_INT(t.remap[e], e);
    }
    for (int e = 0; e < 0xfa; e++) CHECK(t.remap[e] < 0xfa);
}

/* a tail lamp's red is no paint: no tone is made for it, or the lamp's lift would turn pink (the Diablo's, 2026-11-30) */
static void test_tones_are_for_the_paint_only(void)
{
    uint8_t pal[768], keep[256];
    uint32_t uses[256], paint[256] = { 0 };
    full_palette(pal, uses, keep);
    set(pal, LAMP, 40, 3, 3), uses[LAMP] = 3000;
    paint[PAINT] = uses[PAINT], paint[PAINT_LIGHT] = uses[PAINT_LIGHT];
    CarTones t;
    car_tones_make(pal, uses, paint, keep, &t);
    CHECK(t.tones >= 3);
    for (int e = 0; e < 0xfa; e++) {
        if (memcmp(t.palette + 3 * e, pal + 3 * e, 3) == 0) continue;
        CHECK(t.palette[3 * e + 2] > t.palette[3 * e]);   /* every new colour is a blue */
    }
    memset(paint, 0, sizeof paint);
    car_tones_make(pal, uses, paint, keep, &t);   /* no paint texel: as it was */
    CHECK_EQ_INT(t.tones, 0);
    CHECK_MEM(t.palette, pal, 768);
}

/* an entry no texel uses may already be a highlight the shine takes (review 2026-11-30): it is not written over */
static void test_a_highlight_in_an_unused_entry_stays(void)
{
    uint8_t pal[768], keep[256];
    uint32_t uses[256];
    full_palette(pal, uses, keep);
    float want[3];
    car_envmap_want(pal + 3 * PAINT, 7.0f / 11.0f, want);   /* the level 11 lift of the paint */
    set(pal, 200, (int)(want[0] / 4 + 0.5f), (int)(want[1] / 4 + 0.5f), (int)(want[2] / 4 + 0.5f));
    uses[200] = 0;
    CarTones t;
    car_tones_make(pal, uses, uses, keep, &t);
    CHECK_MEM(t.palette + 3 * 200, pal + 3 * 200, 3);
    CHECK(t.tones >= 2);
}

static void test_a_grey_car_is_left_alone(void)
{
    uint8_t pal[768], keep[256] = { 0 };
    uint32_t uses[256];
    for (int e = 0; e < 256; e++) set(pal, e, e % 64, e % 64, e % 64), uses[e] = 10;
    CarTones t;
    car_tones_make(pal, uses, uses, keep, &t);
    CHECK_EQ_INT(t.tones, 0);
    CHECK_EQ_INT(t.merged, 0);
    CHECK_MEM(t.palette, pal, 768);
}

int main(void)
{
    test_a_full_palette_gets_tones();
    test_the_kept_entries_stay();
    test_a_grey_car_is_left_alone();
    test_tones_are_for_the_paint_only();
    test_a_highlight_in_an_unused_entry_stays();
    return TEST_REPORT();
}

/* The weather's picture passes (weather_draw.h): the rain's grey mood, a share of each 4x4 tile moved through a table. */
#include "game/race/weather.h"
#include "game/race/weather_snow.h"
#include "game/viewer/weather_draw.h"
#include "tests/test.h"

#include <math.h>
#include <string.h>

static void test_mood_share_of_the_picture(void)
{
    uint8_t table[256], px[16 * 16], expect[16 * 16];
    for (int c = 0; c < 256; c++) table[c] = (uint8_t)(255 - c);   /* a table that moves every value */
    const int32_t box[4] = { 0, 0, 16, 16 };
    for (int share = 0; share <= 16; share += 4) {
        memset(px, 10, sizeof px);
        weather_mood_rows(px, 16, box, table, share);
        int moved = 0;
        for (int i = 0; i < 16 * 16; i++) moved += px[i] != 10;
        CHECK_EQ_INT(moved, share * 16);                               /* share of 16 in every 4x4 tile */
    }
    memset(px, 10, sizeof px), memset(expect, 10, sizeof expect);
    weather_mood_rows(px, 16, box, table, 7);
    uint8_t again[16 * 16];
    memset(again, 10, sizeof again);
    weather_mood_rows(again, 16, box, table, 7);
    CHECK(memcmp(px, again, sizeof px) == 0);                          /* the same picture each time: no noise from frame to frame */
}

static void test_mood_stays_in_its_box(void)
{
    uint8_t table[256], px[16 * 16];
    for (int c = 0; c < 256; c++) table[c] = 99;
    memset(px, 10, sizeof px);
    const int32_t box[4] = { 4, 5, 12, 9 };
    weather_mood_rows(px, 16, box, table, 16);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const int in = x >= 4 && x < 12 && y >= 5 && y < 9;
            CHECK_EQ_INT(px[y * 16 + x], in ? 99 : 10);                /* all of the box, nothing outside */
        }
}

static int snow_pixels(int level, int open, int scale, uint32_t tick, uint8_t *px, int w, int h, const int32_t box[4])
{
    uint8_t table[256];
    for (int c = 0; c < 256; c++) table[c] = 200;
    memset(px, 10, (size_t)w * (size_t)h);
    weather_snow_draw(px, w, box, scale, tick, level, open, table);
    int on = 0;
    for (int i = 0; i < w * h; i++) on += px[i] == 200;
    return on;
}

/* port (snow_weather): the flakes are drawn through the table, only inside the box, the storm's more than the snow's, none in a closed zone, the same picture at the same tick */
static void test_snow_flakes(void)
{
    enum { W = 320, H = 240 };
    static uint8_t a[W * H], b[W * H];
    const int32_t box[4] = { 20, 30, 300, 220 };
    const int light = snow_pixels(SNOW_LIGHT, 16, 1, 40, a, W, H, box), heavy = snow_pixels(SNOW_HEAVY, 16, 1, 40, b, W, H, box);
    CHECK(light > 10 && heavy > 2 * light);                    /* more flakes in the storm */
    CHECK_EQ_INT(snow_pixels(SNOW_NONE, 16, 1, 40, a, W, H, box), 0);
    CHECK_EQ_INT(snow_pixels(SNOW_HEAVY, 0, 1, 40, a, W, H, box), 0);   /* no snow in a tunnel */
    const int mouth = snow_pixels(SNOW_HEAVY, 8, 1, 40, a, W, H, box);
    CHECK(mouth > 0 && mouth < heavy);                         /* thinned out at its mouths */
    snow_pixels(SNOW_HEAVY, 16, 1, 40, a, W, H, box), snow_pixels(SNOW_HEAVY, 16, 1, 40, b, W, H, box);
    CHECK(memcmp(a, b, sizeof a) == 0);                        /* the same picture each time */
    snow_pixels(SNOW_HEAVY, 16, 1, 41, b, W, H, box);
    CHECK(memcmp(a, b, sizeof a) != 0);                        /* and it moves */
    snow_pixels(SNOW_HEAVY, 16, 2, 40, a, W, H, box);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (a[y * W + x] != 10) CHECK(x >= box[0] && x < box[2] && y >= box[1] && y < box[3]);   /* nothing outside the box, at any render scale */
    CHECK(snow_pixels(SNOW_LIGHT, 16, 2, 40, a, W, H, box) > light);   /* at a render scale each flake is `scale` pixels across */
}

/* a rain picture over a flat box of 10s through a ramp that writes 100 + its step (the strongest step stays where streaks cross); returns the pixels wet */
static int rain_pixels(uint8_t *px, int scale, int night, int storm, uint32_t tick, int *steps)
{
    static uint8_t ramp[MODERN_FOG_LEVELS][256];
    for (int l = 0; l < MODERN_FOG_LEVELS; l++)
        for (int c = 0; c < 256; c++) ramp[l][c] = (uint8_t)(l == 0 || c > 100 + l ? c : 100 + l);
    const int w = 640 * scale, h = 480 * scale;
    const int32_t box[4] = { 0, 0, w, h };
    memset(px, 10, (size_t)w * (size_t)h);
    weather_rain_draw_fx(px, w, box, scale, tick, 0, w / 2, h / 2, 500.0f * (float)scale, night, 16, ramp, storm, 1);
    int wet = 0, seen[256] = { 0 };
    for (int i = 0; i < w * h; i++) wet += px[i] != 10, seen[px[i]] = 1;
    if (steps != NULL) {
        *steps = 0;
        for (int v = 100; v < 100 + MODERN_FOG_LEVELS; v++) *steps += seen[v];
    }
    return wet;
}

/* BYTES-789: 1x keeps its hard streaks of one tone; 2x and 3x have soft edges and a fading tail, no more of the picture wet than 1x has, and the rain less than the storm */
static void test_rain_streaks(void)
{
    static uint8_t px[640 * 3 * 480 * 3];
    int steps = 0;
    int one = 0, storm_one = 0;
    for (uint32_t tick = 0; tick < 100; tick += 10) one += rain_pixels(px, 1, 0, 0, tick, &steps), storm_one += rain_pixels(px, 1, 0, 1, tick, NULL);
    CHECK_EQ_INT(steps, 1);
    CHECK(one > 0 && one < storm_one);
    for (int scale = 2; scale <= 3; scale++) {
        int wet = 0, storm = 0;
        for (uint32_t tick = 0; tick < 100; tick += 10) {
            wet += rain_pixels(px, scale, 0, 0, tick, &steps);
            CHECK(steps >= 4);
            storm += rain_pixels(px, scale, 0, 1, tick, NULL);
        }
        CHECK(wet > 0 && wet < storm);
        CHECK(wet < one * scale * scale * 3 / 2);   /* the same share of the picture as at 1x, give or take the soft edges */
    }
}

/* the sky's fog fade through its tables equals the level of each pixel (weather_sky_level) in every row, for the camera looking up, down and level, rolled either way,
 * in the whole picture and in a box inside it: rows that are one level all across are drawn with one table, and must give the same picture */
static void test_sky_fade_equals_the_level_of_each_pixel(void)
{
    enum { W = 96, H = 64, LEVELS = 16 };
    static uint8_t tables[LEVELS][256];
    for (int l = 0; l < LEVELS; l++)
        for (int v = 0; v < 256; v++) tables[l][v] = (uint8_t)(v + l * 7 + 3);   /* every level moves a value to its own place */
    static uint8_t got[W * H], want[W * H];
    int rows_flat = 0, rows_mixed = 0;
    for (int pitch = -80; pitch <= 80; pitch += 10)
        for (int roll = -40; roll <= 40; roll += 20) {
            const float p = (float)pitch * 3.14159265f / 180.0f, r = (float)roll * 3.14159265f / 180.0f;
            const float up[3] = { sinf(r) * cosf(p), cosf(r) * cosf(p), sinf(p) };   /* the world's up in the camera's space, unit */
            for (int box = 0; box < 2; box++) {
                const int32_t left = box ? 11 : 0, right = box ? 83 : W, top = box ? 7 : 0, bottom = box ? 55 : H;
                for (int i = 0; i < W * H; i++) got[i] = want[i] = (uint8_t)(i * 31 + 5);
                weather_sky_fade(got, W, left, right, top, bottom, tables, 2, 9, W / 2, H / 2, 100.0f, up);
                for (int y = top; y < bottom; y++) {
                    const int first = weather_sky_level(left, y, W / 2, H / 2, 100.0f, up, 2, 9);
                    int flat = 1;
                    for (int x = left; x < right; x++) {
                        const int l = weather_sky_level(x, y, W / 2, H / 2, 100.0f, up, 2, 9);
                        flat &= l == first;
                        want[y * W + x] = tables[l][want[y * W + x]];
                    }
                    flat ? rows_flat++ : rows_mixed++;
                }
                CHECK(memcmp(got, want, sizeof got) == 0);
            }
        }
    CHECK(rows_flat > 1000 && rows_mixed > 200);   /* the cases cover both kinds of row */
}

int main(void)
{
    test_mood_share_of_the_picture();
    test_mood_stays_in_its_box();
    test_snow_flakes();
    test_rain_streaks();
    test_sky_fade_equals_the_level_of_each_pixel();
    return TEST_REPORT();
}

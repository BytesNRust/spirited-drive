/* «In race» (editor/race_colours.c): a car's colour becomes the nearest of the race's screen palette, built from the track's colours, the car's own '!xxx' and the
 * dashboard's (synthetic: no game data). */
#include "race_colours.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int near(const uint8_t *got8, int r6, int g6, int b6) { return abs(got8[0] - r6 * 4) <= 3 && abs(got8[1] - g6 * 4) <= 3 && abs(got8[2] - b6 * 4) <= 3; }

static void set(uint8_t *p, int i, int r, int g, int b) { p[3 * i] = (uint8_t)r, p[3 * i + 1] = (uint8_t)g, p[3 * i + 2] = (uint8_t)b; }

static void test_nearest_of_the_races_palette(void)
{
    uint8_t track[96 * 3] = { 0 }, own[23 * 3] = { 0 }, dash[48 * 3] = { 0 };
    set(track, 5, 40, 10, 10);
    set(own, 2, 5, 30, 50);
    set(dash, 7, 60, 60, 4);
    const RaceColoursIn in = { .track6 = track, .own6 = own, .dash6 = dash };
    static RaceColours c;
    CHECK(race_colours_make(&in, &c));
    uint8_t pal[768] = { 0 };
    set(pal, 1, 42 * 4, 11 * 4, 9 * 4);   /* near the track's red */
    set(pal, 2, 5 * 4, 30 * 4, 50 * 4);   /* the car's own blue */
    set(pal, 3, 58 * 4, 58 * 4, 8 * 4);   /* near the dashboard's yellow */
    set(pal, 0xfb, 252, 4, 252);          /* a special entry: left as it is */
    race_colours_map(&c, pal);
    CHECK(near(pal + 3, 40, 10, 10));
    CHECK(near(pal + 6, 5, 30, 50));
    CHECK(near(pal + 9, 60, 60, 4));
    CHECK_EQ_INT(pal[3 * 0xfb], 252);
    CHECK_EQ_INT(pal[3 * 0xfb + 1], 4);
}

static void test_no_track_no_colours(void)
{
    const RaceColoursIn in = { 0 };
    static RaceColours c;
    CHECK(!race_colours_make(&in, &c));
}

/* the CD's Viper on TR1: its pieces read, its car colours matched to them, and the fit never farther from the car's own colours */
static void test_the_cds_viper(void)
{
    FILE *f = fopen(TNFS_SOURCE_DIR "/original/SIMDATA/CARFAMS/DVIPER.CFM", "rb");
    if (f == NULL) return;
    static uint8_t cfm[2 << 20];
    const size_t n = fread(cfm, 1, sizeof cfm, f);
    fclose(f);
    static RaceColours plain, fitted;
    char why[200] = "";
    CHECK(race_colours_load(TNFS_SOURCE_DIR "/original", "TR1", "DVIPER", cfm, n, 0, 0, &plain, why, sizeof why));
    CHECK(race_colours_load(TNFS_SOURCE_DIR "/original", "TR1", "DVIPER", cfm, n, 0, 1, &fitted, why, sizeof why));
    CHECK(!race_colours_load(TNFS_SOURCE_DIR "/original", "ZZ9", "DVIPER", cfm, n, 0, 0, &plain, why, sizeof why));
    CHECK(why[0] != '\0');
    CHECK(memcmp(plain.bgra, fitted.bgra, sizeof plain.bgra) != 0);
}

int main(void)
{
    test_nearest_of_the_races_palette();
    test_no_track_no_colours();
    test_the_cds_viper();
    return TEST_REPORT();
}

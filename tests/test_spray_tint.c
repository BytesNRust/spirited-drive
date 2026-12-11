/* The spray's tint table (spray_tint.h): each colour moved toward the tint by the share asked. */
#include "game/race/spray_tint.h"
#include "tests/test.h"

#include <string.h>

static int luma(const uint8_t c[3]) { return (c[0] * 77 + c[1] * 150 + c[2] * 29) >> 8; }

static void put(uint8_t *pal, int i, int r, int g, int b) { pal[i * 3] = (uint8_t)r, pal[i * 3 + 1] = (uint8_t)g, pal[i * 3 + 2] = (uint8_t)b; }

static void test_the_table_moves_each_colour_toward_the_tint(void)
{
    uint8_t pal[768] = { 0 }, table[256];
    put(pal, 1, 250, 250, 250), put(pal, 2, 128, 128, 128), put(pal, 3, 80, 55, 30), put(pal, 4, 20, 20, 20);
    const uint8_t tint[3] = { 80, 55, 30 };
    spray_tint_table(pal, tint, 60, table);
    CHECK_EQ_INT(table[255], 255);                  /* the transparent index is left alone */
    CHECK_EQ_INT(table[3], 3);                      /* the tint itself is as it is */
    CHECK(table[1] != 1);                           /* a white is carried toward the brown... */
    CHECK(luma(&pal[table[1] * 3]) < 250);          /* ...and so is darker */
    spray_tint_table(pal, tint, 0, table);
    CHECK_EQ_INT(table[1], 1);                      /* no share: the colour itself */
    CHECK_EQ_INT(table[2], 2);
    spray_tint_table(pal, tint, 100, table);
    CHECK_EQ_INT(table[1], 3);                      /* all of it: the tint's entry */
    CHECK_EQ_INT(table[4], 3);
}

static uint32_t rng_state = 12345;
static int rnd(int n) { rng_state = rng_state * 1664525u + 1013904223u; return (int)((rng_state >> 8) % (uint32_t)n); }

/* the patch of a table after a few palette entries moved is the table the full search makes: random palettes, a few-colour palette for ties, entries that are the nearest of others moved */
static void test_the_patched_table_is_the_full_table(void)
{
    int diffs = 0, checks = 0;
    for (int round = 0; round < 60; round++) {
        uint8_t pal[768], after[768], tint[3], changed[256] = { 0 }, table[256], full[256];
        const int few = round % 3 == 0;   /* few distinct colours: many ties */
        for (int i = 0; i < 256; i++) {
            const int c = few ? rnd(5) * 50 : 0;
            for (int k = 0; k < 3; k++) pal[i * 3 + k] = (uint8_t)(few ? c + (k == 1) * 20 : rnd(256));
        }
        memcpy(after, pal, sizeof pal);
        const int moved = 1 + rnd(4);
        for (int m = 0; m < moved; m++) {
            const int e = rnd(255);
            for (int k = 0; k < 3; k++) after[e * 3 + k] = (uint8_t)(few ? rnd(5) * 50 : rnd(256));
            changed[e] = 1;
        }
        for (int k = 0; k < 3; k++) tint[k] = (uint8_t)rnd(256);
        for (int percent = 0; percent <= 100; percent += 25) {
            spray_tint_table(pal, tint, percent, table);
            spray_tint_table_patch(after, tint, percent, changed, table);
            spray_tint_table(after, tint, percent, full);
            checks++, diffs += memcmp(table, full, 256) != 0;
        }
    }
    CHECK_EQ_INT(diffs, 0);
    CHECK(checks > 0);
}

int main(void)
{
    test_the_patched_table_is_the_full_table();
    test_the_table_moves_each_colour_toward_the_tint();
    return TEST_REPORT();
}

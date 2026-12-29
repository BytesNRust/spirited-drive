/* The port's large text (text_soft.h): a dark edge down-right, a rim up-left, a hard shadow. */
#include "game/sys/text_soft.h"
#include "test.h"

/* a 3x3 letter at (2..4, 2..4) of an 8x8 mask */
static void square(uint8_t m[64], int level)
{
    for (int i = 0; i < 64; i++) m[i] = 0;
    for (int y = 2; y < 5; y++)
        for (int x = 2; x < 5; x++) m[y * 8 + x] = (uint8_t)level;
}

static void test_the_parts_of_a_letter(void)
{
    uint8_t m[64];
    square(m, 15);
    CHECK_EQ_INT(text_soft_edge(m, 8, 8, 2, 2), 0);
    CHECK_EQ_INT(text_soft_edge(m, 8, 8, 4, 3), 1);   /* right side */
    CHECK_EQ_INT(text_soft_edge(m, 8, 8, 3, 4), 1);   /* bottom */
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 1, 1), TEXT_SOFT_RIM);
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 1, 3), TEXT_SOFT_RIM);     /* left side */
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 5, 5), TEXT_SOFT_SHADOW);
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 6, 6), TEXT_SOFT_SHADOW);
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 7, 7), TEXT_SOFT_NONE);   /* past the shadow's 2 px */
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 0, 0), TEXT_SOFT_NONE);
}

/* a pixel less than half covered is not letter: no rim is cast from it */
static void test_half_covered_is_letter(void)
{
    uint8_t m[64];
    square(m, TEXT_SOFT_SOLID_FROM - 1);
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 1, 1), TEXT_SOFT_NONE);
    square(m, TEXT_SOFT_SOLID_FROM);
    CHECK_EQ_INT(text_soft_back(m, 8, 8, 1, 1), TEXT_SOFT_RIM);
}

/* the shadow as dark as the letters cover the pixels it is pushed from */
static void test_the_shadow_follows_the_coverage(void)
{
    uint8_t m[64];
    square(m, 15);
    CHECK_EQ_INT(text_soft_shadow(m, 8, 8, 6, 6), TEXT_SOFT_SHADOW_LEVEL);
    CHECK_EQ_INT(text_soft_shadow(m, 8, 8, 7, 7), 0);
    square(m, 5);
    CHECK_EQ_INT(text_soft_shadow(m, 8, 8, 6, 6), (5 * TEXT_SOFT_SHADOW_LEVEL + 7) / 15);
}

/* the big titles' shadow: nearly black 1 px down-right, softer at 2, as anti-aliased as the letters */
static void test_the_titles_shadow(void)
{
    uint8_t m[64];
    square(m, 15);
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 5, 5), TEXT_SOFT_TITLE_HARD_LEVEL);
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 5, 3), TEXT_SOFT_TITLE_HARD_LEVEL);   /* right of the letter */
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 3, 5), TEXT_SOFT_TITLE_HARD_LEVEL);   /* under it */
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 6, 6), TEXT_SOFT_TITLE_SOFT_LEVEL);
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 7, 7), 0);
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 1, 1), 0);
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 3, 3), TEXT_SOFT_TITLE_HARD_LEVEL);   /* inside: the letter is drawn over it */
    square(m, 6);
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 5, 5), (6 * TEXT_SOFT_TITLE_HARD_LEVEL + 7) / 15);
    CHECK_EQ_INT(text_soft_title_shadow(m, 8, 8, 6, 6), (6 * TEXT_SOFT_TITLE_SOFT_LEVEL + 7) / 15);
}

/* the credits' header: its shadow 1 px down-right, and the underline measured from the letters' last row */
static void test_the_header(void)
{
    uint8_t m[64];
    square(m, 15);
    CHECK_EQ_INT(text_soft_header_shadow(m, 8, 8, 5, 5), 15);
    CHECK_EQ_INT(text_soft_header_shadow(m, 8, 8, 6, 6), 0);
    CHECK_EQ_INT(text_soft_header_shadow(m, 8, 8, 0, 0), 0);
    CHECK_EQ_INT(text_soft_last_row(m, 8, 8), 4);
    square(m, 0);
    CHECK_EQ_INT(text_soft_last_row(m, 8, 8), -1);
}

/* a menu item's two shadows, measured on the CD's Options labels: a hard near-black one in the letters' shape 1 and 2 px
 * down-right, and a soft one further down-right that stays well lighter and thins out; nothing up-left */
static void test_the_items_shadow(void)
{
    enum { W = 32, H = 32 };
    uint8_t m[W * H] = { 0 };
    for (int y = 4; y < 14; y++)
        for (int x = 4; x < 14; x++) m[y * W + x] = 15;
    CHECK(text_soft_item_shadow(m, W, H, 14, 14) >= TEXT_SOFT_ITEM_HARD_LEVEL);
    CHECK(text_soft_item_shadow(m, W, H, 15, 15) >= TEXT_SOFT_ITEM_HARD_LEVEL);
    CHECK(TEXT_SOFT_ITEM_HARD_LEVEL >= 14);   /* near black */
    const int near = text_soft_item_shadow(m, W, H, 17, 17), far = text_soft_item_shadow(m, W, H, 19, 19);
    CHECK_EQ_INT(near, TEXT_SOFT_ITEM_SOFT_LEVEL);
    CHECK_EQ_INT(near, 4);   /* much lighter than the blurred coverage alone would make it: it melts into the background */
    CHECK(TEXT_SOFT_ITEM_SOFT_LEVEL <= TEXT_SOFT_ITEM_HARD_LEVEL - 4);   /* the two are told apart */
    CHECK_EQ_INT(far, 0);    /* and fades out before the far end of its reach */
    CHECK_EQ_INT(text_soft_item_shadow(m, W, H, 13 + TEXT_SOFT_ITEM_REACH + 1, 13 + TEXT_SOFT_ITEM_REACH + 1), 0);
    CHECK_EQ_INT(text_soft_item_shadow(m, W, H, 2, 2), 0);
    CHECK_EQ_INT(text_soft_item_shadow(m, W, H, 17, 2), 0);
    /* a letter's stroke, 3 px wide: the soft shadow shows past the hard one, as a faint trace */
    for (int i = 0; i < W * H; i++) m[i] = 0;
    for (int y = 4; y < 14; y++)
        for (int x = 10; x < 13; x++) m[y * W + x] = 15;
    const int past = text_soft_item_shadow(m, W, H, 16, 18);
    CHECK_EQ_INT(past, 0);
    const int by = text_soft_item_shadow(m, W, H, 15, 16);
    CHECK(by > 0 && by < TEXT_SOFT_ITEM_HARD_LEVEL / 2);
}

/* the grain: about a quarter of the pixels, the same each time */
static void test_the_grain(void)
{
    int count = 0;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) count += text_soft_grain(x, y);
    CHECK(count > 64 * 64 / 6 && count < 64 * 64 / 3);
    CHECK_EQ_INT(text_soft_grain(17, 5), text_soft_grain(17, 5));
}

int main(void)
{
    test_the_parts_of_a_letter();
    test_half_covered_is_letter();
    test_the_shadow_follows_the_coverage();
    test_the_titles_shadow();
    test_the_header();
    test_the_items_shadow();
    test_the_grain();
    return TEST_REPORT();
}

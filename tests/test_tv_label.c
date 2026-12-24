/* The camera button's own words (tv_label.h), made from one of the original's view words: its size, place, grain and
 * ink, with the letters ours. */

#include <string.h>

#include "game/race/tv_camera.h"
#include "game/race/tv_label.h"
#include "test.h"

enum { W = 98, H = 24, HEAD = 16, INK = 49, OLD_INK_X = 40 };

/* a word shape as the replay panel's: four greys of grain, one word in a dark index on rows 8..15 */
static uint8_t word[HEAD + W * H];

static void make_word(void)
{
    static const uint8_t grain[4] = { 33, 150, 194, 230 };
    memset(word, 0, sizeof word);
    word[0] = 0x7b, word[4] = W, word[6] = H, word[12] = 487 & 0xff, word[13] = 487 >> 8, word[14] = 452 & 0xff, word[15] = 452 >> 8;
    for (int i = 0; i < W * H; i++) word[HEAD + i] = grain[(i * 7 + i / W) % 4];
    for (int y = 8; y < 16; y++)
        for (int x = 3; x <= OLD_INK_X; x += 3) word[HEAD + y * W + x] = INK, word[HEAD + y * W + x + 1] = INK;
}

static int ink_at(const uint8_t *s, int x, int y) { return s[HEAD + y * W + x] == INK; }

static void test_a_label_keeps_the_words_shape_and_place(void)
{
    uint8_t out[sizeof word];
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, word, "TV PAN"), 0);
    CHECK_EQ_INT(memcmp(out, word, HEAD), 0);
}

static void test_the_letters_replace_the_word(void)
{
    uint8_t i_[sizeof word], l[sizeof word];
    CHECK_EQ_INT(tv_label_shape(i_, sizeof i_, word, "I"), 0);
    int inked = 0, outside = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (!ink_at(i_, x, y)) continue;
            inked++;
            outside += x < 3 || x >= 12 || y < 8 || y >= 16;
        }
    CHECK(inked >= 8);
    CHECK_EQ_INT(outside, 0);   /* none of the old word's ink is left */
    CHECK_EQ_INT(tv_label_shape(l, sizeof l, word, "L"), 0);
    CHECK(memcmp(i_, l, sizeof l) != 0);
}

static void test_every_name_of_the_button_fits(void)
{
    for (int c = TV_CHOICE_AUTO; c < TV_CHOICE_CLASSIC; c++) {
        uint8_t out[sizeof word];
        const char *name = tv_choice_label((TvChoice)c);
        CHECK(name != NULL);
        if (name != NULL) CHECK_EQ_INT(tv_label_shape(out, sizeof out, word, name), 0);
    }
    CHECK(tv_choice_label(TV_CHOICE_CLASSIC) == NULL);   /* the original's own words */
    CHECK_EQ_INT(strcmp(tv_choice_label(TV_CHOICE_HELI_FRONT), "HELI FRONT"), 0);
}

static void test_what_cannot_be_drawn_is_refused(void)
{
    uint8_t out[sizeof word];
    CHECK_EQ_INT(tv_label_shape(out, sizeof out - 1, word, "AUTO"), -1);
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, word, "Q"), -1);
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, word, "HELI FRONT HELI FRONT"), -1);
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, NULL, "AUTO"), -1);
}

int main(void)
{
    make_word();
    test_a_label_keeps_the_words_shape_and_place();
    test_the_letters_replace_the_word();
    test_every_name_of_the_button_fits();
    test_what_cannot_be_drawn_is_refused();
    return TEST_REPORT();
}

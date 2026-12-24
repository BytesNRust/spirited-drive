/* The camera button's own words (tv_label.h), made from the original's view words: the TAIL shape's size, place and
 * grain, with letters cut from BUMPER, TAIL, HELI, SKY and CHASE and the few those lack made after them. */

#include <string.h>

#include "game/race/tv_camera.h"
#include "game/race/tv_label.h"
#include "test.h"

enum { W = 98, H = 24, HEAD = 16, WORDS = 6, LETTER = 9, STEP = 11 };

static uint8_t words[WORDS][HEAD + W * H];
static const uint8_t *set[WORDS];

/* segment i of word k is inked with its own index, so a test can tell where a letter came from */
static int ink_of_letter(int k, int i) { return 40 + k * 8 + i; }

static void fill(uint8_t *word, int x0, int width, int ink)
{
    for (int y = 8; y < 16; y++)
        for (int x = x0; x < x0 + width; x++) word[HEAD + y * W + x] = (uint8_t)ink;
}

static void make_words(void)
{
    static const uint8_t grain[4] = { 33, 150, 194, 230 };
    static const int letters[WORDS] = { 0, 6, 3, 4, 3, 5 };   /* TAIL's T and A touch: one segment */
    for (int k = 1; k < WORDS; k++) {
        uint8_t *word = words[k];
        memset(word, 0, HEAD);
        word[0] = 0x7b, word[4] = W, word[6] = H, word[12] = 487 & 0xff, word[13] = 487 >> 8, word[14] = 452 & 0xff, word[15] = 452 >> 8;
        for (int i = 0; i < W * H; i++) word[HEAD + i] = grain[(i * 7 + i / W) % 4];
        if (k == 2) fill(word, 3, 19, ink_of_letter(2, 0)), fill(word, 23, 4, ink_of_letter(2, 1)), fill(word, 29, 8, ink_of_letter(2, 2));
        else
            for (int i = 0; i < letters[k]; i++) fill(word, 3 + i * STEP, LETTER, ink_of_letter(k, i));
        set[k] = word;
    }
}

static int count(const uint8_t *s, int value)
{
    int n = 0;
    for (int i = 0; i < W * H; i++) n += s[HEAD + i] == value;
    return n;
}

static void test_a_label_keeps_the_words_shape_and_place(void)
{
    uint8_t out[sizeof words[0]];
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, "TV PAN"), 0);
    CHECK_EQ_INT(memcmp(out, words[2], HEAD), 0);
}

static void test_the_letters_are_the_originals(void)
{
    uint8_t out[sizeof words[0]];
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, "A"), 0);
    CHECK_EQ_INT(count(out, ink_of_letter(5, 2)), LETTER * 8);   /* CHASE's A */
    CHECK_EQ_INT(count(out, ink_of_letter(2, 0)), 0);            /* none of the old word is left */
    CHECK_EQ_INT(out[HEAD + 8 * W + 3], ink_of_letter(5, 2));
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, "T"), 0);
    CHECK_EQ_INT(count(out, ink_of_letter(2, 0)), LETTER * 8);   /* TAIL's T, cut off its A */
}

static void test_every_name_of_the_button_fits(void)
{
    for (int c = TV_CHOICE_AUTO; c < TV_CHOICE_CLASSIC; c++) {
        uint8_t out[sizeof words[0]];
        const char *name = tv_choice_label((TvChoice)c);
        CHECK(name != NULL);
        if (name != NULL) CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, name), 0);
    }
    CHECK(tv_choice_label(TV_CHOICE_CLASSIC) == NULL);   /* the original's own words */
    CHECK_EQ_INT(strcmp(tv_choice_label(TV_CHOICE_HELI_FRONT), "HELI FRONT"), 0);
}

static void test_the_letters_the_words_lack_are_drawn(void)
{
    uint8_t blank[sizeof words[0]], out[sizeof words[0]];
    CHECK_EQ_INT(tv_label_shape(blank, sizeof blank, set, ""), 0);
    for (const char *c = "OFDNVX"; *c != 0; c++) {
        const char one[2] = { *c, 0 };
        CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, one), 0);
        CHECK(memcmp(out, blank, sizeof out) != 0);
    }
}

static void test_what_cannot_be_drawn_is_refused(void)
{
    uint8_t out[sizeof words[0]];
    CHECK_EQ_INT(tv_label_shape(out, sizeof out - 1, set, "AUTO"), -1);
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, "Q"), -1);
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, "HELI FRONT HELI FRONT"), -1);
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, NULL, "AUTO"), -1);
    fill(words[5], 3 + 2 * STEP + 4, 1, 33);   /* another edition's word: its letters are not where they are looked for */
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, "A"), -1);
    make_words();
    set[5] = NULL;
    CHECK_EQ_INT(tv_label_shape(out, sizeof out, set, "A"), -1);
}

int main(void)
{
    make_words();
    test_a_label_keeps_the_words_shape_and_place();
    test_the_letters_are_the_originals();
    test_every_name_of_the_button_fits();
    test_the_letters_the_words_lack_are_drawn();
    test_what_cannot_be_drawn_is_refused();
    return TEST_REPORT();
}

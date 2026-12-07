/* The menus' Yes/No box with two words of the caller's own (game/frontend/yes_no_box.c, choice_box): Host a race's LAN / Internet.
 * The box is the same; what answers is not: Escape and the right button leave without a choice, no letter answers. */
#include "game/frontend/yes_no_box.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

enum { KEY_SPACE = 0x20, KEY_ENTER = 0xd, KEY_ESCAPE = 0x1b, KEY_Y = 0x15, KEY_N = 0x31, KEY_LEFT = 0x4b00, KEY_RIGHT = 0x4d00 };

static struct {
    const int *keys;
    int count, at, calls, buttons;
    char drawn[8][32];
    int drawn_count;
} fk;

static int32_t f_text_width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 8; }
static int32_t f_picture_new(void *ctx, int32_t w, int32_t h, int32_t flags) { (void)ctx, (void)w, (void)h, (void)flags; return 1; }
static int32_t f_picture_shape(void *ctx, int32_t picture) { (void)ctx; return picture; }
static void f_shade_table(void *ctx, int32_t r, int32_t g, int32_t b, const uint8_t *pal, uint8_t *table)
{
    (void)ctx, (void)r, (void)g, (void)b, (void)pal;
    memset(table, 0, MESSAGE_BANNER_SHADE);
}
static void f_select(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void f_nothing(void *ctx) { (void)ctx; }
static void f_grab(void *ctx, int32_t shape, int32_t x, int32_t y) { (void)ctx, (void)shape, (void)x, (void)y; }
static void f_shade_set(void *ctx, uint8_t *table) { (void)ctx, (void)table; }
static void f_polygon(void *ctx, int32_t count, const int32_t *xy) { (void)ctx, (void)count, (void)xy; }
static int32_t f_colour(void *ctx, int32_t rgb) { (void)ctx; return rgb & 0xff; }
static void f_frame(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t c) { (void)ctx, (void)x0, (void)y0, (void)x1, (void)y1, (void)c; }
static void f_text_select(void *ctx, int32_t style) { (void)ctx, (void)style; }
static void f_text_centred(void *ctx, const char *text, int32_t cx, int32_t y) { (void)ctx, (void)text, (void)cx, (void)y; }
static void f_blit(void *ctx, int32_t shape, int32_t x, int32_t y) { (void)ctx, (void)shape, (void)x, (void)y; }
static void f_blit_own(void *ctx, int32_t shape) { (void)ctx, (void)shape; }
static void f_free(void *ctx, int32_t picture) { (void)ctx, (void)picture; }

static const MessageBannerOps DRAW = { f_text_width, f_picture_new, f_picture_shape, f_shade_table, f_select, f_nothing, f_grab,
                                       f_shade_set, f_polygon, f_colour, f_frame, f_nothing, f_text_select, f_text_centred, f_blit,
                                       f_blit_own, f_nothing, f_free, NULL };

static void drawn(const char *text)
{
    for (int i = 0; i < fk.drawn_count; i++)
        if (strcmp(fk.drawn[i], text) == 0) return;
    if (fk.drawn_count < 8) snprintf(fk.drawn[fk.drawn_count++], sizeof fk.drawn[0], "%s", text);
}
static void f_shadowed(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y, drawn(text); }
static void f_boxed(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y, drawn(text); }
static void f_poll(void *ctx, DialogPointer *p) { (void)ctx, (void)p; }
static int32_t f_buttons(void *ctx, DialogPointer *p) { (void)ctx, (void)p; return fk.buttons; }
static void f_warp(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }
static void f_mark(void *ctx, DialogPointer *p) { (void)ctx, p->mark_x = p->x, p->mark_y = p->y; }
/* the script, a key per call; past its end Escape, so a box that never answers still ends (and the test sees the calls) */
static int32_t f_key(void *ctx)
{
    (void)ctx;
    fk.calls++;
    return fk.at < fk.count ? fk.keys[fk.at++] : KEY_ESCAPE;
}
static void f_sound(void *ctx, int32_t sound) { (void)ctx, (void)sound; }

static const YesNoOps OPS = { &DRAW, f_shadowed, f_boxed, f_nothing, f_poll, f_nothing, f_buttons, f_nothing, f_warp, f_mark,
                              f_key, f_nothing, f_sound, f_nothing, NULL };

static const char *const WORDS[2] = { "LAN", "Internet" };

static int run(const int *keys, int count)
{
    memset(&fk, 0, sizeof fk);
    fk.keys = keys, fk.count = count;
    DialogPointer p = { 0, 0, 0, 0, 0, 0 };
    const MessageBannerInputs in = { 7, NULL };
    return choice_box("Host a race", WORDS, &p, &in, &OPS);
}

/* the drain's 0 ends the first wait; the next 0 arms the keys */
static void test_enter_takes_the_first_first(void)   /* LAN: Enter, Enter keeps hosting as before the choice */
{
    const int keys[] = { 0, 0, KEY_ENTER };
    CHECK_EQ_INT(run(keys, 3), 0);
    CHECK_EQ_INT(fk.at, 3);
}

static void test_an_arrow_then_enter_takes_the_second(void)
{
    const int keys[] = { 0, 0, KEY_LEFT, 0, KEY_SPACE };
    CHECK_EQ_INT(run(keys, 5), 1);
    CHECK_EQ_INT(fk.at, 5);
}

static void test_escape_chooses_nothing(void)
{
    const int keys[] = { 0, 0, KEY_ESCAPE };
    CHECK_EQ_INT(run(keys, 3), -1);
    CHECK_EQ_INT(fk.at, 3);
}

static void test_letters_do_not_answer(void)
{
    const int keys[] = { 0, 0, KEY_Y, 0, KEY_N, 0, KEY_RIGHT, 0, KEY_ENTER };   /* an arrow turns the selection over, as in the original */
    CHECK_EQ_INT(run(keys, 9), 1);
    CHECK_EQ_INT(fk.at, 9);
}

static void test_the_words_are_the_callers(void)
{
    const int keys[] = { 0, 0, KEY_ESCAPE };
    run(keys, 3);
    int lan = 0, internet = 0, yes = 0;
    for (int i = 0; i < fk.drawn_count; i++) {
        lan |= strcmp(fk.drawn[i], "LAN") == 0;
        internet |= strcmp(fk.drawn[i], "Internet") == 0;
        yes |= strcmp(fk.drawn[i], "Yes") == 0 || strcmp(fk.drawn[i], "No") == 0;
    }
    CHECK(lan && internet && !yes);
}

/* the yes/no box itself answers as before */
static void test_yes_no_unchanged(void)
{
    const int keys[] = { 0, 0, KEY_Y };
    memset(&fk, 0, sizeof fk);
    fk.keys = keys, fk.count = 3;
    DialogPointer p = { 0, 0, 0, 0, 0, 0 };
    const MessageBannerInputs in = { 7, NULL };
    CHECK_EQ_INT(yes_no_box("Sure?", 0, &p, &in, &OPS), 1);
    const int esc[] = { 0, 0, KEY_ESCAPE };
    memset(&fk, 0, sizeof fk);
    fk.keys = esc, fk.count = 3;
    CHECK_EQ_INT(yes_no_box("Sure?", 0, &p, &in, &OPS), 0);
    const int enter[] = { 0, 0, KEY_ENTER };   /* its Enter is still No */
    memset(&fk, 0, sizeof fk);
    fk.keys = enter, fk.count = 3;
    CHECK_EQ_INT(yes_no_box("Sure?", 0, &p, &in, &OPS), 0);
}

int main(void)
{
    test_enter_takes_the_first_first();
    test_an_arrow_then_enter_takes_the_second();
    test_escape_chooses_nothing();
    test_letters_do_not_answer();
    test_the_words_are_the_callers();
    test_yes_no_unchanged();
    return TEST_REPORT();
}

/* The menus' Yes/No box with two words of the caller's own (game/frontend/yes_no_box.c, choice_box): Host a race's LAN / Internet.
 * The box is the same; what answers is not: Escape and the right button leave without a choice, no letter answers. */
#include "game/frontend/yes_no_box.h"

#include "game/frontend/host_port.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

enum { KEY_SPACE = 0x20, KEY_ENTER = 0xd, KEY_ESCAPE = 0x1b, KEY_Y = 0x15, KEY_N = 0x31, KEY_LEFT = 0x4b00, KEY_RIGHT = 0x4d00 };

static struct {
    const int *keys;
    int count, at, calls, buttons;
    char drawn[8][32];
    int drawn_count;
    int32_t shadowed_x[8], boxed_x[8];   /* by drawn[]: the last x each text was drawn at, in the box and on the screen */
    int32_t warp_x[4];                   /* the pointer's x at each warp */
    int warps;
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

static int drawn(const char *text)
{
    for (int i = 0; i < fk.drawn_count; i++)
        if (strcmp(fk.drawn[i], text) == 0) return i;
    if (fk.drawn_count < 8) snprintf(fk.drawn[fk.drawn_count++], sizeof fk.drawn[0], "%s", text);
    return fk.drawn_count - 1;
}
static void f_shadowed(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx, (void)y, fk.shadowed_x[drawn(text)] = x; }
static void f_boxed(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx, (void)y, fk.boxed_x[drawn(text)] = x; }
static void f_poll(void *ctx, DialogPointer *p) { (void)ctx, (void)p; }
static int32_t f_buttons(void *ctx, DialogPointer *p) { (void)ctx, (void)p; return fk.buttons; }
static void f_warp(void *ctx, int32_t x, int32_t y)
{
    (void)ctx, (void)y;
    if (fk.warps < 4) fk.warp_x[fk.warps++] = x;
}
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

static int drawn_at(const char *text)
{
    for (int i = 0; i < fk.drawn_count; i++)
        if (strcmp(fk.drawn[i], text) == 0) return i;
    return -1;
}

/* port: each word centred in its half of the box (0x154 wide, at 0x96), however long (the fake's text is 8 wide a letter); the pointer goes to the
 * word's centre. The yes/no box keeps the original's places */
static void test_the_words_are_centred_in_their_halves(void)
{
    const int keys[] = { 0, 0, KEY_RIGHT, 0, KEY_ESCAPE };
    run(keys, 5);
    const int lan = drawn_at("LAN"), internet = drawn_at("Internet");
    CHECK(lan >= 0 && internet >= 0);
    if (lan < 0 || internet < 0) return;
    CHECK_EQ_INT(fk.shadowed_x[lan] + 3 * 8 / 2, 0x154 / 4);
    CHECK_EQ_INT(fk.shadowed_x[internet] + 8 * 8 / 2, 0x154 * 3 / 4);
    CHECK_EQ_INT(fk.boxed_x[lan], 0x96 + fk.shadowed_x[lan]);
    CHECK_EQ_INT(fk.boxed_x[internet], 0x96 + fk.shadowed_x[internet]);
    CHECK_EQ_INT(fk.warps, 2);
    CHECK_EQ_INT(fk.warp_x[0], 0x96 + 0x154 / 4);
    CHECK_EQ_INT(fk.warp_x[1], 0x96 + 0x154 * 3 / 4);

    const int no[] = { 0, 0, KEY_ESCAPE };
    memset(&fk, 0, sizeof fk);
    fk.keys = no, fk.count = 3;
    DialogPointer p = { 0, 0, 0, 0, 0, 0 };
    const MessageBannerInputs in = { 7, NULL };
    yes_no_box("Sure?", 0, &p, &in, &OPS);
    const int yes_at = drawn_at("Yes"), no_at = drawn_at("No");
    CHECK(yes_at >= 0 && no_at >= 0);
    if (yes_at < 0 || no_at < 0) return;
    CHECK_EQ_INT(fk.shadowed_x[yes_at], 0x3c);
    CHECK_EQ_INT(fk.shadowed_x[no_at], 0xfa);
    CHECK_EQ_INT(fk.boxed_x[yes_at], 0xd2);
    CHECK_EQ_INT(fk.boxed_x[no_at], 0x190);
    CHECK_EQ_INT(fk.warp_x[0], 420);   /* it starts on No */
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

/* port: the internet host's port under the second word; typed codes come one frame at a time, a 0 ends a frame */
static struct {
    const int *codes;
    int count, at;
} ft;

static int32_t f_typed(void *ctx)
{
    (void)ctx;
    return ft.at < ft.count ? ft.codes[ft.at++] : 0;
}

static int run_port(const int *keys, int count, const int *codes, int code_count, HostPortField *field)
{
    memset(&fk, 0, sizeof fk);
    fk.keys = keys, fk.count = count;
    ft.codes = codes, ft.count = code_count, ft.at = 0;
    DialogPointer p = { 0, 0, 0, 0, 0, 0 };
    const MessageBannerInputs in = { 7, NULL };
    const ChoicePort port = { "Port:", field, f_typed };
    return choice_box_port("Host a race", WORDS, &port, &p, &in, &OPS);
}

static void field_of(HostPortField *f, const char *text)
{
    host_port_field_clear(f);
    for (const char *c = text; *c; c++) host_port_field_type(f, *c);
}

static int was_drawn(const char *text)
{
    for (int i = 0; i < fk.drawn_count; i++)
        if (strcmp(fk.drawn[i], text) == 0) return 1;
    return 0;
}

static void test_port_shown_under_the_second_word(void)
{
    HostPortField f;
    field_of(&f, "9496");
    const int keys[] = { 0, 0, KEY_ENTER };
    CHECK_EQ_INT(run_port(keys, 3, NULL, 0, &f), 0);   /* Enter still takes the LAN first */
    CHECK(was_drawn("Port: 9496"));
    CHECK(strcmp(host_port_field_text(&f), "9496") == 0);
}

static void test_typing_replaces_the_port_and_selects_the_second(void)
{
    HostPortField f;
    field_of(&f, "9496");
    const int keys[] = { 0, 0, 0, KEY_ENTER };
    const int codes[] = { 0, '2', '0', '0', '0', '0', 0 };   /* the drain's frame, then five digits in one frame */
    CHECK_EQ_INT(run_port(keys, 4, codes, 7, &f), 1);
    CHECK(strcmp(host_port_field_text(&f), "20000") == 0);
    CHECK(was_drawn("Port: 20000"));
}

static void test_typed_before_the_box_is_dropped(void)
{
    HostPortField f;
    field_of(&f, "9496");
    const int keys[] = { 0, 0, KEY_ENTER };
    const int codes[] = { '7', '7', 0 };   /* held over from the screen before: drained with the keys */
    CHECK_EQ_INT(run_port(keys, 3, codes, 3, &f), 0);
    CHECK(strcmp(host_port_field_text(&f), "9496") == 0);
}

static void test_backspace_and_letters(void)
{
    HostPortField f;
    field_of(&f, "9496");
    const int keys[] = { 0, 0, 0, 0, KEY_ESCAPE };
    const int codes[] = { 0, 8, 0, 'a', '.', '1', 0 };   /* Backspace edits the port shown; letters and dots do nothing */
    CHECK_EQ_INT(run_port(keys, 5, codes, 7, &f), -1);   /* Escape: the caller keeps the saved port */
    CHECK(strcmp(host_port_field_text(&f), "9491") == 0);
}

static void test_an_arrow_back_to_the_first_after_typing(void)
{
    HostPortField f;
    field_of(&f, "9496");
    const int keys[] = { 0, 0, 0, KEY_LEFT, 0, KEY_ENTER };
    const int codes[] = { 0, '3', 0 };
    CHECK_EQ_INT(run_port(keys, 6, codes, 3, &f), 0);   /* typed, then the LAN: the caller does not take the port */
}

int main(void)
{
    test_port_shown_under_the_second_word();
    test_typing_replaces_the_port_and_selects_the_second();
    test_typed_before_the_box_is_dropped();
    test_backspace_and_letters();
    test_an_arrow_back_to_the_first_after_typing();
    test_enter_takes_the_first_first();
    test_an_arrow_then_enter_takes_the_second();
    test_escape_chooses_nothing();
    test_letters_do_not_answer();
    test_the_words_are_the_callers();
    test_yes_no_unchanged();
    test_the_words_are_centred_in_their_halves();
    return TEST_REPORT();
}

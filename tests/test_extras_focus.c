/* The EXTRAS screen (extras_menu.c), split from test_extras_menu.c: where the selection comes from. The pointer's is
 * what is under it and nothing else, the keys' starts at the first row, a click acts on what it is on, and the page
 * indicator's triangles light alone and turn the page their way. Same rig (extras_rig.h). */
#include "extras_rig.h"

/* page 1's places, in the screen's 640x480: the rows of its first group sit one pitch apart from y 120 (Explode), the
 * buttons and the page indicator share the band at the bottom, and the title band above the rows is on nothing */
enum { ROW_X = 56, EXPLODE_Y = 130, NITRO_Y = 150, WARRIOR_Y = 190, BUTTONS_Y = 454, DONE_X = 60, NOWHERE_X = 600,
       NOWHERE_Y = 30, NAV_LEFT_X = 290, NAV_RIGHT_X = 350 };

/* the words drawn lit in the last frame */
static int lit_words(const Fake *f)
{
    int n = 0;
    for (int i = 0; i < f->drawn_count; i++) n += f->style_of[i] == STYLE_YELLOW;
    return n;
}

/* opened with the pointer on nothing, nothing is selected: no row lit */
static void test_nothing_is_lit_with_the_pointer_on_nothing(void)
{
    Rig r;
    const int keys[] = { IDLE, IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 3);
    CHECK(shown(&r.fake, "Explode mode"));
    CHECK_EQ_INT(style_in(&r.fake, "Explode mode"), STYLE_CREAM);
    CHECK_EQ_INT(lit_words(&r.fake), 0);
}

/* opened with the pointer on a row, that row is the selection, and the first row is not */
static void test_the_row_under_the_pointer_is_lit(void)
{
    Rig r;
    const int keys[] = { AT(ROW_X, WARRIOR_Y), IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 3);
    CHECK_EQ_INT(style_in(&r.fake, "Warrior Player Car"), STYLE_YELLOW);
    CHECK_EQ_INT(style_in(&r.fake, "Explode mode"), STYLE_CREAM);
}

/* the pointer moved off the rows onto nothing takes the selection with it */
static void test_the_pointer_off_the_rows_selects_nothing(void)
{
    Rig r;
    const int keys[] = { AT(ROW_X, WARRIOR_Y), IDLE, AT(NOWHERE_X, NOWHERE_Y), IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 5);
    CHECK_EQ_INT(lit_words(&r.fake), 0);
}

/* the keys start at the first row: the first one lights it and changes nothing, even Right */
static void test_the_first_key_lights_the_first_row_only(void)
{
    Rig r;
    const int keys[] = { RIGHT, IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 3);
    CHECK_EQ_INT(style_in(&r.fake, "Explode mode"), STYLE_YELLOW);

    Rig saved;
    int script[48];
    int n = 0;
    script[n++] = RIGHT;                                  /* the first row lit, Explode as it was */
    n = downs(script, n, ROWS_P1 - 1);                    /* Done (Lunar Springs Track is held at level 0: the keys go past it) */
    script[n++] = ENTER;
    setup(&saved);
    run(&saved, script, n);
    CHECK_EQ_INT(saved.fake.saves, 1);
    CHECK_EQ_INT(saved.fake.saved.explode, saved.e.explode);
    CHECK_EQ_INT(saved.fake.saved.explode, port_extras_defaults().explode);
}

/* a click acts on what is under the pointer: on a row it changes that row, on Done it saves */
static void test_a_click_acts_on_the_row_under_it(void)
{
    Rig r;
    const int keys[] = { AT(ROW_X, EXPLODE_Y), CLICK, IDLE, AT(DONE_X, BUTTONS_Y), CLICK, IDLE };
    setup(&r);
    const int before = r.e.explode;
    run(&r, keys, 6);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.fake.saved.explode, !before);
}

/* a click with the pointer on nothing does nothing, though the keys had a row selected before the pointer moved */
static void test_a_click_on_nothing_does_nothing(void)
{
    Rig r;
    int keys[48];
    int n = 0;
    keys[n++] = DOWN, keys[n++] = DOWN;                   /* the keys on Nitro */
    keys[n++] = AT(NOWHERE_X, NOWHERE_Y), keys[n++] = CLICK, keys[n++] = IDLE;
    keys[n++] = DOWN;                                     /* the first row again */
    n = downs(keys, n, ROWS_P1 - 1);                        /* Done */
    keys[n++] = ENTER;
    setup(&r);
    const PortExtras input = r.e;
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.fake.saved.nitro, input.nitro);
    CHECK_EQ_INT(r.fake.saved.explode, input.explode);
}

/* the pointer on the page indicator lights its triangle and leaves no row or button lit beside it */
static void test_the_page_indicator_lights_alone(void)
{
    Rig r;
    const int keys[] = { DOWN, DOWN, AT(NAV_RIGHT_X, BUTTONS_Y), IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 5);
    CHECK_EQ_INT(style_in(&r.fake, "Nitro mode"), STYLE_CREAM);
    CHECK_EQ_INT(lit_words(&r.fake), 0);
}

/* a click on the indicator turns the page and changes nothing: the row the keys were on stays as it was */
static void test_a_click_on_the_indicator_only_turns(void)
{
    Rig r;
    const int keys[] = { DOWN, DOWN, AT(NAV_RIGHT_X, BUTTONS_Y), CLICK, IDLE, IDLE, AT(DONE_X, BUTTONS_Y), CLICK,
                         IDLE };
    setup(&r);
    const PortExtras input = r.e;
    run(&r, keys, 9);
    CHECK(shown(&r.fake, "< 2/3 >"));
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.fake.saved.nitro, input.nitro);
}

/* the left triangle turns back a page, from page 3 to page 2 and from page 2 to page 1, not on round to page 1 */
static void test_the_left_triangle_turns_back(void)
{
    Rig three;
    const int to_two[] = { PAGE_DOWN, PAGE_DOWN, AT(NAV_LEFT_X, BUTTONS_Y), CLICK, IDLE, IDLE, ESCAPE };
    setup(&three);
    run(&three, to_two, 7);
    CHECK(shown(&three.fake, "< 2/3 >"));
    CHECK(shown(&three.fake, "Speed units"));

    Rig two;
    const int to_one[] = { PAGE_DOWN, AT(NAV_LEFT_X, BUTTONS_Y), CLICK, IDLE, IDLE, ESCAPE };
    setup(&two);
    run(&two, to_one, 6);
    CHECK(shown(&two.fake, "< 1/3 >"));
    CHECK(shown(&two.fake, "Explode mode"));
}

/* the pager wraps, as the CD's: the right triangle on the last page goes to the first, the left on the first to the last */
static void test_the_triangles_wrap_round(void)
{
    Rig last;
    const int round[] = { PAGE_DOWN, PAGE_DOWN, AT(NAV_RIGHT_X, BUTTONS_Y), CLICK, IDLE, IDLE, ESCAPE };
    setup(&last);
    run(&last, round, 7);
    CHECK(shown(&last.fake, "< 1/3 >"));

    Rig first;
    const int back[] = { AT(NAV_LEFT_X, BUTTONS_Y), CLICK, IDLE, IDLE, ESCAPE };
    setup(&first);
    run(&first, back, 5);
    CHECK(shown(&first.fake, "< 3/3 >"));
}

/* a key a hand holds for a moment (the key reads down on 5 loops in a row, 10 ms each, longer than a frame) is one
 * press, after the screen has sat a while with nothing pressed. The first Down lights Explode (the wake), the second
 * moves to Nitro; read twice, each would go on one row more and the second Down would end on the Warrior row */
static int idles(int *keys, int n, int count)
{
    for (int i = 0; i < count; i++) keys[n++] = IDLE;
    return n;
}

static void test_one_held_down_moves_one_row(void)
{
    Rig r;
    int keys[256];
    int n = idles(keys, 0, 80);
    keys[n++] = DOWN;
    n = idles(keys, n, 80);
    keys[n++] = DOWN;
    keys[n++] = ESCAPE;
    setup(&r);
    r.fake.hold = 5;
    r.fake.clock_ms = 2000;
    run(&r, keys, n);
    CHECK_EQ_INT(style_in(&r.fake, "Nitro mode"), STYLE_YELLOW);
}

/* quick taps: each press is one row even when the next comes before the old REST has run (a release arms the screen again),
 * as Options does. Held keys still move one row (above) */
static void test_quick_taps_each_move_a_row(void)
{
    Rig r;
    int keys[256];
    int n = idles(keys, 0, 80);
    keys[n++] = DOWN, keys[n++] = IDLE;   /* the first key lights the first row only */
    for (int i = 0; i < 2; i++) keys[n++] = DOWN, keys[n++] = IDLE;   /* 20 ms apart */
    keys[n++] = ESCAPE;
    setup(&r);
    r.fake.hold = 1;
    r.fake.clock_ms = 2000;
    run(&r, keys, n);
    CHECK_EQ_INT(style_in(&r.fake, "Turbo mode"), STYLE_YELLOW);
}

/* the same for Page Down: one press turns one page, to page 2 */
static void test_one_held_page_down_turns_one_page(void)
{
    Rig r;
    int keys[256];
    int n = idles(keys, 0, 80);
    keys[n++] = PAGE_DOWN;
    keys[n++] = ESCAPE;
    setup(&r);
    r.fake.hold = 5;
    r.fake.clock_ms = 2000;
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Speed units"));   /* page 2 */
    CHECK(!shown(&r.fake, "Start Screen"));   /* not page 3 */
}

/* the buttons are on the carousel: on every page Down runs the switches, then Done, then Cancel, then round to the first
 * switch, and Up climbs back the same way. Told apart by what Return does on the button: Done saves, Cancel does not */
static int walk_saves(int page, int downs_from_first, int ups_from_first, int extra_up, int left)
{
    Rig r;
    int keys[96];
    int n = 0;
    for (int i = 0; i < 3 + page; i++) keys[n++] = PAGE_DOWN;   /* round the three pages to this one, its first row lit */
    n = downs(keys, n, downs_from_first);
    for (int i = 0; i < ups_from_first + extra_up; i++) keys[n++] = UP;
    for (int i = 0; i < left; i++) keys[n++] = LEFT;
    keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    return r.fake.saves;
}

static void test_the_buttons_are_on_the_up_down_carousel(void)
{
    for (int page = 0; page < 3; page++) {
        const int rows = rows_of_page(page) - (page == 0);   /* page 1's Lunar Springs Track is held at level 0: the keys go past it */
        CHECK_EQ_INT(walk_saves(page, rows, 0, 0, 0), 1);      /* Down x rows from the first row: Done */
        CHECK_EQ_INT(walk_saves(page, rows + 3, 0, 0, 0), 0);  /* three more (the indicator's two triangles are between): Cancel */
        CHECK_EQ_INT(walk_saves(page, rows + 3, 0, 0, 3), 1);  /* Cancel, Left (the right triangle, the left one), Left: Done */
        CHECK_EQ_INT(walk_saves(page, 0, 1, 0, 0), 0);        /* Up from the first row: Cancel */
        CHECK_EQ_INT(walk_saves(page, 0, 4, 0, 0), 1);        /* Up three times more (the triangles, then): Done */
        CHECK_EQ_INT(walk_saves(page, rows + 4, 0, 0, 0), 0);  /* Down from Cancel is the first row: Return changes it and does not save */
    }
}

/* page 1's Done, then `rights` Right and `lefts` Left, then `enters` Return and Escape; the footer as it was last drawn, the indicator's
 * triangles drawn as masks when `arrows` */
static Rig footer_walk(int rights, int lefts, int enters, int arrows)
{
    Rig r;
    int keys[96];
    int n = 0;
    for (int i = 0; i < 3; i++) keys[n++] = PAGE_DOWN;   /* round the three pages to page 1, its first row lit */
    n = downs(keys, n, ROWS_P1 - 1);                      /* Done (Lunar Springs Track is held at level 0: the keys go past it) */
    for (int i = 0; i < rights; i++) keys[n++] = RIGHT;
    for (int i = 0; i < lefts; i++) keys[n++] = LEFT;
    for (int i = 0; i < enters; i++) keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    r.fake.with_arrows = arrows;
    run(&r, keys, n);
    return r;
}

static int page_after(int rights, int lefts, int enters, const char *want)
{
    const Rig r = footer_walk(rights, lefts, enters, 0);
    return shown(&r.fake, want);
}

static int lit_alone(const Rig *r, int which)
{
    for (int i = 0; i < 4; i++)
        if (r->fake.footer[i] != (i == which)) return 0;
    return 1;
}

/* owner: along the bottom Left and Right walk Done, the left triangle, the right one and Cancel, each lit alone, and go round */
static void test_the_footer_keys_light_one_item_at_a_time(void)
{
    for (int i = 0; i <= 8; i++) {
        const Rig right = footer_walk(i, 0, 0, 1);
        CHECK(lit_alone(&right, i % 4));
        const Rig left = footer_walk(0, i, 0, 1);
        CHECK(lit_alone(&left, (4 - i % 4) % 4));
    }
    const Rig back = footer_walk(2, 1, 0, 1);   /* Right, Right, Left: the left triangle */
    CHECK(lit_alone(&back, 1));
}

/* Return on a triangle turns the page its way and leaves the keys on it, so Return again turns once more; Left and Right turn no page */
static void test_return_on_a_triangle_turns_its_way(void)
{
    CHECK(page_after(1, 0, 1, "< 3/3 >"));   /* the left triangle: back round to page 3 */
    CHECK(page_after(1, 0, 2, "< 2/3 >"));   /* and again: page 2 */
    CHECK(page_after(2, 0, 1, "< 2/3 >"));   /* the right triangle: page 2 */
    CHECK(page_after(2, 0, 2, "< 3/3 >"));   /* and again: page 3 */
    CHECK(page_after(4, 0, 0, "< 1/3 >"));   /* Right round the four: still page 1 */
    CHECK(page_after(0, 4, 0, "< 1/3 >"));
    const Rig on = footer_walk(2, 0, 1, 1);
    CHECK(lit_alone(&on, 2));   /* on page 2 the right triangle is still the one lit */
    CHECK_EQ_INT(on.fake.saves, 0);
    CHECK_EQ_INT(footer_walk(0, 0, 1, 0).fake.saves, 1);   /* Return on Done saves */
    CHECK_EQ_INT(footer_walk(3, 0, 1, 0).fake.saves, 0);   /* Return on Cancel does not */
}

/* Up from Cancel is the right triangle, then the left one, then Done; Return on a triangle saves nothing */
static void test_up_from_cancel_passes_the_indicator(void)
{
    Rig r;
    int keys[96];
    int n = 0;
    for (int i = 0; i < 3; i++) keys[n++] = PAGE_DOWN;
    keys[n++] = UP;      /* Up from the first row: Cancel */
    keys[n++] = UP;      /* the right triangle */
    keys[n++] = ENTER;   /* page 2 */
    keys[n++] = UP;      /* the left triangle */
    keys[n++] = UP;      /* Done of page 2 */
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "< 2/3 >"));
    CHECK_EQ_INT(r.fake.saves, 1);

    Rig q;
    n = 0;
    for (int i = 0; i < 3; i++) keys[n++] = PAGE_DOWN;
    keys[n++] = UP;
    keys[n++] = UP;
    keys[n++] = UP;
    keys[n++] = ENTER;   /* on the left triangle Return turns back to page 3 */
    keys[n++] = ESCAPE;
    setup(&q);
    run(&q, keys, n);
    CHECK(shown(&q.fake, "< 3/3 >"));
    CHECK_EQ_INT(q.fake.saves, 0);
}

/* the pointer moved onto the other triangle while the keys are on one lights the pointer's, alone */
static void test_the_pointer_takes_the_keys_triangle(void)
{
    Rig r;
    int keys[96];
    int n = 0;
    for (int i = 0; i < 3; i++) keys[n++] = PAGE_DOWN;
    n = downs(keys, n, ROWS_P1 - 1);
    keys[n++] = RIGHT;                          /* the left triangle */
    keys[n++] = AT(NAV_RIGHT_X, BUTTONS_Y);     /* the pointer to the right one */
    keys[n++] = IDLE;
    keys[n++] = ESCAPE;
    setup(&r);
    r.fake.with_arrows = 1;
    run(&r, keys, n);
    CHECK(lit_alone(&r, 2));
}

/* a held row (dimmed, with its reason) is not a place the focus can be: at unlock level 2 the Warrior Player Car is the level's, so Down goes
 * from Turbo mode to Lunar Gravity past it, and Up comes back past it; the row stays dimmed throughout */
static void test_the_keys_go_past_a_held_row(void)
{
    Rig r;
    const int down[] = { DOWN, DOWN, DOWN, DOWN, ESCAPE };   /* Explode, Nitro, Turbo, then past the Warrior Player Car */
    setup(&r);
    r.unlock = 2;
    run(&r, down, 5);
    CHECK_EQ_INT(style_in(&r.fake, "Lunar Gravity"), STYLE_YELLOW);
    CHECK_EQ_INT(style_in(&r.fake, "Warrior Player Car"), STYLE_DIM);
    const int up[] = { DOWN, DOWN, DOWN, DOWN, UP, ESCAPE };
    Rig back;
    setup(&back);
    back.unlock = 2;
    run(&back, up, 6);
    CHECK_EQ_INT(style_in(&back.fake, "Turbo mode"), STYLE_YELLOW);
    CHECK(!held_was_lit(&back.fake));
}

/* the pointer on a held row lights nothing: no selection, and a Return there does nothing (no row is on it) */
static void test_the_pointer_on_a_held_row_lights_nothing(void)
{
    Rig r;
    const int keys[] = { AT(ROW_X, WARRIOR_Y), IDLE, ESCAPE };
    setup(&r);
    r.unlock = 2;
    run(&r, keys, 3);
    CHECK_EQ_INT(lit_words(&r.fake), 0);
    CHECK_EQ_INT(style_in(&r.fake, "Warrior Player Car"), STYLE_DIM);
}

/* the first key lights the first row that can change: with a host's rules the cheats are the host's, so it is not Explode mode */
static void test_the_first_key_skips_a_held_first_row(void)
{
    static SessionRules host;
    Rig r;
    const int keys[] = { DOWN, ESCAPE };
    memset(&host, 0, sizeof host);
    setup(&r);
    r.host_game = 1;
    r.host = &host;
    run(&r, keys, 2);
    CHECK_EQ_INT(style_in(&r.fake, "Explode mode"), STYLE_DIM);
    CHECK(!held_was_lit(&r.fake));
    CHECK(lit_words(&r.fake) > 0);   /* a row can still be lit */
}

int main(void)
{
    test_one_held_down_moves_one_row();
    test_quick_taps_each_move_a_row();
    test_one_held_page_down_turns_one_page();
    test_the_keys_go_past_a_held_row();
    test_the_pointer_on_a_held_row_lights_nothing();
    test_the_first_key_skips_a_held_first_row();
    test_the_buttons_are_on_the_up_down_carousel();
    test_the_footer_keys_light_one_item_at_a_time();
    test_return_on_a_triangle_turns_its_way();
    test_the_pointer_takes_the_keys_triangle();
    test_up_from_cancel_passes_the_indicator();
    test_nothing_is_lit_with_the_pointer_on_nothing();
    test_the_row_under_the_pointer_is_lit();
    test_the_pointer_off_the_rows_selects_nothing();
    test_the_first_key_lights_the_first_row_only();
    test_a_click_acts_on_the_row_under_it();
    test_a_click_on_nothing_does_nothing();
    test_the_page_indicator_lights_alone();
    test_a_click_on_the_indicator_only_turns();
    test_the_left_triangle_turns_back();
    test_the_triangles_wrap_round();
    return TEST_REPORT();
}

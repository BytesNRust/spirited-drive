/* The EXTRAS screen (extras_menu.c), split from test_extras_menu.c: where the selection comes from. The pointer's is
 * what is under it and nothing else, the keys' starts at the first row, a click acts on what it is on. The screen is
 * a hub of sub-screens, so a test of a sub-screen's rows first opens the Cheats one (DOWN lights the hub's first
 * row, Return opens it). Same rig (extras_rig.h). */
#include "extras_rig.h"

/* the places in the screen's 640x480: the hub's rows sit 24 apart from y 108 (Cheats), a sub-screen's 20 apart from y 112 (Explode), the buttons
 * share the band at the bottom, and the title band above the rows is on nothing */
enum { ROW_X = 56, EXPLODE_Y = 122, NITRO_Y = 142, WARRIOR_Y = 182, HUB_CHEATS_Y = 118, HUB_DRIVING_Y = 166, BUTTONS_Y = 454, DONE_X = 60,
       CANCEL_X = 560, NOWHERE_X = 600, NOWHERE_Y = 30 };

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
    CHECK(shown(&r.fake, "Cheats"));
    CHECK_EQ_INT(style_in(&r.fake, "Cheats"), STYLE_CREAM);
    CHECK_EQ_INT(lit_words(&r.fake), 0);
}

/* opened with the pointer on a hub row, that row is the selection, and the first row is not */
static void test_the_row_under_the_pointer_is_lit(void)
{
    Rig r;
    const int keys[] = { AT(ROW_X, HUB_DRIVING_Y), IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 3);
    CHECK_EQ_INT(style_in(&r.fake, "Driving"), STYLE_YELLOW);
    CHECK_EQ_INT(style_in(&r.fake, "Cheats"), STYLE_CREAM);
}

/* on a sub-screen too: the row under the pointer */
static void test_the_row_under_the_pointer_is_lit_on_a_screen(void)
{
    Rig r;
    const int keys[] = { DOWN, ENTER, AT(ROW_X, WARRIOR_Y), IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 5);
    CHECK_EQ_INT(style_in(&r.fake, "Warrior Player Car"), STYLE_YELLOW);
    CHECK_EQ_INT(style_in(&r.fake, "Explode mode"), STYLE_CREAM);
}

/* the pointer moved off the rows onto nothing takes the selection with it */
static void test_the_pointer_off_the_rows_selects_nothing(void)
{
    Rig r;
    const int keys[] = { DOWN, ENTER, AT(ROW_X, WARRIOR_Y), IDLE, AT(NOWHERE_X, NOWHERE_Y), IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 7);
    CHECK_EQ_INT(lit_words(&r.fake), 0);
}

/* the keys start at the first row: the first one lights it and changes nothing, even Right */
static void test_the_first_key_lights_the_first_row_only(void)
{
    Rig r;
    const int keys[] = { RIGHT, IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 3);
    CHECK_EQ_INT(style_in(&r.fake, "Cheats"), STYLE_YELLOW);

    Rig sub;
    const int onto[] = { DOWN, ENTER, ESCAPE };   /* a sub-screen opens with its first row lit */
    setup(&sub);
    run(&sub, onto, 3);
    CHECK_EQ_INT(style_in(&sub.fake, "Explode mode"), STYLE_YELLOW);

    Rig saved;
    int script[48];
    int n = 0;
    script[n++] = RIGHT;                                  /* the first row lit, nothing changed */
    n = downs(script, n, EXTRAS_HUB_ROWS);                /* the hub's Done */
    script[n++] = ENTER;
    setup(&saved);
    run(&saved, script, n);
    CHECK_EQ_INT(saved.fake.saves, 1);
    CHECK_EQ_INT(saved.fake.saved.explode, port_extras_defaults().explode);
}

/* a click acts on what is under the pointer: on a sub-screen row it changes that row, on Done it goes back to the hub, on the hub's Done it saves */
static void test_a_click_acts_on_the_row_under_it(void)
{
    Rig r;
    const int keys[] = { AT(ROW_X, HUB_CHEATS_Y), CLICK, IDLE, AT(ROW_X, EXPLODE_Y), CLICK, IDLE,
                         AT(DONE_X, BUTTONS_Y), CLICK, IDLE, AT(DONE_X, BUTTONS_Y), CLICK, IDLE };
    setup(&r);
    const int before = r.e.explode;
    run(&r, keys, 12);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.fake.saved.explode, !before);
}

/* a click with the pointer on nothing does nothing, though the keys had a row selected before the pointer moved */
static void test_a_click_on_nothing_does_nothing(void)
{
    Rig r;
    int keys[48];
    int n = 0;
    keys[n++] = DOWN, keys[n++] = ENTER, keys[n++] = DOWN;   /* the keys on Nitro */
    keys[n++] = AT(NOWHERE_X, NOWHERE_Y), keys[n++] = CLICK, keys[n++] = IDLE;
    keys[n++] = DOWN;                                        /* the first row again, Explode (the wake) */
    keys[n++] = ESCAPE;                                      /* back to the hub */
    n = downs(keys, n, EXTRAS_HUB_ROWS);                     /* its Done */
    keys[n++] = ENTER;
    setup(&r);
    const PortExtras input = r.e;
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.fake.saved.nitro, input.nitro);
    CHECK_EQ_INT(r.fake.saved.explode, input.explode);
}

/* a key a hand holds for a moment (the key reads down on 5 loops in a row, 10 ms each, longer than a frame) is one
 * press, after the screen has sat a while with nothing pressed. The Down inside the sub-screen moves from Explode to Nitro;
 * read twice, each would go on one row more and end on Turbo */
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
    keys[n++] = ENTER;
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
    keys[n++] = ENTER, keys[n++] = IDLE;
    for (int i = 0; i < 2; i++) keys[n++] = DOWN, keys[n++] = IDLE;   /* 20 ms apart */
    keys[n++] = ESCAPE;
    setup(&r);
    r.fake.hold = 1;
    r.fake.clock_ms = 2000;
    run(&r, keys, n);
    CHECK_EQ_INT(style_in(&r.fake, "Turbo mode"), STYLE_YELLOW);
}

/* Page Down turns no page: there are none */
static void test_page_down_does_nothing(void)
{
    Rig r;
    const int keys[] = { DOWN, PAGE_DOWN, PAGE_DOWN, ESCAPE };
    setup(&r);
    run(&r, keys, 4);
    CHECK_EQ_INT(style_in(&r.fake, "Cheats"), STYLE_YELLOW);
    CHECK(shown(&r.fake, "Miscellaneous"));
    CHECK(!shown(&r.fake, "Explode mode"));
}

/* the buttons are on the carousel: on a sub-screen and on the hub Down runs the rows, then Done, then Cancel, then round to the first
 * row, and Up climbs back the same way. Told apart by what Return does on the button: on the hub Done saves, Cancel does not */
static int hub_saves(int downs_from_first, int ups_from_first, int left)
{
    Rig r;
    int keys[96];
    int n = 0;
    keys[n++] = DOWN;   /* the first row lit */
    n = downs(keys, n, downs_from_first);
    for (int i = 0; i < ups_from_first; i++) keys[n++] = UP;
    for (int i = 0; i < left; i++) keys[n++] = LEFT;
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    return r.fake.saves;
}

static void test_the_hub_buttons_are_on_the_up_down_carousel(void)
{
    CHECK_EQ_INT(hub_saves(EXTRAS_HUB_ROWS, 0, 0), 1);        /* Down past the eight rows: Done */
    CHECK_EQ_INT(hub_saves(EXTRAS_HUB_ROWS + 1, 0, 0), 0);    /* one more: Cancel */
    CHECK_EQ_INT(hub_saves(EXTRAS_HUB_ROWS + 1, 0, 1), 1);    /* Cancel, Left: Done */
    CHECK_EQ_INT(hub_saves(EXTRAS_HUB_ROWS, 0, 1), 0);        /* Done, Left: Cancel (they swap) */
    CHECK_EQ_INT(hub_saves(0, 1, 0), 0);                      /* Up from the first row: Cancel */
    CHECK_EQ_INT(hub_saves(0, 2, 0), 1);                      /* and Up again: Done */
}

/* a sub-screen's Done keeps its rows and goes back to the hub, its Cancel puts them back; neither saves */
static void test_a_screens_buttons_go_back_to_the_hub(void)
{
    for (int cancel = 0; cancel < 2; cancel++) {
        Rig r;
        int keys[48];
        int n = 0;
        keys[n++] = DOWN, keys[n++] = ENTER;
        keys[n++] = SPACE;                                   /* Explode flips */
        n = downs(keys, n, EXTRAS_SCREEN[SCREEN_CHEATS].count + cancel);
        keys[n++] = ENTER;                                   /* Done or Cancel: back at the hub */
        keys[n++] = ESCAPE;                                  /* the hub's Escape leaves with nothing saved */
        setup(&r);
        const int before = r.e.explode;
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saves, 0);
        CHECK_EQ_INT(r.e.explode, before);   /* the visit left the input as it came */
    }
    Rig kept;
    int keys[48];
    int n = 0;
    keys[n++] = DOWN, keys[n++] = ENTER, keys[n++] = SPACE;
    n = downs(keys, n, EXTRAS_SCREEN[SCREEN_CHEATS].count);
    keys[n++] = ENTER;                                       /* Done: kept */
    n = downs(keys, n, EXTRAS_HUB_ROWS - SCREEN_CHEATS);     /* the hub's Done */
    keys[n++] = ENTER;
    setup(&kept);
    const int before = kept.e.explode;
    run(&kept, keys, n);
    CHECK_EQ_INT(kept.fake.saves, 1);
    CHECK_EQ_INT(kept.fake.saved.explode, !before);
}

/* Escape on a sub-screen is its Cancel: its changes go and the hub shows; a second Escape leaves, saving nothing */
static void test_escape_on_a_screen_goes_back_and_undoes_it(void)
{
    Rig r;
    int keys[48];
    int n = 0;
    keys[n++] = DOWN, keys[n++] = ENTER, keys[n++] = SPACE;   /* Explode flips */
    keys[n++] = ESCAPE;                                       /* the sub-screen's Cancel: back at the hub, Cheats lit */
    keys[n++] = DOWN, keys[n++] = ENTER;                      /* open the same screen again: Explode is as it was */
    keys[n++] = SPACE, keys[n++] = SPACE;                     /* and the hub's Done now: the visit has no change */
    keys[n++] = ESCAPE;
    keys[n++] = DOWN, keys[n++] = DOWN, keys[n++] = DOWN, keys[n++] = DOWN, keys[n++] = DOWN, keys[n++] = DOWN, keys[n++] = DOWN, keys[n++] = DOWN;
    keys[n++] = ENTER;
    setup(&r);
    const int before = r.e.explode;
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saved.explode, before);
}

/* a held row (dimmed, with its reason) is not a place the focus can be: at unlock level 2 the Warrior Player Car is the level's, so Down goes
 * from Turbo mode to Lunar Gravity past it, and Up comes back past it; the row stays dimmed throughout */
static void test_the_keys_go_past_a_held_row(void)
{
    Rig r;
    const int down[] = { DOWN, ENTER, DOWN, DOWN, DOWN, ESCAPE };   /* Explode, Nitro, Turbo, then past the Warrior Player Car */
    setup(&r);
    r.unlock = 2;
    run(&r, down, 6);
    CHECK_EQ_INT(style_in(&r.fake, "Lunar Gravity"), STYLE_YELLOW);
    CHECK_EQ_INT(style_in(&r.fake, "Warrior Player Car"), STYLE_DIM);
    const int up[] = { DOWN, ENTER, DOWN, DOWN, DOWN, UP, ESCAPE };
    Rig back;
    setup(&back);
    back.unlock = 2;
    run(&back, up, 7);
    CHECK_EQ_INT(style_in(&back.fake, "Turbo mode"), STYLE_YELLOW);
    CHECK(!held_was_lit(&back.fake));
}

/* the pointer on a held row lights nothing: no selection, and a Return there does nothing (no row is on it) */
static void test_the_pointer_on_a_held_row_lights_nothing(void)
{
    Rig r;
    const int keys[] = { DOWN, ENTER, AT(ROW_X, WARRIOR_Y), IDLE, ESCAPE };
    setup(&r);
    r.unlock = 2;
    run(&r, keys, 5);
    CHECK_EQ_INT(lit_words(&r.fake), 0);
    CHECK_EQ_INT(style_in(&r.fake, "Warrior Player Car"), STYLE_DIM);
}

/* a sub-screen opens on its first row that can change: with a host's rules the cheats are the host's, so the selection is not on Explode mode (here every cheat is, so none is lit) */
static void test_a_screen_opens_past_a_held_first_row(void)
{
    static SessionRules host;
    Rig r;
    const int keys[] = { DOWN, ENTER, ESCAPE };
    memset(&host, 0, sizeof host);
    setup(&r);
    r.host_game = 1;
    r.host = &host;
    run(&r, keys, 3);
    CHECK_EQ_INT(style_in(&r.fake, "Explode mode"), STYLE_DIM);
    CHECK(!held_was_lit(&r.fake));
    CHECK_EQ_INT(lit_words(&r.fake), 0);   /* every cheat is the host's: nothing on this screen can be lit */
}

/* back from a sub-screen the hub has the selection on the row that opened it (Controls' hub does), the pointer with it */
static void test_the_hub_remembers_the_screen_it_came_from(void)
{
    Rig r;
    const int keys[] = { DOWN, DOWN, DOWN, ENTER, ESCAPE, LEFT, ESCAPE };   /* Driving, in and out, the hub redrawn on LEFT, then out */
    setup(&r);
    run(&r, keys, 7);
    CHECK_EQ_INT(style_in(&r.fake, "Driving"), STYLE_YELLOW);
    CHECK_EQ_INT(style_in(&r.fake, "Cheats"), STYLE_CREAM);   /* and no other row */
    CHECK_EQ_INT(style_in(&r.fake, "Miscellaneous"), STYLE_CREAM);
}

int main(void)
{
    test_one_held_down_moves_one_row();
    test_quick_taps_each_move_a_row();
    test_page_down_does_nothing();
    test_the_keys_go_past_a_held_row();
    test_the_pointer_on_a_held_row_lights_nothing();
    test_a_screen_opens_past_a_held_first_row();
    test_the_hub_buttons_are_on_the_up_down_carousel();
    test_a_screens_buttons_go_back_to_the_hub();
    test_escape_on_a_screen_goes_back_and_undoes_it();
    test_nothing_is_lit_with_the_pointer_on_nothing();
    test_the_row_under_the_pointer_is_lit();
    test_the_row_under_the_pointer_is_lit_on_a_screen();
    test_the_pointer_off_the_rows_selects_nothing();
    test_the_first_key_lights_the_first_row_only();
    test_a_click_acts_on_the_row_under_it();
    test_a_click_on_nothing_does_nothing();
        test_the_hub_remembers_the_screen_it_came_from();
    return TEST_REPORT();
}

/* The EXTRAS screen (extras_menu.c), split from test_extras_menu.c: the hub and the sub-screens' layout, the title and the subtitle, the
 * rows under them, and the words drawn through the smooth op or without it. Same rig (extras_rig.h). */
#include "extras_rig.h"

/* the hub: five sub-screens one pitch (24) apart from the same top, then a gap, then the three actions */
static void test_the_hub_lists_its_rows_in_order(void)
{
    Rig r;
    const int keys[] = { ESCAPE };
    setup(&r);
    run(&r, keys, 1);
    for (int i = 0; i < EXTRAS_SCREENS; i++) CHECK(shown(&r.fake, EXTRAS_SCREEN[i].name));
    for (int i = 1; i < EXTRAS_SCREENS; i++)
        CHECK_EQ_INT(y_in(&r.fake, EXTRAS_SCREEN[i].name) - y_in(&r.fake, EXTRAS_SCREEN[i - 1].name), 24);
    CHECK(y_in(&r.fake, "Open the log folder") - y_in(&r.fake, EXTRAS_SCREEN[EXTRAS_SCREENS - 1].name) > 24);   /* the actions are apart */
    CHECK_EQ_INT(y_in(&r.fake, "Star us on GitHub") - y_in(&r.fake, "Open the log folder"), 24);
    CHECK_EQ_INT(y_in(&r.fake, "Restore profile defaults") - y_in(&r.fake, "Star us on GitHub"), 48);   /* a blank row above Restore */
}

/* the rows' own words are not on the hub, and a sub-screen's name is its subtitle: its rows are the table's */
static void test_a_screen_has_its_subtitle_and_rows(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_UNITS);
    keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Customize Spirited Drive"));
    CHECK(shown(&r.fake, "Driving"));
    CHECK(shown(&r.fake, "Speed units"));
    CHECK(!shown(&r.fake, "Cheats"));
    CHECK(y_in(&r.fake, "Speed units") > y_in(&r.fake, "Driving"));
}

/* the rows are one pitch apart on a sub-screen, in the table's order, from the same top on every screen */
static void test_the_rows_sit_one_pitch_apart(void)
{
    const char *const FIRST[EXTRAS_SCREENS] = { "Explode mode", "Warrior Rival Car", "Speed units", "Bumper view mirror", "Start Screen" };
    for (int screen = 0; screen < EXTRAS_SCREENS; screen++) {
        Rig r;
        int keys[48];
        int n = keys_to_row(keys, EXTRAS_SCREEN[screen].rows[0]);
        keys[n++] = ESCAPE;
        setup(&r);
        run(&r, keys, n);
        CHECK_EQ_INT(y_in(&r.fake, FIRST[screen]), 112);
    }
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_EXPLODE);
    keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(y_in(&r.fake, "Nitro mode") - y_in(&r.fake, "Explode mode"), PITCH);
    CHECK(y_in(&r.fake, "Explode mode") < y_in(&r.fake, "Warrior Player Car"));
    CHECK(y_in(&r.fake, "Warrior Player Car") < y_in(&r.fake, "Lunar Gravity"));
}

/* Every screen fits between the title and the DONE/CANCEL band without covering either: the last row's text has to end above the
 * background's own buttons (430), and the first row has to start below the title. */
static void test_a_screen_fits_between_the_title_and_the_buttons(void)
{
    enum { TITLE_BOTTOM = 96, BUTTONS_TOP = 430 };
    const char *const LAST[EXTRAS_SCREENS] = { "Lunar Gravity", "Body shine", "Police car", "360 Camera", "Statistics" };
    for (int screen = 0; screen < EXTRAS_SCREENS; screen++) {
        Rig r;
        int keys[48];
        int n = keys_to_row(keys, EXTRAS_SCREEN[screen].rows[0]);
        keys[n++] = ESCAPE;
        setup(&r);
        run(&r, keys, n);
        CHECK(y_in(&r.fake, EXTRAS_SCREEN[screen].name) < TITLE_BOTTOM + 40);   /* the subtitle is under the title, right-aligned */
        CHECK(y_in(&r.fake, LAST[screen]) + LINE < BUTTONS_TOP);
    }
    Rig hub;
    const int keys[] = { ESCAPE };
    setup(&hub);
    run(&hub, keys, 1);
    CHECK(y_in(&hub.fake, "Cheats") >= TITLE_BOTTOM);
    CHECK(y_in(&hub.fake, "Restore profile defaults") + LINE < BUTTONS_TOP);
}

/* port: the screen names itself, in the words the player just clicked in Game Mode and Options. It sits on the band's
 * the clean background leaves the burnt-in title in, so it reads as that title. */
static void test_the_screen_is_titled_customize_game(void)
{
    Rig r;
    const int keys[] = { ESCAPE };
    setup(&r);
    run(&r, keys, 1);
    CHECK(shown(&r.fake, "Customize Spirited Drive"));
}

/* port: the title in the original screens' look, through its own op (red, at their size), not as a row */
static void test_the_title_goes_through_the_title_op(void)
{
    Rig r;
    const int keys[] = { ESCAPE };
    setup(&r);
    run(&r, keys, 1);
    CHECK(r.fake.titles > 0);
    CHECK_EQ_INT(style_in(&r.fake, "Customize Spirited Drive"), 2);
}

/* port: the words go through the screen's smooth draw (the menu art's letters); only the title has its own op. Every redraw repaints the
 * whole page first, so nothing has to be put back under them. */
static void test_text_is_drawn_over_the_background(void)
{
    Rig r;
    const int keys[] = { ESCAPE };
    setup(&r);
    run(&r, keys, 1);
    CHECK(r.fake.smooth_draws > 0);
    CHECK_EQ_INT(r.fake.smooth_draws + r.fake.titles, r.fake.drawn_count);
}

/* port: without a smooth op to call the screen still draws every word, the way the original's rows do. */
static void test_rows_are_drawn_without_a_smooth_op(void)
{
    Rig r;
    const int keys[] = { ESCAPE };
    setup(&r);
    run_with(&r, keys, 1, NULL);
    CHECK_EQ_INT(r.fake.smooth_draws, 0);
    CHECK(shown(&r.fake, "Cheats"));
    CHECK(shown(&r.fake, "Open the log folder"));
}

/* port: Miscellaneous: the rows one pitch apart, a blank line before Statistics, a small line of the pitch under it and one under New usage ID, never the selection:
 * Down from Statistics lands on New usage ID. The screen ends above DONE/CANCEL. */
static void test_miscellaneous_has_the_statistics_lines(void)
{
    enum { BUTTONS_TOP = 430 };
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_STATISTICS);
    keys[n++] = DOWN;                                    /* Statistics to the next row */
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run(&r, keys, n);
    CHECK_EQ_INT(style_in(&r.fake, "Statistics"), STYLE_CREAM);
    static const char *const MISC[] = { "Start Screen", "Intro video", "Card badges (track, car)", "On-screen keyboard", "VHS replay", "VHS replay display", "Statistics" };
    for (int i = 1; i < 6; i++) CHECK_EQ_INT(y_in(&r.fake, MISC[i]) - y_in(&r.fake, MISC[i - 1]), PITCH);
    CHECK_EQ_INT(y_in(&r.fake, "Statistics") - y_in(&r.fake, "VHS replay display"), 2 * PITCH);   /* a blank line: two groups */
    CHECK_EQ_INT(y_in(&r.fake, "New usage ID") - y_in(&r.fake, "Statistics"), 2 * PITCH);   /* the line under Statistics */
    CHECK(y_in(&r.fake, "New usage ID") + 2 * PITCH <= BUTTONS_TOP);
}

int main(void)
{
    test_the_hub_lists_its_rows_in_order();
    test_a_screen_has_its_subtitle_and_rows();
    test_the_rows_sit_one_pitch_apart();
    test_a_screen_fits_between_the_title_and_the_buttons();
    test_the_screen_is_titled_customize_game();
    test_the_title_goes_through_the_title_op();
    test_text_is_drawn_over_the_background();
    test_rows_are_drawn_without_a_smooth_op();
    test_miscellaneous_has_the_statistics_lines();
    return TEST_REPORT();
}

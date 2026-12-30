/* The EXTRAS screen (extras_menu.c): two pages of switches driven from config.cfg and to it on Done. The plan's steps
 * are exercised with fake ops and a key script, the same shape as test_graphics_plus.c. */
#include "extras_rig.h"
#include "game/race/car_registry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Mirror, Rally and Lost Vegas are no rows: they come from the Unlock Level, as in the exe */
static void test_no_variant_rows(void)
{
    Rig r;
    int keys[16];
    int n = 0;
    keys[n++] = DOWN;
    n = downs(keys, n, SCREEN_UNLOCKS);
    keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    r.unlock = 2;
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Lunar Springs Track"));
    CHECK(!shown(&r.fake, "Mirror track mode"));
    CHECK(!shown(&r.fake, "Rally track mode"));
    CHECK(!shown(&r.fake, "Lost Vegas Track"));
}

/* Escape restores the input PortExtras */
static void test_escape_restores_input(void)
{
    Rig r;
    const int keys[] = { DOWN, SPACE, DOWN, SPACE, DOWN, SPACE, ESCAPE };  /* to Explode, toggle off it, Nitro, Turbo and quit */
    setup(&r);
    r.e.explode = 1;
    r.e.nitro = 1;
    r.e.turbo = 1;
    run(&r, keys, 7);
    CHECK_EQ_INT(r.e.explode, 1);
    CHECK_EQ_INT(r.e.nitro, 1);
    CHECK_EQ_INT(r.e.turbo, 1);
}

/* a hub row opens its sub-screen: Driving shows its rows, with its name as the subtitle */
static void test_a_hub_row_opens_its_screen(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_UNITS);
    keys[n++] = ESCAPE;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Driving"));
    CHECK(shown(&r.fake, "Speed units"));
    CHECK(!shown(&r.fake, "Explode mode"));
}

/* Warrior Player Car (CHEATS, page 1) and Start changed, Done saves them; Start Screen is the Miscellaneous row */
static void test_page_two_switches_saved(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_WARRIOR);                 /* Warrior Player Car */
    keys[n++] = ENTER;                                     /* on */
    n = downs(keys, n, downs_to_done(ROW_WARRIOR));        /* the Cheats screen's Done */
    keys[n++] = ENTER;                                     /* back at the hub, on Cheats */
    n = downs(keys, n, SCREEN_MISC - SCREEN_CHEATS);       /* Miscellaneous */
    keys[n++] = ENTER;                                     /* open, on its first row, Start Screen */
    for (int i = 0; i < 3; i++) keys[n++] = LEFT;          /* Start's three values, round back to Game Mode */
    n = finish_downs(keys, n, ROW_START);          /* down to Done */
    keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 3);   /* each Done saves */
    CHECK_EQ_INT(r.fake.saved.warrior, 1);
    CHECK_EQ_INT((int)r.fake.saved.start, START_GAME_MODE);
}

/* port (2026-12-10): Start Screen's values are Single player, Multiplayer and Game Mode, in that order (the file's names stay central, network, game_mode) */
static void test_start_screen_values(void)
{
    static const struct { int rights; const char *word; StartScreen saved; } CASES[] = {
        { 1, "Multiplayer", START_NETWORK }, { 2, "Single player", START_CENTRAL }, { 0, "Game Mode", START_GAME_MODE } };
    for (int c = 0; c < 3; c++) {
        Rig r;
        int keys[48];
        int n = keys_to_row(keys, ROW_START);
        for (int i = 0; i < CASES[c].rights; i++) keys[n++] = LEFT;
        n = finish_downs(keys, n, ROW_START);
        keys[n++] = ENTER;
        setup(&r);
        run(&r, keys, n);
        CHECK_EQ_INT((int)r.fake.saved.start, (int)CASES[c].saved);
        if (CASES[c].rights > 0) CHECK(shown(&r.fake, CASES[c].word));
    }
}

/* Unlock Level 1 or more gives the Warrior as the exe does (extras_apply.c's settle): the row shows that, dimmed and
 * with its reason, and a toggle does not turn it off behind the player's back */
static void test_warrior_row_is_fixed_by_the_level(void)
{
    Rig r;
    int keys[48];
    hold_level(1);                                           /* the Warrior Player Car and Lunar Springs Track are held at level 1 */
    int n = keys_to_row(keys, ROW_NITRO);
    keys[n++] = SPACE;                                       /* tries to turn Nitro on: the keys went past the held rows, they are not under it */
    n = finish_downs(keys, n, ROW_NITRO);
    keys[n++] = ENTER;
    setup(&r);
    r.unlock = 1;
    r.e.warrior = 0;
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK_EQ_INT(r.fake.saved.warrior, 0);                   /* the player's switch is untouched */
    CHECK(shown(&r.fake, "On (level)"));
    CHECK_EQ_INT(style_in(&r.fake, "On (level)"), STYLE_DIM);
    CHECK(!held_was_lit(&r.fake));                           /* and no key lit it on the way */
}

/* at level 0 the row is an ordinary switch */
static void test_warrior_row_toggles_at_level_zero(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_WARRIOR);
    keys[n++] = SPACE;
    n = finish_downs(keys, n, ROW_WARRIOR);
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saved.warrior, 1);
    CHECK(!shown(&r.fake, "On (level)"));
}

/* The three settings that moved to the port's own Graphics screen are not here any more. */
static void test_the_graphics_settings_are_gone(void)
{
    Rig r;
    /* page 2 on Intro video and turn it on; Down to Done */
    int keys[48];
    int n = keys_to_row(keys, ROW_MOVIES);
    keys[n++] = RIGHT;                                     /* off: no movies */
    n = finish_downs(keys, n, ROW_MOVIES), keys[n++] = ENTER;   /* down to Done, save */
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Intro video"));
    CHECK(!shown(&r.fake, "Modern 3D"));
    CHECK(!shown(&r.fake, "Texture Filter"));
    CHECK(!shown(&r.fake, "Fog"));
    CHECK_EQ_INT(r.fake.saved.no_movies, 1);
}

/* every switch is on one sub-screen and every sub-screen shows exactly its table's rows: open each, and the words are the rows' */
static void test_every_screen_shows_its_rows(void)
{
    const char *const LABELS[EXTRAS_ROWS] = {
        "Explode mode", "Nitro mode", "Turbo mode", "No flip on crash", "Warrior Player Car", "Lunar Gravity", "Warrior Rival Car", "Lunar Springs Track",
        "Unlock Level", "Car Colours", "Body shine", "Particle effects", "Speed units", "No driving assists", "Dash view mirrors", "Bumper view mirror", "Exterior views police radar", "Police radar beep",
        "Replay cameras in race mode", "Rival car markers", "3D render stats", "Right panel", "Rev counter gauge", "Pedal and steering gauges", "360 Camera", "Ghost car", "Difficulty", "Traffic", "Police", "Police car", "Traffic",
        "Start Screen", "Intro video", "Card badges (track, car)", "On-screen keyboard", "VHS replay", "VHS replay display", "Open the log folder", "Star us on GitHub",
        "Restore profile defaults", "Statistics", "New usage ID" };
    int seen[EXTRAS_ROWS] = { 0 };
    for (int screen = 0; screen < EXTRAS_SCREENS; screen++) {
        Rig r;
        int keys[48];
        int n = keys_to_row(keys, EXTRAS_SCREEN[screen].rows[0]);
        keys[n++] = ESCAPE;
        setup(&r);
        run(&r, keys, n);
        CHECK(shown(&r.fake, EXTRAS_SCREEN[screen].name));
        for (int i = 0; i < EXTRAS_SCREEN[screen].count; i++) {
            const int row = EXTRAS_SCREEN[screen].rows[i];
            CHECK(shown(&r.fake, LABELS[row]));
            seen[row]++;
        }
    }
    seen[ROW_LOG_FOLDER]++, seen[ROW_STAR]++, seen[ROW_RESET]++;   /* the hub's own */
    for (int row = 0; row < EXTRAS_ROWS; row++) CHECK_EQ_INT(seen[row], 1);
}

/* the hub lists the five screens and the three actions, and no pager */
static void test_the_hub_lists_screens_and_actions(void)
{
    Rig r;
    const int keys[] = { IDLE, ESCAPE };
    setup(&r);
    run(&r, keys, 2);
    for (int i = 0; i < EXTRAS_SCREENS; i++) CHECK(shown(&r.fake, EXTRAS_SCREEN[i].name));
    CHECK(shown(&r.fake, "Open the log folder"));
    CHECK(shown(&r.fake, "Star us on GitHub"));
    CHECK(shown(&r.fake, "Restore profile defaults"));
    int star = 0, restore = 0;   /* Restore stands apart from the other actions, a blank row above it */
    for (int i = 0; i < r.fake.drawn_count; i++) {
        if (strcmp(r.fake.drawn[i], "Star us on GitHub") == 0) star = r.fake.y_of[i];
        if (strcmp(r.fake.drawn[i], "Restore profile defaults") == 0) restore = r.fake.y_of[i];
    }
    CHECK_EQ_INT(restore - star, 48);
    CHECK(!shown(&r.fake, "< 1/3 >"));
    CHECK(!shown(&r.fake, "Explode mode"));
}

/* port: Car Colours is the last row of Unlocks & mods (page 1): Enter turns it on, and Done saves it, the rest as it was */
static void test_second_livery_row_is_saved_on_done(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_EXTRA_LIVERY);
    keys[n++] = ENTER;                                     /* on */
    n = finish_downs(keys, n, ROW_EXTRA_LIVERY);     /* down to Done */
    keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK_EQ_INT(r.fake.saved.extra_liveries, 1);
    CHECK_EQ_INT(r.fake.saved.no_movies, 0);
}

/* port: Body shine, the row after Car colours: from Full here, Right steps Full -> Off -> Soft, Done saves it */
static void test_body_shine_row_cycles_and_saves(void)
{
    static const struct { int rights, saved; const char *word; } CASES[] = { { 1, PAINT_SHINE_OFF, "Off" }, { 2, PAINT_SHINE_SOFT, "Soft" }, { 3, PAINT_SHINE_FULL, "Full" } };
    for (int c = 0; c < 3; c++) {
        Rig r;
        int keys[48] = {0};
        int n = keys_to_row(keys, ROW_BODY_SHINE);
        for (int i = 0; i < CASES[c].rights; i++) keys[n++] = RIGHT;
        n = finish_downs(keys, n, ROW_BODY_SHINE);
        keys[n++] = ENTER;
        setup(&r);
        r.e.paint_shine = PAINT_SHINE_FULL;
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saved.paint_shine, CASES[c].saved);
        CHECK(shown(&r.fake, "Body shine"));
        CHECK(shown(&r.fake, CASES[c].word));
    }
}

/* port: VHS replay display, the row after VHS replay: Right steps Always <-> Fades, Done saves it */
static void test_vhs_display_row_cycles_and_saves(void)
{
    static const struct { int rights, saved; const char *word; } CASES[] = { { 1, 1, "Fades" }, { 2, 0, "Always" } };
    for (int c = 0; c < 2; c++) {
        Rig r;
        int keys[48] = {0};
        int n = keys_to_row(keys, ROW_REPLAY_VHS_DISPLAY);
        for (int i = 0; i < CASES[c].rights; i++) keys[n++] = RIGHT;
        n = finish_downs(keys, n, ROW_REPLAY_VHS_DISPLAY);
        keys[n++] = ENTER;
        setup(&r);
        r.e.replay_vhs_display = 0;
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saved.replay_vhs_display, CASES[c].saved);
        CHECK(shown(&r.fake, "VHS replay display"));
        CHECK(shown(&r.fake, CASES[c].word));
    }
}

/* port: VHS replay, Miscellaneous' row after On-screen keyboard: Right steps Off -> Soft -> Full -> Off, Done saves it */
static void test_vhs_replay_row_cycles_and_saves(void)
{
    static const struct { int rights, saved; const char *word; } CASES[] = { { 1, VHS_LIGHT, "Soft" }, { 2, VHS_STRONG, "Full" }, { 3, VHS_OFF, "Off" } };
    for (int c = 0; c < 3; c++) {
        Rig r;
        int keys[48] = {0};
        int n = keys_to_row(keys, ROW_REPLAY_VHS);
        for (int i = 0; i < CASES[c].rights; i++) keys[n++] = RIGHT;
        n = finish_downs(keys, n, ROW_REPLAY_VHS);
        keys[n++] = ENTER;
        setup(&r);
        r.e.replay_vhs = VHS_OFF;
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saved.replay_vhs, CASES[c].saved);
        CHECK(shown(&r.fake, "VHS replay"));
        CHECK(shown(&r.fake, CASES[c].word));
    }
}

/* port: Particle effects, the row after Body shine: Original / Improved (port.cfg's picture keys, port_particles_set, carried by the glue) */
static void test_particle_effects_row_toggles_and_saves(void)
{
    static const struct { int from, saved; const char *word; } CASES[] = { { 0, 1, "Improved" }, { 1, 0, "Original" } };
    for (int c = 0; c < 2; c++) {
        Rig r;
        int keys[48] = {0};
        int n = keys_to_row(keys, ROW_PARTICLES);
        keys[n++] = RIGHT;
        n = finish_downs(keys, n, ROW_PARTICLES);
        keys[n++] = ENTER;
        setup(&r);
        r.e.particles = CASES[c].from;
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saved.particles, CASES[c].saved);
        CHECK(shown(&r.fake, "Particle effects"));
        CHECK(shown(&r.fake, CASES[c].word));
    }
}

/* #417: "Right panel" goes Map / Clear map, "Rev counter" Dial / Hidden on the Race screen, and Done saves them */
static void test_right_panel_and_rev_counter_rows(void)
{
    static const struct { int row; const char *label, *word; } CASES[] = { { ROW_DASH_BOX, "Right panel", "Clear map" }, { ROW_TACH, "Rev counter gauge", "Hidden" }, { ROW_PEDALS, "Pedal and steering gauges", "On" } };
    for (int c = 0; c < 3; c++) {
        Rig r;
        int keys[48] = {0};
        int n = keys_to_row(keys, CASES[c].row);
        keys[n++] = RIGHT;
        n = finish_downs(keys, n, CASES[c].row);
        keys[n++] = ENTER;
        setup(&r);
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saved.dash_box, c == 0 ? DASH_BOX_CLEAR : DASH_BOX_MAP);
        CHECK_EQ_INT(r.fake.saved.tach, c == 1 ? TACH_HIDDEN : TACH_DIAL);
        CHECK_EQ_INT(r.fake.saved.pedals_hud, c == 2);
        CHECK(shown(&r.fake, CASES[c].label));
        CHECK(shown(&r.fake, CASES[c].word));
    }
}

/* Mirrors: Inside only and Hidden; with the hidden switch (BYTES-829) also No reflection (the door mirrors with their glass plain) and All */
typedef struct { MirrorsShown from; int key; MirrorsShown saved; const char *word; } MirrorCase;
static void mirrors_row_cases(const MirrorCase *cases, int count)
{
    for (int c = 0; c < count; c++) {
        Rig r;
        int keys[48] = {0};
        int n = keys_to_row(keys, ROW_MIRRORS);
        keys[n++] = cases[c].key;
        n = finish_downs(keys, n, ROW_MIRRORS);
        keys[n++] = ENTER;
        setup(&r);
        r.e.mirrors = cases[c].from;
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saved.mirrors, cases[c].saved);
        CHECK(shown(&r.fake, "Dash view mirrors"));
        CHECK(shown(&r.fake, cases[c].word));
    }
}

static void test_mirrors_row_offers_inside_and_hidden(void)
{
    static const MirrorCase CASES[] = {
        { MIRRORS_INSIDE, RIGHT, MIRRORS_HIDDEN, "Hidden" }, { MIRRORS_INSIDE, LEFT, MIRRORS_HIDDEN, "Hidden" },
        { MIRRORS_HIDDEN, RIGHT, MIRRORS_INSIDE, "Inside only" }, { MIRRORS_HIDDEN, LEFT, MIRRORS_INSIDE, "Inside only" },
    };
    mirrors_row_cases(CASES, 4);
}

static void test_mirrors_row_steps_through_its_four_values_with_the_switch(void)
{
    static const MirrorCase CASES[] = {
        { MIRRORS_INSIDE, RIGHT, MIRRORS_DOORS_PLAIN, "No reflection" }, { MIRRORS_INSIDE, LEFT, MIRRORS_HIDDEN, "Hidden" },
        { MIRRORS_DOORS_PLAIN, RIGHT, MIRRORS_DOORS, "All" }, { MIRRORS_DOORS, RIGHT, MIRRORS_HIDDEN, "Hidden" },
        { MIRRORS_HIDDEN, RIGHT, MIRRORS_INSIDE, "Inside only" },
    };
    setenv("TNFS_DOOR_MIRRORS", "1", 1);
    mirrors_row_cases(CASES, 5);
    unsetenv("TNFS_DOOR_MIRRORS");
}

/* page 3 is the whole Miscellaneous section: Start Screen, Intro video, Open the log folder; then the statistics block */
/* the radar's row has one name now: it shows in every outside view */
static void test_the_radar_row_name(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_BUMPER_RADAR);
    keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Exterior views police radar"));
    CHECK(!shown(&r.fake, "Bumper view police radar"));
    CHECK(!shown(&r.fake, "Rain with storm"));
}

/* the keys go past a held row, so it is never lit and never changes: Down through every row of `page` (more presses than rows: it goes round
 * Done and Cancel as well) with the screen set up in `r` already; the held rows are the dimmed words of the last frame */
static void walk_page(Rig *r, int page)
{
    int keys[96];
    int n = 0;
    keys[n++] = DOWN;                                       /* the first key lights the hub's first row */
    if (page < 0) {                                         /* a hub action: the keys go round the hub */
        n = downs(keys, n, EXTRAS_HUB_ROWS + 3);
        run(r, keys, n);
        return;
    }
    if (screen_held(page)) {                                /* a wholly held screen's row: the keys go round the hub past it */
        n = downs(keys, n, EXTRAS_HUB_ROWS + 3);
        run(r, keys, n);
        return;
    }
    n = downs(keys, n, free_screens(0, page));
    keys[n++] = ENTER;                                      /* the sub-screen opens on its first free row */
    n = downs(keys, n, rows_of_page(page) + 3);
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    run(r, keys, n);
}

/* a walk over row `row` of the whole list (a free one: the keys cannot stop on a held one): change it with the arrows, then Done */
static void change_then_done(Rig *r, int row, int profile)
{
    int keys[64];
    int n = keys_to_row(keys, row);
    keys[n++] = RIGHT;
    n = finish_downs(keys, n, row);
    keys[n++] = ENTER;
    setup(r);
    r->profile = profile;
    r->unlock = 2;   /* Lunar Springs Track is the level's: free at 2 */
    run(r, keys, n);
}

/* what the host's rules carry: the keys go past it, and past the Cheats screen, which is all of it */
static const int HOST_HOLDS[] = { ROW_EXPLODE, ROW_NITRO, ROW_TURBO, ROW_NO_TUMBLE, ROW_WARRIOR, ROW_LUNAR_GRAVITY, ROW_EXTRA_LIVERY, ROW_DIFFICULTY, ROW_UNLOCK, ROW_LUNAR, ROW_RESET };

/* port (online): a guest in a host's game: the rows the host's rules carry are dimmed, show the host's value and do not change, whatever the mode; the rest stay the player's */
static void check_host_holds(const SessionRules *host, int row, const char *shows)
{
    Rig r;
    setup(&r);
    r.unlock = 2;
    r.host_game = 1;
    r.host = host;
    hold_rows(HOST_HOLDS, (int)(sizeof HOST_HOLDS / sizeof HOST_HOLDS[0]));
    walk_page(&r, page_of(row));
    CHECK(shown(&r.fake, shows));
    CHECK_EQ_INT(style_in(&r.fake, shows), STYLE_DIM);
    CHECK(!held_was_lit(&r.fake));                          /* no key stopped on it */
}

static void test_a_hosts_game_holds_its_rows(void)
{
    static SessionRules host;
    memset(&host, 0, sizeof host);
    host.cheats = EXTRAS_MARK_NITRO;
    host.lunar_gravity = LUNAR_GRAVITY_ALL;
    host.liveries = 1;
    host.difficulty = 1;
    check_host_holds(&host, ROW_EXTRA_LIVERY, "On (host)");
    check_host_holds(&host, ROW_DIFFICULTY, "Original (host)");
    check_host_holds(&host, ROW_UNLOCK, "Host's");
    check_host_holds(&host, ROW_LUNAR, "Host's");
    check_host_holds(NULL, ROW_EXTRA_LIVERY, "Host's");   /* a host that sends no rules in the lobby */
    {   /* every cheat is the host's: the Cheats screen is held on the hub */
        const int keys[] = { ESCAPE };
        Rig r;
        setup(&r);
        r.host_game = 1;
        r.host = &host;
        run(&r, keys, 1);
        CHECK_EQ_INT(style_in(&r.fake, "Cheats"), STYLE_DIM);
        CHECK_EQ_INT(style_in(&r.fake, "Host's"), STYLE_DIM);
    }
    {   /* Restore would empty the player's own saved file of the host's mode: held too, and the keys go past it */
        Rig r;
        setup(&r);
        r.host_game = 1;
        r.host = &host;
        walk_page(&r, page_of(ROW_RESET));
        CHECK(!held_was_lit(&r.fake));
        CHECK_EQ_INT(r.fake.resets, 0);
    }
    static const int OWN[] = { ROW_RIVAL, ROW_ASSISTS, ROW_UNITS, ROW_BUMPER_MIRROR, ROW_DASH_BOX, ROW_MOVIES };
    for (size_t i = 0; i < sizeof OWN / sizeof OWN[0]; i++) {
        Rig r;
        int keys[48] = {0};
        hold_rows(HOST_HOLDS, (int)(sizeof HOST_HOLDS / sizeof HOST_HOLDS[0]));   /* what the host's rules carry: the keys go past it */
        int n = keys_to_row(keys, OWN[i]);
        keys[n++] = RIGHT;
        n = finish_downs(keys, n, OWN[i]);
        keys[n++] = ENTER;
        setup(&r);
        r.host_game = 1;
        r.host = &host;
        const PortExtras before = r.e;
        run(&r, keys, n);
        CHECK(memcmp(&r.fake.saved, &before, sizeof before) != 0);
    }
}

/* what a mode holds is dimmed, keeps its value and the keys go past it; what it leaves free changes */
static void test_the_mode_holds_its_rows(void)
{
    static const int *const HELD_IN_STOCK = STOCK_HELD_ROWS;
    enum { HELD_IN_STOCK_COUNT = sizeof STOCK_HELD_ROWS / sizeof STOCK_HELD_ROWS[0] };
    static const int FREE_IN_STOCK[] = { ROW_EXPLODE, ROW_NITRO, ROW_TURBO, ROW_NO_TUMBLE, ROW_UNITS, ROW_STATISTICS };
    for (int page = 0; page < EXTRAS_SCREENS; page++) {   /* the held rows of every screen: dimmed, and no key stops on one */
        Rig r;
        hold_stock(2, 0);
        setup(&r);
        r.profile = PROFILE_STOCK;
        r.unlock = 2;
        walk_page(&r, page);
        int dim = 0;
        for (int i = 0; i < r.fake.drawn_count; i++) dim += r.fake.style_of[i] == STYLE_DIM;
        CHECK(dim > 0);
        CHECK(!held_was_lit(&r.fake));
    }
    for (size_t i = 0; i < sizeof FREE_IN_STOCK / sizeof FREE_IN_STOCK[0]; i++) {
        Rig r;
        hold_stock(2, 0);
        change_then_done(&r, FREE_IN_STOCK[i], PROFILE_STOCK);
        Rig was;
        setup(&was);
        CHECK(memcmp(&r.fake.saved, &was.e, sizeof was.e) != 0);
    }
    Rig restored;   /* the F12 stats overlay is Restomod's: Restored holds it too (2026-11-24): dimmed, no key stops on it, off */
    setup(&restored);
    restored.profile = PROFILE_RESTORED;
    walk_page(&restored, page_of(ROW_STATS));
    CHECK(!held_was_lit(&restored.fake));
    CHECK_EQ_INT(restored.fake.saved.stats_overlay, 0);
    for (size_t i = 0; i < HELD_IN_STOCK_COUNT; i++) {
        Rig r;
        hold_level(2);
        if (HELD_IN_STOCK[i] == ROW_POLICE_CAR) continue;   /* no police car is installed here, so it has nothing to choose: test_police_car_row */
        change_then_done(&r, HELD_IN_STOCK[i], PROFILE_RESTOMOD);
        Rig was;
        setup(&was);
        CHECK(memcmp(&r.fake.saved, &was.e, sizeof was.e) != 0);   /* Restomod leaves them all free */
    }
}

/* Restore profile defaults: the first Return says what the second does; the second acts; moving off the row forgets */
static void test_restore_takes_two_returns(void)
{
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_RESET);
    keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.resets, 0);
    CHECK(shown(&r.fake, "Return again"));

    n = keys_to_row(keys, ROW_RESET);
    keys[n++] = ENTER, keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.units = UNITS_KMH;
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.resets, 1);

    n = keys_to_row(keys, ROW_RESET);
    keys[n++] = ENTER, keys[n++] = UP, keys[n++] = DOWN, keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.resets, 0);
}

/* Miscellaneous holds the start screen, the intro video, the badges, the keyboard and the statistics block, and Done leaves it for the hub */
static void test_miscellaneous_screen(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_START);
    keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Miscellaneous"));
    CHECK(shown(&r.fake, "Start Screen"));
    CHECK(shown(&r.fake, "Intro video"));
    CHECK(shown(&r.fake, "Statistics"));
    CHECK(shown(&r.fake, "New usage ID"));
    CHECK(!shown(&r.fake, "Speed units"));
    CHECK(!shown(&r.fake, "Open the log folder"));
}

/* port: the two race switches read On / Off from extras.cfg's values (the markers On by default, the overlay Off), and
 * Done saves a flip of the markers row, the rest of the page as it was */
static void test_race_switch_rows_save_with_done(void)
{
    Rig r;
    int keys[48] = { 0 };
    int n = keys_to_row(keys, ROW_MARKERS);                /* Rival car markers, page 2 */
    keys[n++] = ENTER;                                     /* Car markers: On -> Off */
    n = finish_downs(keys, n, ROW_MARKERS);        /* past 3D render stats and Dash box, down to Done */
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Off"));
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK_EQ_INT(r.fake.saved.car_markers, 0);
    CHECK_EQ_INT(r.fake.saved.stats_overlay, 0);
    CHECK_EQ_INT(r.fake.saved.start, START_GAME_MODE);
}

/* the keys that walk from the screen's first row to its Speed units row (page 2's first row) */
static int keys_to_speed_units(int *keys)
{
    return keys_to_row(keys, ROW_UNITS);
}

/* port: the units row sits in IN-RACE OPTIONS, above the switches under it, and reads "mph" while the language is
 * English */
static void test_speed_units_row_reads_mph_in_english(void)
{
    Rig r;
    int keys[48] = { 0 };
    const int n = keys_to_speed_units(keys);
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Speed units"));
    CHECK(shown(&r.fake, "mph"));
    CHECK(!shown(&r.fake, "km/h"));
    CHECK_EQ_INT(style_in(&r.fake, "Speed units"), STYLE_YELLOW);   /* the selection is on it */
    CHECK(y_in(&r.fake, "Speed units") < y_in(&r.fake, "Difficulty"));
}

/* Enter on the units row, from the default, turns the English units to km/h, and Done saves that */
static void test_speed_units_toggle_saves_kmh(void)
{
    Rig r;
    int keys[48] = { 0 };
    int n = keys_to_speed_units(keys);
    keys[n++] = ENTER;
    n = finish_downs(keys, n, ROW_UNITS);          /* down to Done */
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "km/h"));
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK_EQ_INT(r.fake.saved.units, UNITS_KMH);
    CHECK_EQ_INT(r.fake.saved.start, START_GAME_MODE);   /* the rest of the screen is as it was */
}

/* port: "Intro video" reads On by default (no_movies 0) and Off once the movies are switched off */
static void test_intro_video_reads_the_other_way(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_MOVIES);
    keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    const int32_t y = y_in(&r.fake, "Intro video");
    int on = 0, off = 0;
    for (int i = 0; i < r.fake.drawn_count; i++)
        if (r.fake.y_of[i] == y) on += strcmp(r.fake.drawn[i], "On") == 0, off += strcmp(r.fake.drawn[i], "Off") == 0;
    CHECK(on > 0);
    CHECK_EQ_INT(off, 0);
}

/* Up from Cancel is Done, then the last row (New usage ID), and the one over it Statistics */
static void test_up_from_cancel_reaches_the_last_switch(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_START);                  /* Miscellaneous, its first row */
    n = downs(keys, n, EXTRAS_SCREEN[SCREEN_MISC].count);  /* its Done */
    keys[n++] = RIGHT;                                     /* Cancel */
    keys[n++] = UP;                                        /* Done */
    keys[n++] = UP;                                        /* New usage ID, the last row */
    keys[n++] = UP;                                        /* Statistics */
    keys[n++] = LEFT;                                      /* Only updates to Off */
    keys[n++] = DOWN;                                      /* New usage ID */
    keys[n++] = DOWN;                                      /* Done */
    keys[n++] = ENTER;                                     /* back at the hub, on Miscellaneous */
    n = downs(keys, n, EXTRAS_HUB_ROWS - SCREEN_MISC);     /* the hub's Done */
    keys[n++] = ENTER;                                     /* save */
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK_EQ_INT(r.fake.saved.update_check, 0);
}

/* the hub's Done and Cancel: Right from Done is Cancel, and Cancel saves nothing */
static void test_right_from_done_reaches_cancel(void)
{
    Rig r;
    int keys[48];
    int n = downs(keys, 0, 1 + EXTRAS_HUB_ROWS);           /* the first row, then Done */
    keys[n++] = RIGHT;                                     /* Cancel */
    keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 0);
}

/* PageDown turns no page: there are none, and the hub stays as it was */
static void test_page_down_turns_no_page(void)
{
    Rig r;
    const int keys[] = { PAGE_DOWN, ESCAPE };
    setup(&r);
    run(&r, keys, 2);
    CHECK(shown(&r.fake, "Cheats"));
    CHECK(!shown(&r.fake, "Explode mode"));
}

/* port: page 1's Unlock Level still steps through its three values, under Unlocks & mods */
static void test_unlock_steps_through_three_values(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_UNLOCK);                 /* Unlock Level, below Lunar Springs Track */
    keys[n++] = RIGHT, keys[n++] = RIGHT;                  /* 0 to 2 */
    n = finish_downs(keys, n, ROW_UNLOCK);         /* Done */
    keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK_EQ_INT(r.fake.saved_unlock, 2);
}

/* Escape on page 1 puts the input back */
static void test_escape_on_page_one_restores(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_RIVAL);
    keys[n++] = SPACE, keys[n++] = ESCAPE;                 /* Warrior Rival Car on, then quit */
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.warrior_rival, 0);
    CHECK_EQ_INT(r.fake.saves, 0);
}

/* Lunar Springs Track, the first row under Warrior Rival Car: at level 2 Enter turns it on and Done keeps it */
static void test_lunar_row_is_saved_on_done(void)
{
    Rig r;
    int keys[48] = {0};
    hold_level(2);                                         /* at level 2 the Warrior Player Car is held, Lunar Springs Track is free */
    int n = keys_to_row(keys, ROW_LUNAR);                  /* down to Lunar Springs Track */
    keys[n++] = ENTER;
    n = finish_downs(keys, n, ROW_LUNAR);
    keys[n++] = ENTER;
    setup(&r);
    r.unlock = 2;
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.lunar_springs, 1);
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
}

/* Lunar Gravity, the Cheats' last row: Off, Lunar Springs, All Tracks and round; Left goes back; Done saves it */
static void test_gravity_steps_through_three_values(void)
{
    static const char *const WORDS[3] = { "Off", "Lunar Springs", "All Tracks" };
    for (int presses = 0; presses < 4; presses++) {
        Rig r;
        int keys[48];
        int n = keys_to_row(keys, ROW_LUNAR_GRAVITY);
        for (int i = 0; i < presses; i++) keys[n++] = RIGHT;
        n = finish_downs(keys, n, ROW_LUNAR_GRAVITY);
        keys[n++] = ENTER;
        setup(&r);
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
        CHECK_EQ_INT(r.fake.saved.lunar_gravity, presses % 3);
        CHECK(shown(&r.fake, WORDS[presses % 3]));
    }
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_LUNAR_GRAVITY);
    keys[n++] = LEFT;
    n = finish_downs(keys, n, ROW_LUNAR_GRAVITY);
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saved.lunar_gravity, LUNAR_GRAVITY_ALL);   /* Off back round to All Tracks */
    CHECK(ROW_LUNAR_GRAVITY == ROW_WARRIOR + 1 && ROW_LUNAR_GRAVITY + 1 == ROW_RIVAL);   /* after Warrior, the Cheats' last */
}

/* below level 2 the row is the level's: dimmed, "Off (level 2)", the keys go past it and nothing changes */
static void test_lunar_row_waits_for_level_two(void)
{
    for (int level = 0; level < 2; level++) {
        Rig r;
        int keys[48] = {0};
        hold_level(level);
        int n = 0;
        keys[n++] = DOWN;                                   /* the hub's first row, then Unlocks and mods opens, down past its free rows to Done */
        n = downs(keys, n, page_of(ROW_LUNAR));
        keys[n++] = ENTER;
        n = finish_downs(keys, n, ROW_LUNAR);
        keys[n++] = ENTER;
        setup(&r);
        r.profile = PROFILE_RESTOMOD;
        r.unlock = (int16_t)level;
        run(&r, keys, n);
        CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
        CHECK_EQ_INT(r.fake.saved.lunar_springs, 0);
        CHECK(shown(&r.fake, "Off (level 2)"));
        CHECK(!held_was_lit(&r.fake));
    }
}

/* port: 360 Camera, the last row of In-race options: off to start with, Enter turns it on and Done saves it (the
 * file the race reads it from), another Enter turns it off again */
static void test_follow_camera_row_toggles_and_saves(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_FOLLOW_CAMERA);
    keys[n++] = ENTER;
    n = finish_downs(keys, n, ROW_FOLLOW_CAMERA);
    keys[n++] = ENTER;
    CHECK_EQ_INT(ROW_FOLLOW_CAMERA, EXTRAS_ROWS - 18);   /* before Ghost car, Difficulty, Traffic, Police, Police car, the single race's Traffic, and page 3's eleven */
    setup(&r);
    CHECK_EQ_INT(r.e.follow_camera, 0);
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.follow_camera, 1);
    CHECK_EQ_INT(r.fake.saved.follow_camera, 1);
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK(shown(&r.fake, "On"));

    Rig again;
    setup(&again);
    again.e.follow_camera = 1;
    run(&again, keys, n);
    CHECK_EQ_INT(again.e.follow_camera, 0);
    CHECK_EQ_INT(again.fake.saved.follow_camera, 0);
}

/* port: On-screen keyboard, Miscellaneous' row after Card badges: On to start with, Enter turns it off and Done saves it; Escape puts it back */
static void test_on_screen_keyboard_row_toggles_saves_and_escapes(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_PAD_KEYBOARD);
    keys[n++] = ENTER;
    n = finish_downs(keys, n, ROW_PAD_KEYBOARD);
    keys[n++] = ENTER;
    CHECK_EQ_INT(ROW_PAD_KEYBOARD, ROW_CARD_BADGES + 1);
    setup(&r);
    r.e.pad_keyboard = 1;
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.pad_keyboard, 0);
    CHECK_EQ_INT(r.fake.saved.pad_keyboard, 0);
    CHECK(shown(&r.fake, "On-screen keyboard"));

    Rig esc;
    int ekeys[48] = {0};
    int m = keys_to_row(ekeys, ROW_PAD_KEYBOARD);
    ekeys[m++] = SPACE, ekeys[m++] = ESCAPE;
    setup(&esc);
    esc.e.pad_keyboard = 1;
    run(&esc, ekeys, m);
    CHECK_EQ_INT(esc.e.pad_keyboard, 1);
    CHECK_EQ_INT(esc.fake.saves, 0);
}

/* port (2026-12-06): Card badges, Miscellaneous' third row: On to start with, Enter turns it off and Done saves it, another Enter on again;
 * Escape puts it back; Stock and Restored hold it (their cards carry no badges) */
static void test_card_badges_row_toggles_saves_and_escapes(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_CARD_BADGES);
    keys[n++] = ENTER;
    n = finish_downs(keys, n, ROW_CARD_BADGES);
    keys[n++] = ENTER;
    CHECK_EQ_INT(ROW_CARD_BADGES, ROW_MOVIES + 1);
    setup(&r);
    r.e.card_badges = 1;
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.card_badges, 0);
    CHECK_EQ_INT(r.fake.saved.card_badges, 0);
    CHECK_EQ_INT(r.fake.saves, 2);   /* each Done saves */
    CHECK(shown(&r.fake, "Card badges (track, car)"));

    Rig again;
    setup(&again);
    again.e.card_badges = 0;
    run(&again, keys, n);
    CHECK_EQ_INT(again.e.card_badges, 1);
    CHECK_EQ_INT(again.fake.saved.card_badges, 1);

    Rig esc;
    int ekeys[48] = {0};
    int m = keys_to_row(ekeys, ROW_CARD_BADGES);
    ekeys[m++] = SPACE, ekeys[m++] = ESCAPE;
    setup(&esc);
    esc.e.card_badges = 1;
    run(&esc, ekeys, m);
    CHECK_EQ_INT(esc.e.card_badges, 1);
    CHECK_EQ_INT(esc.fake.saves, 0);
}

/* port: Ghost car, the Time trial block's row on Driving: Enter turns it off and Done saves it; Escape puts it back; Stock holds it, Off */
static void test_ghost_row_toggles_saves_and_is_held(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_GHOST);
    keys[n++] = ENTER;
    n = finish_downs(keys, n, ROW_GHOST);
    keys[n++] = ENTER;
    setup(&r);
    r.e.ghost = 1;
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.ghost, 0);
    CHECK_EQ_INT(r.fake.saved.ghost, 0);
    CHECK_EQ_INT(r.fake.saves, 2);
    CHECK(shown(&r.fake, "Ghost car"));

    Rig esc;
    int ekeys[48] = {0};
    int m = keys_to_row(ekeys, ROW_GHOST);
    ekeys[m++] = SPACE, ekeys[m++] = ESCAPE;
    setup(&esc);
    esc.e.ghost = 1;
    run(&esc, ekeys, m);
    CHECK_EQ_INT(esc.e.ghost, 1);
    CHECK_EQ_INT(esc.fake.saves, 0);

    CHECK_EQ_INT(port_profile_key_free(PROFILE_RESTOMOD, "ghost"), 1);
    CHECK_EQ_INT(port_profile_key_free(PROFILE_RESTORED, "ghost"), 0);
    CHECK_EQ_INT(port_profile_key_free(PROFILE_STOCK, "ghost"), 0);
}

/* Escape puts 360 Camera back like the other rows */
static void test_follow_camera_row_escape_restores(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_FOLLOW_CAMERA);
    keys[n++] = SPACE, keys[n++] = ESCAPE;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.follow_camera, 0);
    CHECK_EQ_INT(r.fake.saves, 0);
}

/* port: Difficulty, the last row of In-race options: Enter / Right step Easy -> Original -> Hard and round, Left goes
 * back, Done saves the number the race reads (0 Easy, 1 Original, 2 Hard), and Escape puts it back */
static void test_difficulty_row_cycles_saves_and_escapes(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_DIFFICULTY);
    keys[n++] = RIGHT;                                     /* Original -> Hard */
    n = finish_downs(keys, n, ROW_DIFFICULTY);
    keys[n++] = ENTER;
    setup(&r);
    r.e.difficulty = 1;
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.difficulty, 2);
    CHECK_EQ_INT(r.fake.saved.difficulty, 2);
    CHECK(shown(&r.fake, "Difficulty"));
    CHECK(shown(&r.fake, "Hard"));

    Rig wrap;                                              /* Hard -> Easy on Right, Easy -> Hard on Left */
    int k2[48] = {0};
    int m = keys_to_row(k2, ROW_DIFFICULTY);
    k2[m++] = RIGHT;
    m = finish_downs(k2, m, ROW_DIFFICULTY);
    k2[m++] = ENTER;
    setup(&wrap);
    wrap.e.difficulty = 2;
    run(&wrap, k2, m);
    CHECK_EQ_INT(wrap.e.difficulty, 0);
    CHECK(shown(&wrap.fake, "Easy"));
    k2[keys_to_row(k2, ROW_DIFFICULTY)] = LEFT;
    setup(&wrap);
    wrap.e.difficulty = 0;
    run(&wrap, k2, m);
    CHECK_EQ_INT(wrap.e.difficulty, 2);

    Rig esc;
    int k3[48] = {0};
    int q = keys_to_row(k3, ROW_DIFFICULTY);
    k3[q++] = RIGHT, k3[q++] = ESCAPE;
    setup(&esc);
    esc.e.difficulty = 1;
    run(&esc, k3, q);
    CHECK_EQ_INT(esc.e.difficulty, 1);
    CHECK_EQ_INT(esc.fake.saves, 0);
}

/* where the last word `text` of the run was drawn */
static int y_drawn(const Fake *f, const char *text)
{
    for (int i = f->drawn_count - 1; i >= 0; i--)
        if (strcmp(f->drawn[i], text) == 0) return f->y_of[i];
    return -1000;
}

/* Traffic goes None, Less, Original rightwards (Original -> Left is Less) and Police goes Off, Original; Done saves both */
/* "Police radar beep" reads the other way round from its key: On (the original) is no_radar_beep 0 */
static void test_radar_beep_row(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_RADAR_BEEP);
    keys[n++] = RIGHT;
    n = finish_downs(keys, n, ROW_RADAR_BEEP);
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saved.no_radar_beep, 1);
    CHECK_EQ_INT(r.fake.saved.bumper_radar, 0);   /* the detector's own row is left as it was */
    CHECK(shown(&r.fake, "Police radar beep"));
}

static void test_traffic_and_police_rows(void)
{
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_TRAFFIC);
    keys[n++] = LEFT;                                      /* Original -> Less */
    n = finish_downs(keys, n, ROW_TRAFFIC);
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.traffic_amount, 1);
    CHECK_EQ_INT(r.fake.saved.traffic_amount, 1);
    CHECK(shown(&r.fake, "Traffic"));
    CHECK(shown(&r.fake, "Less"));

    Rig wrap;                                              /* Right from Original -> More, again wraps to None */
    int k2[48] = {0};
    int m = keys_to_row(k2, ROW_TRAFFIC);
    k2[m++] = RIGHT;
    m = finish_downs(k2, m, ROW_TRAFFIC);
    k2[m++] = ENTER;
    setup(&wrap);
    run(&wrap, k2, m);
    CHECK_EQ_INT(wrap.e.traffic_amount, 3);
    CHECK(shown(&wrap.fake, "More"));

    Rig twice;
    int both[48] = {0};
    int o = keys_to_row(both, ROW_TRAFFIC);
    both[o++] = RIGHT;
    both[o++] = RIGHT;
    o = finish_downs(both, o, ROW_TRAFFIC);
    both[o++] = ENTER;
    setup(&twice);
    run(&twice, both, o);
    CHECK_EQ_INT(twice.e.traffic_amount, 2);
    CHECK(shown(&twice.fake, "None"));

    CHECK(strcmp(r.fake.last_header, "Single race") == 0);   /* the last block's heading, in the kit's group-header style */
    /* room around the separator: the heading stands off the row above, and its rows as far under it as Controls Setup's
     * ("Traffic" finds the last one drawn, the single race's) */
    CHECK_EQ_INT(y_drawn(&r.fake, "Traffic") - r.fake.last_header_y, 22);
    CHECK_EQ_INT(r.fake.last_header_y - y_drawn(&r.fake, "Police car"), 34);   /* the Head-to-head block is the one above */
    CHECK_EQ_INT(y_drawn(&r.fake, "Police") - y_drawn(&r.fake, "Ghost car"), 80);   /* under its own heading */
    CHECK_EQ_INT(y_drawn(&r.fake, "Ghost car") - y_drawn(&r.fake, "Difficulty"), 56);   /* and Time trial's the same way */

    Rig p;                                                 /* one row for the police: Original -> Left is Off */
    int k3[48] = {0};
    int q = keys_to_row(k3, ROW_POLICE);
    k3[q++] = LEFT;
    q = finish_downs(k3, q, ROW_POLICE);
    k3[q++] = ENTER;
    setup(&p);
    run(&p, k3, q);
    CHECK_EQ_INT(p.e.no_police, 1);
    CHECK_EQ_INT(p.e.pursuit, 0);
    CHECK_EQ_INT(p.fake.saved.no_police, 1);
    CHECK(shown(&p.fake, "Police"));

    Rig two;                                               /* Right from Original is Off too: there is no third value */
    int k4[48] = {0};
    int u = keys_to_row(k4, ROW_POLICE);
    k4[u++] = RIGHT;
    u = finish_downs(k4, u, ROW_POLICE);
    k4[u++] = ENTER;
    setup(&two);
    run(&two, k4, u);
    CHECK_EQ_INT(two.e.no_police, 1);
    CHECK_EQ_INT(two.e.pursuit, 0);
    CHECK(!shown(&two.fake, "Pursuit"));

    Rig round;                                             /* two steps come back to the original's */
    int k5[48] = {0};
    int w = keys_to_row(k5, ROW_POLICE);
    k5[w++] = RIGHT;
    k5[w++] = RIGHT;
    w = finish_downs(k5, w, ROW_POLICE);
    k5[w++] = ENTER;
    setup(&round);
    run(&round, k5, w);
    CHECK_EQ_INT(round.e.no_police, 0);
    CHECK_EQ_INT(round.e.pursuit, 0);
}

static void add_car(const char *id, const char *name, int police)
{
    CarPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "%s", id);
    snprintf(p.stem, sizeof p.stem, "%s", name);
    snprintf(p.short_name, sizeof p.short_name, "%s", name);
    p.police = police;
    char why[160];
    CHECK(car_registry_add(&p, why, sizeof why) >= 0);
}

/* the Police car row goes Default, Random, then each installed police car by its short name, and saves the car's id */
static void test_single_race_traffic_row(void)
{
    Rig r;                                                 /* Off (the original's) -> Right is On */
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_SINGLE_TRAFFIC);
    keys[n++] = RIGHT;
    n = finish_downs(keys, n, ROW_SINGLE_TRAFFIC);
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.single_race_traffic, 1);
    CHECK_EQ_INT(r.fake.saved.single_race_traffic, 1);
    CHECK_EQ_INT(r.e.traffic_amount, 0);                   /* the head-to-head's row is its own */
    CHECK(strcmp(r.fake.last_header, "Single race") == 0);
}

static void test_police_car_row(void)
{
    car_registry_clear();
    add_car("plain", "PLAIN", 0);
    add_car("cop-a", "COPA", 1);
    add_car("cop-b", "COPB", 1);
    static const struct { int key, times; const char *id, *word; } STEP[] = {
        { RIGHT, 1, "random", "Random" }, { RIGHT, 2, "cop-a", "COPA" }, { RIGHT, 3, "cop-b", "COPB" },
        { RIGHT, 4, "", "Default" }, { LEFT, 1, "cop-b", "COPB" } };
    for (size_t i = 0; i < sizeof STEP / sizeof STEP[0]; i++) {
        Rig r;
        int keys[48] = {0};
        int n = keys_to_row(keys, ROW_POLICE_CAR);
        for (int k = 0; k < STEP[i].times; k++) keys[n++] = STEP[i].key;
        n = finish_downs(keys, n, ROW_POLICE_CAR);
        keys[n++] = ENTER;
        setup(&r);
        run(&r, keys, n);
        CHECK(strcmp(r.fake.saved.police_car, STEP[i].id) == 0);
        CHECK(shown(&r.fake, "Police car"));
        CHECK(shown(&r.fake, STEP[i].word));
    }
    car_registry_clear();
}

/* with no police car installed there is nothing to choose: the row stays Default */
static void test_police_car_row_without_police_cars(void)
{
    car_registry_clear();
    add_car("plain", "PLAIN", 0);
    Rig r;
    int keys[48] = {0};
    int n = keys_to_row(keys, ROW_POLICE_CAR);
    keys[n++] = RIGHT;
    n = finish_downs(keys, n, ROW_POLICE_CAR);
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK(r.fake.saved.police_car[0] == '\0');
    CHECK(shown(&r.fake, "Default"));
    car_registry_clear();
}

/* Done writes the on-disk file (saves++ in the rig) */
static void test_done_writes_extras_cfg(void)
{
    Rig r;
    /* the first DOWN selects the first row (Explode), so ROWS_P1 more land on Done. */
    int keys[48] = {0};
    int n = downs(keys, 0, 1 + EXTRAS_HUB_ROWS);
    keys[n++] = ENTER;
    setup(&r);
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.saved_unlock, 0);
}

/* The CD's files are not read by this test (the tables start as the built-in defaults). */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

/* Updates and statistics: Only updates by default, Left turns it Off and Done saves it */
static void test_check_for_updates_switch(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_STATISTICS);
    keys[n++] = LEFT;                                      /* off */
    n = finish_downs(keys, n, ROW_STATISTICS), keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    CHECK_EQ_INT(r.e.update_check, 1);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Statistics"));
    CHECK_EQ_INT(r.fake.saved.update_check, 0);
}

/* port (bug reports): Open the log folder is an action row, the last of page 3's Miscellaneous. Return runs the op once; the arrows do not; Done still saves */
static void test_extras_has_open_log_folder_row(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_LOG_FOLDER);
    keys[n++] = ENTER;
    keys[n++] = RIGHT, keys[n++] = LEFT;                     /* the arrows turn nothing on an action */
    n = finish_downs(keys, n, ROW_LOG_FOLDER);
    keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Open the log folder"));
    CHECK(shown(&r.fake, "Miscellaneous"));
    CHECK_EQ_INT(r.fake.log_opens, 1);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(ROW_USAGE_ID, EXTRAS_ROWS - 1);
}

/* without the op the row does nothing and the screen goes on */
static void test_the_log_folder_row_without_the_op(void)
{
    Rig r;
    int keys[48];
    const int no_id_here[] = { ROW_LUNAR, ROW_USAGE_ID };      /* level 0's Lunar Springs Track; New usage ID has no ID to renew (no usage_id op) */
    hold_rows(no_id_here, 2);
    int n = keys_to_row(keys, ROW_LOG_FOLDER);
    keys[n++] = ENTER;
    keys[n++] = DOWN, keys[n++] = ENTER;                     /* the Star row, with no op either */
    n = finish_downs(keys, n, ROW_STAR);
    keys[n++] = ENTER;
    setup(&r);
    r.fake.keys = keys;
    r.fake.key_count = n;
    ExtrasMenuOps ops = { .pointer_move_to = f_move, .load_art = f_art, .shape = f_shape, .palette_set = f_palette, .pointer_in_rect = f_in_rect, .select = f_select,
                          .blit_own = f_blit, .picture_shape = f_picture, .select_default = f_void, .pointer_hide = f_void, .flip = f_flip, .pointer_show = f_void,
                          .pointer_buttons = f_buttons, .text_styles = f_styles, .fade_in = f_fade_in, .deadline_set = f_one, .fade_out = f_fade_out,
                          .deadline_passed = f_zero, .sound = f_one, .ticks = f_ticks, .pointer_activate_if_moved = f_void, .key = f_key, .pointer_click = f_void,
                          .pointer_off = f_void, .music = f_void, .plus_text = f_text, .plus_text_width = f_text_width, .plus_panel = f_panel, .plus_bgnd = f_bgnd,
                          .plus_bgnd_shape = f_bgnd_shape, .plus_text_smooth = f_text_smooth, .plus_title = f_title, .plus_header = f_header,
                          .extras_save = f_save, .ctx = &r.fake, .profile = r.profile };   /* Restomod, as the rig's: every row free but the level's */
    (void)extras_menu_run(&r.e, &r.unlock, 1, &ops);
    rig_held_named = 0;
    CHECK_EQ_INT(r.fake.log_opens, 0);
    CHECK_EQ_INT(r.fake.repo_opens, 0);
    CHECK_EQ_INT(r.fake.saves, 1);
}

/* port: Star us on GitHub is an action row, between Open the log folder and Restore profile defaults. Return runs the op once; the arrows do not; it shows no
 * value and Done still saves */
static void test_extras_has_a_star_us_row(void)
{
    Rig r;
    int keys[48];
    int n = keys_to_row(keys, ROW_STAR);
    keys[n++] = ENTER;
    keys[n++] = RIGHT, keys[n++] = LEFT;                     /* the arrows turn nothing on an action */
    n = finish_downs(keys, n, ROW_STAR);
    keys[n++] = ENTER;
    CHECK(n <= (int)(sizeof keys / sizeof keys[0]));
    setup(&r);
    run(&r, keys, n);
    CHECK(shown(&r.fake, "Star us on GitHub"));
    CHECK_EQ_INT(r.fake.repo_opens, 1);
    CHECK_EQ_INT(r.fake.log_opens, 0);
    CHECK_EQ_INT(r.fake.resets, 0);
    CHECK_EQ_INT(r.fake.saved.start, port_extras_defaults().start);   /* the arrows on it did not reach the Start Screen's value */
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(ROW_STAR, ROW_LOG_FOLDER + 1);
    CHECK_EQ_INT(ROW_RESET, ROW_STAR + 1);
}

static Edition edition_of(const char *cars, const char *tracks)
{
    Edition e;
    memset(&e, 0, sizeof e);
    snprintf(e.name, sizeof e.name, "Own");
    char list[256];
    snprintf(list, sizeof list, "%s", cars);
    for (char *id = strtok(list, ","); id != NULL; id = strtok(NULL, ",")) snprintf(e.car[e.cars++], sizeof e.car[0], "%s", id);
    snprintf(list, sizeof list, "%s", tracks);
    for (char *id = strtok(list, ","); id != NULL; id = strtok(NULL, ",")) snprintf(e.track[e.tracks++], sizeof e.track[0], "%s", id);
    return e;
}

/* one row's value in `edition`: the row held (dimmed, `shows`), and no key stops on it */
static void check_held(const Edition *edition, int row, const char *shows, int16_t level)
{
    Rig r;
    setup(&r);
    r.unlock = level;
    r.edition = edition;
    walk_page(&r, page_of(row));
    CHECK(shown(&r.fake, shows));
    CHECK_EQ_INT(style_in(&r.fake, shows), STYLE_DIM);
    CHECK(!held_was_lit(&r.fake));
}

static void test_an_edition_holds_its_unlock_rows(void)
{
    static Edition plain, warrior;
    plain = edition_of("rx7", "city,coastal");
    warrior = edition_of("rx7,warrior", "city,rusty,lunar");
    check_held(&plain, ROW_UNLOCK, "2 (edition)", 2);
    check_held(&plain, ROW_WARRIOR, "Off (edition)", 2);
    check_held(&plain, ROW_RIVAL, "Off (edition)", 2);
    check_held(&warrior, ROW_WARRIOR, "On (edition)", 2);
    check_held(&plain, ROW_LUNAR, "Off (no Lunar)", 2);
    check_held(&warrior, ROW_LUNAR, "On (edition)", 2);   /* lunar listed: tracks= decides, not the switch */
    Rig r;
    int keys[48] = {0};
    int n = downs(keys, 0, 1);
    setup(&r);
    r.unlock = 2;
    r.edition = &warrior;
    run(&r, keys, n);
    CHECK(!shown(&r.fake, "On (level)"));   /* the level holds nothing in an edition */
}

/* the hub's rows say what is set on their screen; a screen the mode holds whole says "Restomod only" and still opens */
static void test_the_hub_rows_have_summaries(void)
{
    const int keys[] = { ESCAPE };
    Rig r;
    setup(&r);
    run(&r, keys, 1);
    CHECK(shown(&r.fake, "No cheats on"));
    CHECK(shown(&r.fake, "Level 0"));
    CHECK(shown(&r.fake, "mph, Original"));
    CHECK(shown(&r.fake, "2 of 8 on"));   /* the rival markers and the radar's beep are on from the start */
    CHECK(!shown(&r.fake, "Updates"));   /* Miscellaneous says nothing: its triangle alone */
    Rig off;
    setup(&off);
    off.e.update_check = 0;
    run(&off, keys, 1);
    CHECK(!shown(&off.fake, "Updates off"));
    CHECK(!shown(&r.fake, "Restomod only"));

    Rig on;
    setup(&on);
    on.e.explode = 1;
    on.e.nitro = 1;
    on.e.units = UNITS_KMH;
    on.e.difficulty = 2;
    on.e.bumper_mirror = 1;
    on.e.car_markers = 1;
    on.e.usage_data = 1;
    on.unlock = 2;
    run(&on, keys, 1);
    CHECK(shown(&on.fake, "3 cheats on"));   /* the Warrior is the level's from 1 */
    CHECK(shown(&on.fake, "Level 2"));
    CHECK(shown(&on.fake, "km/h, Hard"));
    CHECK(shown(&on.fake, "3 of 8 on"));
    CHECK(!shown(&on.fake, "Usage data"));

    Rig one;
    setup(&one);
    one.e.lunar_gravity = 1;
    run(&one, keys, 1);
    CHECK(shown(&one.fake, "1 cheat on"));
}

static void test_stock_marks_its_held_screens_restomod_only(void)
{
    const int keys[] = { ESCAPE };
    Rig r;
    hold_stock(2, 0);
    setup(&r);
    r.profile = PROFILE_STOCK;
    r.unlock = 2;
    run(&r, keys, 1);
    CHECK(shown(&r.fake, "Restomod only"));
    CHECK(shown(&r.fake, "Level 2"));   /* Unlocks and mods keeps the Unlock Level, which no mode holds */
}

/* a click on the hub row of `screen`, then Escape: whether the sub-screen opened */
static int opens_by_click(Rig *r, int screen)
{
    const int keys[] = { AT(20, 108 + screen * 24 + 5), CLICK, IDLE, IDLE };
    run(r, keys, 4);
    return strcmp(r->fake.first_header, EXTRAS_SCREEN[screen].name) == 0;
}

/* a screen with no row that can change is held on the hub: dimmed with its reason, no click opens it and the keys go past it */
static void test_a_wholly_held_screen_is_held_on_the_hub(void)
{
    const int keys[] = { ESCAPE };
    Rig r;
    hold_stock(2, 0);
    setup(&r);
    r.profile = PROFILE_STOCK;
    r.unlock = 2;
    run(&r, keys, 1);
    CHECK_EQ_INT(style_in(&r.fake, "Race screen"), STYLE_DIM);
    CHECK_EQ_INT(style_in(&r.fake, "Restomod only"), STYLE_DIM);
    CHECK_EQ_INT(style_in(&r.fake, "Cheats"), STYLE_CREAM);
    for (int screen = 0; screen < EXTRAS_SCREENS; screen++) {
        Rig s;
        hold_stock(2, 0);
        const int held = screen_held(screen);
        setup(&s);
        s.profile = PROFILE_STOCK;
        s.unlock = 2;
        CHECK_EQ_INT(opens_by_click(&s, screen), !held);
    }
}

/* the right button goes back, as on the other menus: a sub-screen's undoes its changes as its Cancel, the hub's leaves */
static void test_the_right_button_goes_back(void)
{
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_PAD_KEYBOARD);
    keys[n++] = ENTER;                                  /* Off */
    keys[n++] = RCLICK, keys[n++] = IDLE, keys[n++] = IDLE;
    keys[n++] = RCLICK, keys[n++] = IDLE, keys[n++] = IDLE;
    keys[n++] = SPACE;                                  /* the screen is gone: never read */
    setup(&r);
    r.e.pad_keyboard = 1;
    run(&r, keys, n);
    CHECK_EQ_INT(r.e.pad_keyboard, 1);
    CHECK_EQ_INT(r.fake.saves, 0);
    CHECK_EQ_INT(r.fake.key_next, n - 1);   /* left on the second click's release, the last key unread */
}

/* a sub-screen's Done saves at once: however the hub is left after it, what was kept stays */
static void test_a_sub_screens_done_saves(void)
{
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_PAD_KEYBOARD);
    keys[n++] = ENTER;                                  /* Off */
    n = downs(keys, n, downs_to_done(ROW_PAD_KEYBOARD));
    keys[n++] = ENTER;                                  /* the sub-screen's Done */
    keys[n++] = ESCAPE;                                 /* the hub left by Escape */
    setup(&r);
    r.e.pad_keyboard = 1;
    run(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.fake.saved.pad_keyboard, 0);
    CHECK_EQ_INT(r.e.pad_keyboard, 0);
}

int main(void)
{
    test_an_edition_holds_its_unlock_rows();
    test_check_for_updates_switch();
    test_no_variant_rows();
    test_the_radar_row_name();
    test_the_mode_holds_its_rows();
    test_restore_takes_two_returns();
    test_miscellaneous_screen();
    test_extras_has_open_log_folder_row();
    test_the_log_folder_row_without_the_op();
    test_extras_has_a_star_us_row();
    test_escape_restores_input();
    test_a_hub_row_opens_its_screen();
    test_warrior_row_is_fixed_by_the_level();
    test_warrior_row_toggles_at_level_zero();
    test_page_two_switches_saved();
    test_start_screen_values();
    test_the_graphics_settings_are_gone();
    test_every_screen_shows_its_rows();
    test_the_hub_lists_screens_and_actions();
    test_second_livery_row_is_saved_on_done();
    test_race_switch_rows_save_with_done();
    test_lunar_row_is_saved_on_done();
    test_lunar_row_waits_for_level_two();
    test_gravity_steps_through_three_values();
    test_follow_camera_row_toggles_and_saves();
    test_follow_camera_row_escape_restores();
    test_ghost_row_toggles_saves_and_is_held();
    test_card_badges_row_toggles_saves_and_escapes();
    test_on_screen_keyboard_row_toggles_saves_and_escapes();
    test_difficulty_row_cycles_saves_and_escapes();
    test_radar_beep_row();
    test_traffic_and_police_rows();
    test_police_car_row();
    test_single_race_traffic_row();
    test_police_car_row_without_police_cars();
    test_right_panel_and_rev_counter_rows();
    test_mirrors_row_offers_inside_and_hidden();
    test_mirrors_row_steps_through_its_four_values_with_the_switch();
    test_body_shine_row_cycles_and_saves();
    test_vhs_replay_row_cycles_and_saves();
    test_vhs_display_row_cycles_and_saves();
    test_particle_effects_row_toggles_and_saves();
    test_speed_units_row_reads_mph_in_english();
    test_speed_units_toggle_saves_kmh();
    test_intro_video_reads_the_other_way();
    test_unlock_steps_through_three_values();
    test_up_from_cancel_reaches_the_last_switch();
    test_right_from_done_reaches_cancel();
    test_page_down_turns_no_page();
    test_escape_on_page_one_restores();
    test_done_writes_extras_cfg();
    test_a_hosts_game_holds_its_rows();
    test_the_hub_rows_have_summaries();
    test_stock_marks_its_held_screens_restomod_only();
    test_a_wholly_held_screen_is_held_on_the_hub();
    test_the_right_button_goes_back();
    test_a_sub_screens_done_saves();
    return TEST_REPORT();
}

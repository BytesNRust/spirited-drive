/* test_extras_menu.c: the hub, its screens and the picture rows. Part of that file: included there, after its helpers, so one run counts every check. */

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

/* test_extras_menu.c: traffic, police, the action rows, editions and the hub. Part of that file: included there, after its helpers, so one run counts every check. */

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

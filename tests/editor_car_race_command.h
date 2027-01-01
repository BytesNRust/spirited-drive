/* test_editor_car_race.c: the command line, the environment and the installed tracks. Part of that file: included there, after its helpers, so one run counts every check. */

/* a word of the person's environment longer than any Studio makes itself (a nix shell's NIX_CFLAGS_COMPILE is 13 KB) */
static char *long_word(void)
{
    static char word[3 * RACE_WORD_MAX];
    const int n = snprintf(word, sizeof word, "NIX_CFLAGS_COMPILE=");
    memset(word + n, 'x', sizeof word - 1 - (size_t)n);
    word[sizeof word - 1] = '\0';
    return word;
}

static void test_long_inherited_word(void)
{
    char *base_env[] = { "HOME=/h", long_word(), "PATH=/bin", NULL };
    RaceCommand c;
    char why[300] = "";
    RaceSetup s = setup_of("P911", "TR5", 0, RACE_TICKS_DRIVEN);   /* a car's photo */
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, long_word()) && has_env(&c, "HOME=/h") && has_env(&c, "PATH=/bin"));   /* whole, and the rest with it */
    car_race_command_free(&c);
    RaceSetup d = { 0 };   /* a piece's test drive */
    d.game = "/g/tnfs", d.cd = "/cd", d.project = "/p/loop", d.user = "/tmp/u", d.car = car_race_menu_car(3), d.piece = "loop";
    CHECK(car_race_command(&d, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, long_word()) && has_env(&c, "PATH=/bin"));
    car_race_command_free(&c);
}

/* the car page's dash view shortcuts: a window run that starts at the dash (view kind 0) in the window shape picked, at night and in the rain together when asked */
static void test_dash_start(void)
{
    char *base_env[] = { "HOME=/h", "TNFS_VIEW=1", "TNFS_SCREEN=21:9", "PATH=/bin", NULL };
    static const char *const SCREENS[] = { "TNFS_SCREEN=4:3", "TNFS_SCREEN=16:10", "TNFS_SCREEN=16:9", "TNFS_SCREEN=21:9" };
    RaceCommand c;
    char why[256];
    for (int i = 0; i < 4; ++i) {
        RaceSetup s = setup_of("P911", "TR5", 1, 0);
        s.dash_start = 1, s.screen = i + 1, s.weather = 2;   /* rain */
        CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
        CHECK(has_env(&c, "TNFS_VIEW=0") && has_env(&c, SCREENS[i]) && has_env(&c, "TNFS_WEATHER=rain") && has_env(&c, "TNFS_WIPERS=1"));
        car_race_command_free(&c);
    }
    RaceSetup plain = setup_of("P911", "TR5", 0, 0);
    CHECK(car_race_command(&plain, base_env, &c, why, sizeof why));
    CHECK(!has_env_key(&c, "TNFS_VIEW") && !has_env_key(&c, "TNFS_SCREEN"));   /* the Drive button's race is as before */
    car_race_command_free(&c);
    RaceSetup own = setup_of("P911", "TR5", 0, 0);   /* a car of the workspace, installed as a piece */
    own.car = NULL, own.project = NULL, own.car_piece = "mycar", own.dash_start = 1, own.screen = 2;
    CHECK(car_race_command(&own, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, "TNFS_VIEW=0") && has_env(&c, "TNFS_SCREEN=16:10"));
    car_race_command_free(&c);
}

static void test_command(void)
{
    char *base_env[] = { "HOME=/h", "TNFS_CAR_MASKS=/elsewhere", "TNFS_VIEW=1", "SDL_VIDEO_DRIVER=cocoa", "PATH=/bin", NULL };
    RaceCommand c;
    char why[300];
    /* Drive from here: a piece's drive that starts on a stage, at a node of its road; without it neither is said */
    RaceSetup h = { 0 };
    h.game = "/g/tnfs", h.cd = "/cd", h.user = "/tmp/u", h.car = car_race_menu_car(3), h.piece = "loop", h.from_stage = 2, h.from_node = 300;
    CHECK(car_race_command(&h, base_env, &c, why, sizeof why) && has_env(&c, "TNFS_DRIVE_STAGE=2") && has_env(&c, "TNFS_START_NODE=300"));
    CHECK(arg_pair(&c, "--type", "0"));
    car_race_command_free(&c);
    h.race = 2;
    CHECK(car_race_command(&h, base_env, &c, why, sizeof why) && arg_pair(&c, "--type", "0"));   /* Drive from here is a time trial */
    car_race_command_free(&c);
    h.from_stage = 0;
    CHECK(car_race_command(&h, base_env, &c, why, sizeof why) && arg_pair(&c, "--type", "2"));   /* the dialog's race */
    car_race_command_free(&c);
    h.race = 1;
    CHECK(car_race_command(&h, base_env, &c, why, sizeof why) && !has_env_key(&c, "TNFS_DRIVE_STAGE") && !has_env_key(&c, "TNFS_START_NODE"));
    car_race_command_free(&c);
    /* a car you drive, a photo: the car's number, alone, the project's masks and dash masks, the headless drivers, the follow view */
    RaceSetup s = setup_of("P911", "TR5", 1, RACE_TICKS_DRIVEN);
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(strcmp(c.argv[0], "/g/tnfs") == 0 && c.argv[c.argc] == NULL && c.envp[c.envc] == NULL);
    CHECK(arg_pair(&c, "--data", "/cd") && arg_pair(&c, "--user", "/tmp/u") && arg_pair(&c, "--drive", "TR5") && arg_pair(&c, "--car", "2") && arg_pair(&c, "--racers", "1"));
    CHECK(arg_pair(&c, "--node", "200") && arg_pair(&c, "--screenshot", "/tmp/f.ppm") && !has_arg(&c, "--type") && !has_arg(&c, "--mods"));
    CHECK(has_env(&c, "TNFS_CAR_MASKS=/p/proj/car_masks") && has_env(&c, "TNFS_DASH_MASKS=/p/proj/dash_masks"));
    CHECK(has_env(&c, "TNFS_VIEW=3") && has_env(&c, "SDL_VIDEO_DRIVER=dummy") && has_env(&c, "SDL_AUDIO_DRIVER=dummy") && has_env(&c, "SDL_RENDER_DRIVER=software"));
    CHECK(has_env(&c, "HOME=/h") && has_env(&c, "PATH=/bin"));
    CHECK(!has_env(&c, "TNFS_CAR_MASKS=/elsewhere") && !has_env(&c, "TNFS_VIEW=1") && !has_env(&c, "SDL_VIDEO_DRIVER=cocoa"));   /* the person's own do not change the test */
    CHECK(!has_env_key(&c, "TNFS_FOLLOW_CAR") && !has_env_key(&c, "TNFS_DRIVE_SEED"));
    CHECK(has_env(&c, "TNFS_MIDDAY=1"));   /* the sky and art of a race from the menus, not the orange morning a bare --drive takes */
    car_race_command_free(&c);
    /* the cockpit photo (dep98 item 2): the dash view (view kind 0) and the dash's gauge light, for a car you drive; the default keeps the follow view and the
     * profile's own gauge light, and a traffic or police car has no cockpit */
    s = setup_of("P911", "TR5", 1, RACE_TICKS_DRIVEN);
    s.cockpit = 1, s.gauge_set = 1, s.gauge_light = 5;
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, "TNFS_VIEW=0") && !has_env(&c, "TNFS_VIEW=3") && has_env(&c, "TNFS_GAUGE_LIGHT=5") && has_env(&c, "TNFS_DASH_MASKS=/p/proj/dash_masks"));
    car_race_command_free(&c);
    s.gauge_set = 0;
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, "TNFS_VIEW=0") && !has_env_key(&c, "TNFS_GAUGE_LIGHT"));   /* none chosen: the profile's own */
    car_race_command_free(&c);
    s = setup_of("P911", "TR5", 1, RACE_TICKS_DRIVEN);
    s.gauge_set = 1, s.gauge_light = 0;
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, "TNFS_VIEW=3") && has_env(&c, "TNFS_GAUGE_LIGHT=0"));   /* 0 is a choice (the exe's white), not "none" */
    car_race_command_free(&c);
    s = setup_of("Wagon", "CL1", 1, RACE_TICKS_TRAFFIC);
    s.cockpit = 1, s.gauge_set = 1, s.gauge_light = 5;
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, "TNFS_VIEW=3") && !has_env_key(&c, "TNFS_GAUGE_LIGHT"));   /* no cockpit for a traffic car, and no dash masks to light */
    car_race_command_free(&c);
    /* the same in a window: no screenshot, no headless drivers (the person's SDL ones stay), no view kind; the race in a window is Control Central's, whose --car
     * is the menu's number (00426620 turns it into the model): the RX-7 is 0 there, model 7 */
    s = setup_of("MRX7", "TR2", 0, 0);
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(arg_pair(&c, "--car", "0") && !has_arg(&c, "--node") && !has_arg(&c, "--screenshot"));
    CHECK(arg_pair(&c, "--type", "0") && !has_arg(&c, "--racers"));   /* T4: a time trial, the car alone (the window's race takes no --racers) */
    CHECK(has_env(&c, "SDL_VIDEO_DRIVER=cocoa") && !has_env_key(&c, "TNFS_VIEW") && has_env(&c, "TNFS_CAR_MASKS=/p/proj/car_masks"));
    CHECK(has_env(&c, "TNFS_MIDDAY=1"));
    car_race_command_free(&c);
    /* the 512TR (our test, T1): menu number 6 in a window, model 4 for a photo */
    s = setup_of("F512TR", "TR5", 0, 0);
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && arg_pair(&c, "--car", "6"));
    car_race_command_free(&c);
    s = setup_of("F512TR", "TR5", 0, RACE_TICKS_DRIVEN);
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && arg_pair(&c, "--car", "4"));
    car_race_command_free(&c);
    /* every drivable car: the menu's number turns back into its model as the game's table does */
    static const int HEAD_TO_HEAD[8] = { 7, 6, 0, 2, 3, 5, 4, 1 };   /* 00426620 */
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        const ExportCar *car = car_export_car(i);
        if (car->kind != EXPORT_DRIVABLE) continue;
        const int pick = car_race_menu_pick(car->model);
        if (car->model == EXPORT_WARRIOR_MODEL) CHECK_EQ_INT(pick, 11);   /* past the table's eight swaps the number is the model (00426620) */
        else CHECK(pick >= 0 && pick < 8 && HEAD_TO_HEAD[pick] == car->model);
    }
    /* dep120: the Warrior drives in a window and poses for a photo by the same number; the numbers between the eight and it are no car */
    CHECK(car_race_menu_car(11) != NULL && car_race_menu_car(11) == car_export_car(index_of("Traffc")));
    CHECK(car_race_menu_car(8) == NULL && car_race_menu_car(10) == NULL && car_race_menu_car(12) == NULL);
    s = setup_of("Traffc", "CL1", 0, 0);
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && arg_pair(&c, "--car", "11") && arg_pair(&c, "--type", "0"));
    car_race_command_free(&c);
    s = setup_of("Traffc", "CL1", 0, RACE_TICKS_DRIVEN);
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && arg_pair(&c, "--car", "11"));
    car_race_command_free(&c);
    CHECK_EQ_INT(car_race_menu_pick(-1), -1);
    CHECK_EQ_INT(car_race_menu_pick(8), -1);
    /* a traffic car: a race with traffic (type 1), the first car for the player, the slot followed and the seed of the draw, no dash masks */
    s = setup_of("Wagon", "CL1", 1, RACE_TICKS_TRAFFIC);
    s.slot = 4, s.seed = RACE_SEED_FIRST + 3;
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(arg_pair(&c, "--type", "1") && arg_pair(&c, "--car", "0") && !has_arg(&c, "--racers") && arg_pair(&c, "--node", "800"));
    CHECK(has_env(&c, "TNFS_FOLLOW_CAR=4") && has_env(&c, "TNFS_DRIVE_SEED=11115") && !has_env_key(&c, "TNFS_DASH_MASKS"));
    CHECK(has_env(&c, "TNFS_FOLLOW_SETTLE=64"));   /* T3: the frame waits until the car has been out on the road a while (it is parked off it before) */
    car_race_command_free(&c);
    s = setup_of("Wagon", "CL1", 0, 1);   /* a probe follows nothing and waits for nothing */
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && !has_env_key(&c, "TNFS_FOLLOW_SETTLE") && !has_env_key(&c, "TNFS_FOLLOW_CAR"));
    car_race_command_free(&c);
    /* in a window the player drives the same car as in a photo: its menu number (T2: the window says which car that is) */
    s = setup_of("JETTA", "CL1", 0, 0);
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && arg_pair(&c, "--type", "1"));
    {
        char pick[8];
        snprintf(pick, sizeof pick, "%d", car_race_menu_pick(RACE_TRAFFIC_PLAYER_MODEL));
        CHECK(arg_pair(&c, "--car", pick));
    }
    car_race_command_free(&c);
    CHECK(car_race_player_label(car_export_car(index_of("JETTA"))) != NULL && strcmp(car_race_player_label(car_export_car(index_of("JETTA"))), "Toyota Supra Turbo") == 0);
    CHECK(strcmp(car_race_player_label(car_export_car(index_of("F512TR"))), "Ferrari 512 TR") == 0);
    /* what a race in a window is, said plainly (T2): who drives what, and where the tested car is */
    char note[400];
    car_race_note(car_export_car(index_of("JETTA")), "CL1", note, sizeof note);
    CHECK(strstr(note, "You drive the Toyota Supra Turbo on Coastal 1") != NULL && strstr(note, "Jetta") != NULL && strstr(note, "traffic") != NULL);
    CHECK(strstr(note, "at random") != NULL && strstr(note, "In-game photo") != NULL);   /* the window's draw is the game's own: not every race has it */
    car_race_note(car_export_car(index_of("COPMUST")), "AL2", note, sizeof note);
    CHECK(strstr(note, "You drive the Toyota Supra Turbo on Alpine 2") != NULL && strstr(note, "Police Mustang") != NULL);
    car_race_note(car_export_car(index_of("F512TR")), "TR5", note, sizeof note);
    CHECK(strstr(note, "You drive the Ferrari 512 TR on Rusty Springs") != NULL && strstr(note, "traffic") == NULL);
    car_race_note(NULL, "TR5", note, sizeof note);
    CHECK(note[0] == '\0');
    /* the police car the same */
    s = setup_of("COPMUST", "AL2", 0, RACE_TICKS_POLICE);
    s.slot = 2;
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && arg_pair(&c, "--type", "1") && arg_pair(&c, "--node", "250"));
    CHECK(has_env(&c, "TNFS_POLICE_NEAR=15") && has_env(&c, "TNFS_FOLLOW_CAR=2"));   /* the police put behind the player, chasing: the camera on it has it at any tick */
    CHECK(!has_env_key(&c, "TNFS_FOLLOW_SETTLE"));   /* the police car is on the road from the start */
    car_race_command_free(&c);
    s = setup_of("Wagon", "CL1", 0, 0);   /* the police are put near only for a photo of the police car; a window waits for nothing */
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && !has_env_key(&c, "TNFS_POLICE_NEAR") && !has_env_key(&c, "TNFS_FOLLOW_SETTLE"));
    car_race_command_free(&c);
    /* a circuit has no traffic: refused, with the way out; a track that is not one; a setup that is not whole */
    s = setup_of("Wagon", "TR5", 0, 0);
    CHECK(!car_race_command(&s, base_env, &c, why, sizeof why) && strstr(why, "no traffic") != NULL && strstr(why, "Rusty Springs") != NULL);
    s = setup_of("P911", "NOPE", 0, 0);
    CHECK(!car_race_command(&s, base_env, &c, why, sizeof why) && strstr(why, "not a track") != NULL);
    s = setup_of("P911", "TR5", 0, RACE_TICKS_DRIVEN);
    s.shot = NULL;
    CHECK(!car_race_command(&s, base_env, &c, why, sizeof why));
    s.game = NULL;
    CHECK(!car_race_command(&s, base_env, &c, why, sizeof why));
    /* a long environment (a shell's has a hundred words and more) goes through */
    static char words[300][32];
    char *big[301];
    for (int i = 0; i < 300; ++i) snprintf(words[i], sizeof words[i], "VAR%d=value", i), big[i] = words[i];
    big[300] = NULL;
    s = setup_of("P911", "TR5", 0, 0);
    CHECK(car_race_command(&s, big, &c, why, sizeof why) && c.envc >= 300);
    car_race_command_free(&c);
}

/* an installed track (item 6): the game gets --mods of its folder and --drive its id; the window's race only, a car you drive only */
static void test_installed_track_command(void)
{
    char *base_env[] = { "HOME=/h", "PATH=/bin", NULL };
    RaceCommand c;
    char why[300];
    RaceSetup s = setup_of("P911", "my-track", 0, 0);
    s.track_mods = "/u/mods/my-track";
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
    CHECK(arg_pair(&c, "--mods", "/u/mods/my-track") && arg_pair(&c, "--drive", "my-track") && arg_pair(&c, "--type", "0") && arg_pair(&c, "--user", "/tmp/u"));
    CHECK(has_env(&c, "TNFS_CAR_MASKS=/p/proj/car_masks") && has_env(&c, "TNFS_DASH_MASKS=/p/proj/dash_masks"));
    car_race_command_free(&c);
    s = setup_of("Wagon", "my-track", 0, 0);   /* a traffic car: the installed track has no traffic here */
    s.track_mods = "/u/mods/my-track";
    CHECK(!car_race_command(&s, base_env, &c, why, sizeof why) && strstr(why, "no traffic") != NULL);
    s = setup_of("P911", "../x", 0, 0);   /* an id that is not one is never given to the game */
    s.track_mods = "/u/mods/x";
    CHECK(!car_race_command(&s, base_env, &c, why, sizeof why) && strstr(why, "not an installed track's id") != NULL);
    s = setup_of("P911", "TR5", 0, 0);   /* no folder: a track of the table, as ever, with no --mods */
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && !has_arg(&c, "--mods") && has_env_key(&c, "TNFS_CAR_MASKS") && has_env_key(&c, "TNFS_DASH_MASKS"));
    car_race_command_free(&c);
    s.tweaked = 1;   /* the car's tweak is installed in the player folder: its masks come with it */
    CHECK(car_race_command(&s, base_env, &c, why, sizeof why) && !has_env_key(&c, "TNFS_CAR_MASKS") && !has_env_key(&c, "TNFS_DASH_MASKS") && arg_pair(&c, "--drive", "TR5"));
    car_race_command_free(&c);
}

static void write_text_file(const char *path, const char *text, mode_t mode);

static void make_card(const char *mods, const char *folder, const char *text)
{
    char dir[600], path[700];
    snprintf(dir, sizeof dir, "%s/%s", mods, folder);
    mkdir(mods, 0755), mkdir(dir, 0755);
    snprintf(path, sizeof path, "%s/mod.ini", dir);
    write_text_file(path, text, 0644);
}

/* the installed tracks of a player folder: tracks only, by name, a card that names another id than its folder left out */
static void test_installed_tracks_scan(void)
{
    char user[600], mods[700];
    snprintf(user, sizeof user, "%s/scan_user", base);
    mkdir(user, 0755);
    snprintf(mods, sizeof mods, "%s/mods", user);
    RaceModTrack t[RACE_MOD_TRACKS];
    CHECK(race_mods_scan(user, t, RACE_MOD_TRACKS) == 0);   /* no mods folder */
    make_card(mods, "zeta-ring", "id=zeta-ring\nname=Zeta Ring\nversion=1.0\ntype=track\nstem=ZR\n");
    make_card(mods, "alpha-pass", "id=alpha-pass\nname=Alpha Pass\nversion=1.0\ntype=track\nstem=AP\n");
    make_card(mods, "some-car", "id=some-car\nname=Some Car\nversion=1.0\ntype=car\nstem=SC\n");
    make_card(mods, "liar", "id=other-id\nname=Liar\nversion=1.0\ntype=track\nstem=LI\n");
    make_card(mods, "broken", "this is not a card\n");
    const int n = race_mods_scan(user, t, RACE_MOD_TRACKS);
    CHECK(n == 2);
    CHECK(n == 2 && strcmp(t[0].id, "alpha-pass") == 0 && strcmp(t[0].label, "Alpha Pass") == 0 && strcmp(t[1].id, "zeta-ring") == 0);
    CHECK(n == 2 && strstr(t[0].dir, "/mods/alpha-pass") != NULL);
    CHECK(race_mods_scan(user, t, 1) == 1);   /* the cap */
}

static void test_tracks(void)
{
    CHECK(car_race_track_count() == 16);
    CHECK(car_race_track(-1) == NULL && car_race_track(16) == NULL);
    int stages = 0;
    for (int i = 0; i < car_race_track_count(); ++i) stages += car_race_track(i)->stage;
    CHECK_EQ_INT(stages, 9);
    /* the circuits, by the names of the game's menu; TR5 is Rusty Springs' rally road */
    static const struct { const char *stem, *label; } CIRCUITS[] = { { "TR1", "Rusty Springs" }, { "TR2", "Autumn Valley" }, { "TR6", "Burnt Sienna" },
                                                              { "TR3", "Vertigo Ridge" }, { "TR7", "Transtropolis" }, { "TR4", "Lost Vegas (no night)" }, { "TR5", "Rusty Springs rally" } };
    for (size_t i = 0; i < sizeof CIRCUITS / sizeof CIRCUITS[0]; ++i) CHECK(strcmp(car_race_track_label(CIRCUITS[i].stem), CIRCUITS[i].label) == 0);
    CHECK(strcmp(car_race_track_label("tr5"), "Rusty Springs rally") == 0 && strcmp(car_race_track_label("XX9"), "XX9") == 0 && strcmp(car_race_track_label(NULL), "") == 0);
    CHECK(car_race_track_find("tr5") == car_race_track_find("TR5") && car_race_track_find("TR5") >= 0 && car_race_track_find("XX9") < 0 && car_race_track_find(NULL) < 0);
    CHECK(strcmp(car_race_track(car_race_default_track(car_export_car(index_of("P911"))))->stem, "TR5") == 0);   /* Rusty Springs' rally road: the night reference */
    CHECK(strcmp(car_race_track(car_race_default_track(car_export_car(index_of("Wagon"))))->stem, "CL1") == 0);   /* a stage: the circuits have no traffic */
    CHECK(car_race_track(car_race_default_track(car_export_car(index_of("COPMUST"))))->stage);
    CHECK_EQ_INT(car_race_photo_ticks(car_export_car(index_of("P911"))), RACE_TICKS_DRIVEN);
    CHECK_EQ_INT(car_race_photo_ticks(car_export_car(index_of("Wagon"))), RACE_TICKS_TRAFFIC);
    CHECK_EQ_INT(car_race_photo_ticks(car_export_car(index_of("COPMUST"))), RACE_TICKS_POLICE);
}

static void read_all(const char *path, char *out, size_t cap)
{
    FILE *f = fopen(path, "rb");
    out[0] = '\0';
    if (f != NULL) {
        const size_t n = fread(out, 1, cap - 1, f);
        out[n] = '\0';
        fclose(f);
    }
}

static void write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && fputs(text, f) >= 0);
    if (f != NULL) fclose(f);
}

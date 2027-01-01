/* test_editor_car_race.c: the player folders, Studio settings and the log. Part of that file: included there, after its helpers, so one run counts every check. */

/* the interactive runs show the game as the player set it up; the photos keep the fixed values; the player's files are not touched */
static void test_player_dir(void)
{
    char dir[64];
    CHECK(car_race_player_dir("/u/mine", "/lib/Spirited Drive/", dir, sizeof dir) && strcmp(dir, "/u/mine") == 0);   /* --user wins */
    CHECK(car_race_player_dir(NULL, "/lib/Spirited Drive/", dir, sizeof dir) && strcmp(dir, "/lib/Spirited Drive") == 0);   /* a normal start: the game's own folder, the slash dropped */
    CHECK(car_race_player_dir("", "/lib/Spirited Drive", dir, sizeof dir) && strcmp(dir, "/lib/Spirited Drive") == 0);
    CHECK(!car_race_player_dir(NULL, NULL, dir, sizeof dir) && dir[0] == '\0');
    CHECK(!car_race_player_dir(NULL, "/a/very/long/folder/name/that/does/not/fit/in/sixty/four/bytes/at/all/", dir, sizeof dir) && dir[0] == '\0');
}

/* what Studio reads of the player's own folder: how the Preview draws */
static void test_player_options(void)
{
    char temp[1024], user[1100], mine[1100], why[300], path[1200];
    CHECK(car_race_temp(temp, sizeof temp, user, sizeof user, why, sizeof why));
    snprintf(mine, sizeof mine, "%s/player", temp);
    CHECK(mkdir(mine, 0777) == 0);
    snprintf(path, sizeof path, "%s/restomod.cfg", mine);
    write_text(path, "render_scale=3\nshine_soft=0\n");
    car_race_set_player(mine);
    CHECK_EQ_INT(car_race_player_shine_soft(), 0);
    CHECK_EQ_INT(car_race_player_render_scale(), 3);
    car_race_set_player("");
    CHECK_EQ_INT(car_race_player_shine_soft(), 1);   /* no player files: Restomod's default, on */
    CHECK_EQ_INT(car_race_player_render_scale(), 2);
    car_race_set_player(NULL);
    CHECK(car_race_temp_remove(temp));
}

static int file_has(const char *dir, const char *name, const char *needle)
{
    char path[1300], text[900];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (access(path, R_OK) != 0) return 0;
    read_all(path, text, sizeof text);
    return strstr(text, needle) != NULL;
}

static void put(const char *dir, const char *name, const char *text)
{
    char path[1300];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    write_text(path, text);
}

static int mkdir_both(const char *dir)
{
    char parent[1100];
    snprintf(parent, sizeof parent, "%s", dir);
    *strrchr(parent, '/') = '\0';
    return mkdir(parent, 0777) == 0 && mkdir(dir, 0777) == 0;
}

/* Studio's own game settings, in a folder of its own: a run starts from them and leaves what the game saved */
static void test_studio_settings(void)
{
    char temp[1024], user[1100], mine[1100], why[300], path[1300];
    CHECK(car_race_temp(temp, sizeof temp, user, sizeof user, why, sizeof why));
    snprintf(mine, sizeof mine, "%s/prefs/game-settings", temp);   /* neither level is there yet */
    car_race_set_studio(mine);
    RaceLook look = car_race_look_default();
    CHECK(car_race_user_files(user, 1, &look, why, sizeof why));
    CHECK(car_race_studio_settings(user, why, sizeof why));   /* the first run: nothing kept yet */
    put(user, "config.dat", "music-off");
    put(user, "controls.cfg", "steer=axis1\n");
    put(user, "restomod.cfg", "render_scale=3\nlight_time=night\nhud_units=metric\nprofile=restomod\n");
    snprintf(path, sizeof path, "%s/port.cfg", user);
    CHECK(remove(path) == 0);   /* the game moves port.cfg into the mode's file */
    CHECK(mkdir_both(mine));
    put(mine, "port.cfg", "profile=stock\n");
    CHECK(car_race_studio_keep(user, why, sizeof why));
    CHECK(file_has(mine, "config.dat", "music-off") && file_has(mine, "controls.cfg", "steer=axis1") && file_has(mine, "restomod.cfg", "render_scale=3"));
    snprintf(path, sizeof path, "%s/port.cfg", mine);
    CHECK(access(path, F_OK) != 0);   /* the game moved port.cfg into restomod.cfg: none is kept */

    CHECK(car_race_temp_remove(temp));
    char temp2[1024], user2[1100];
    CHECK(car_race_temp(temp2, sizeof temp2, user2, sizeof user2, why, sizeof why));
    snprintf(mine, sizeof mine, "%s/kept", temp2);
    CHECK(mkdir(mine, 0777) == 0);
    put(mine, "config.dat", "music-off");
    put(mine, "controls.cfg", "steer=axis1\n");
    put(mine, "restomod.cfg", "render_scale=3\nlight_time=night\nhud_units=metric\nprofile=stock\n");
    put(mine, "stock.cfg", "hud_units=imperial\n");
    put(mine, "port.cfg", "profile=stock\nfullscreen=1\nrefresh_hz=144\n");
    car_race_set_studio(mine);
    CHECK(car_race_user_files(user2, 0, &look, why, sizeof why));   /* this run is by day */
    CHECK(car_race_studio_settings(user2, why, sizeof why));
    CHECK(file_has(user2, "config.dat", "music-off") && file_has(user2, "controls.cfg", "steer=axis1") && file_has(user2, "stock.cfg", "hud_units=imperial"));
    CHECK(file_has(user2, "restomod.cfg", "render_scale=3\n") && !file_has(user2, "restomod.cfg", "render_scale=2\n"));   /* the kept graphics in place of the fixed ones */
    CHECK(file_has(user2, "restomod.cfg", "hud_units=metric"));   /* every other key comes along */
    CHECK(file_has(user2, "restomod.cfg", "light_time=day\n") && !file_has(user2, "restomod.cfg", "light_time=night"));   /* what the run sets wins */
    CHECK(!file_has(user2, "restomod.cfg", "profile=stock"));
    CHECK(file_has(user2, "port.cfg", "refresh_hz=144\n") && file_has(user2, "port.cfg", "profile=restomod\n") && !file_has(user2, "port.cfg", "profile=stock") && !file_has(user2, "port.cfg", "fullscreen=1"));
    car_race_set_studio("");
    CHECK(car_race_studio_keep(user2, why, sizeof why) && car_race_studio_settings(user2, why, sizeof why));   /* no folder: nothing to do */
    car_race_set_studio(mine);
    CHECK(car_race_studio_window(why, sizeof why));   /* "Change in the game...": the game reads its mode from port.cfg alone, else it opens in Stock */
    CHECK(file_has(mine, "port.cfg", "profile=restomod\n") && !file_has(mine, "port.cfg", "profile=stock") && file_has(mine, "port.cfg", "refresh_hz=144\n") && !file_has(mine, "port.cfg", "fullscreen="));
    CHECK(file_has(mine, "restomod.cfg", "fullscreen=0\n"));
    car_race_set_studio("");
    CHECK(car_race_temp_remove(temp2));
}

/* each controller model's own file (controls/, control_banks.h) goes where controls.cfg goes: the player's to a drive, what a drive changed to Studio's folder and back */
#define BANK "controls/A Wheel (046d-c24f).controls"
static void test_studio_controls_files(void)
{
    char temp[1024], user[1100], mine[1100], player[1100], why[300], path[1300];
    CHECK(car_race_temp(temp, sizeof temp, user, sizeof user, why, sizeof why));
    snprintf(player, sizeof player, "%s/player", temp);
    snprintf(path, sizeof path, "%s/controls", player);
    CHECK(mkdir(player, 0777) == 0 && mkdir(path, 0777) == 0);
    put(player, BANK, "deadzone=7\n");
    car_race_set_player(player);
    CHECK(car_race_player_whole(user, why, sizeof why));   /* Track light's drive: the player's own */
    CHECK(file_has(user, BANK, "deadzone=7"));

    snprintf(mine, sizeof mine, "%s/prefs/game-settings", temp);
    car_race_set_studio(mine);
    CHECK(!car_race_studio_own());
    CHECK(car_race_studio_settings(user, why, sizeof why));
    CHECK(car_race_studio_keep(user, why, sizeof why));
    CHECK(!car_race_studio_own());   /* nothing changed: nothing kept */
    put(user, BANK, "deadzone=9\n");   /* set up again in the drive */
    CHECK(car_race_studio_keep(user, why, sizeof why));
    CHECK(car_race_studio_own() && file_has(mine, BANK, "deadzone=9"));

    char temp2[1024], user2[1100];
    CHECK(car_race_temp(temp2, sizeof temp2, user2, sizeof user2, why, sizeof why));
    CHECK(car_race_studio_settings(user2, why, sizeof why));
    CHECK(file_has(user2, BANK, "deadzone=9"));
    CHECK(car_race_studio_copy(CAR_RACE_MODE_RESTOMOD, why, sizeof why));   /* "use the installed game's" */
    CHECK(file_has(mine, BANK, "deadzone=7"));
    CHECK(car_race_studio_reset(why, sizeof why));
    snprintf(path, sizeof path, "%s/" BANK, mine);
    CHECK(access(path, F_OK) != 0 && !car_race_studio_own());

    car_race_set_studio("");
    car_race_set_player("");
    CHECK(car_race_temp_remove(temp2));
    CHECK(car_race_temp_remove(temp));
}

/* a drive nobody changed anything in gives Studio no settings of its own, whatever the game rewrites by itself (port.cfg moved into the mode's file, camera_kind, config.dat from the CD) */
static void test_studio_unchanged(void)
{
    char temp[1024], user[1100], mine[1100], why[300], path[1300], port[900], both[2000];
    CHECK(car_race_temp(temp, sizeof temp, user, sizeof user, why, sizeof why));
    snprintf(mine, sizeof mine, "%s/prefs/game-settings", temp);
    car_race_set_studio(mine);
    const RaceLook look = car_race_look_default();
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why) && car_race_studio_settings(user, why, sizeof why));
    snprintf(path, sizeof path, "%s/port.cfg", user);
    read_all(path, port, sizeof port);
    CHECK(remove(path) == 0);
    put(user, "port.cfg", "profile=restomod\npsx_dir=\n");
    char mode[900];
    snprintf(path, sizeof path, "%s/restomod.cfg", user);
    read_all(path, mode, sizeof mode);
    snprintf(both, sizeof both, "%scamera_kind=0\nedition=studio-test\n%s", mode, port);
    put(user, "restomod.cfg", both);
    put(user, "config.dat", "from-the-cd");
    CHECK(car_race_studio_keep(user, why, sizeof why));
    CHECK(!car_race_studio_own());

    CHECK(car_race_studio_settings(user, why, sizeof why));   /* the next run: now one setting changes */
    snprintf(both, sizeof both, "%shud_units=imperial\n", mode);
    put(user, "restomod.cfg", both);
    CHECK(car_race_studio_keep(user, why, sizeof why));
    CHECK(car_race_studio_own());
    CHECK(!file_has(mine, "restomod.cfg", "edition="));   /* the run's own: never kept */

    /* nothing installed, so no config.dat before: what the first run's game made is remembered, and a later change in it alone is kept */
    CHECK(car_race_studio_reset(why, sizeof why));
    snprintf(path, sizeof path, "%s/config.base", mine);   /* and the one the first run above left */
    CHECK(remove(path) == 0);
    put(user, "config.dat", "made-by-the-game");
    CHECK(car_race_studio_settings(user, why, sizeof why));
    snprintf(path, sizeof path, "%s/config.dat", user);
    CHECK(remove(path) == 0 || errno == ENOENT);
    CHECK(car_race_studio_settings(user, why, sizeof why));
    put(user, "config.dat", "made-by-the-game");
    CHECK(car_race_studio_keep(user, why, sizeof why));
    CHECK(!car_race_studio_own());
    snprintf(path, sizeof path, "%s/config.dat", user);
    CHECK(remove(path) == 0);
    CHECK(car_race_studio_settings(user, why, sizeof why));
    CHECK(file_has(user, "config.dat", "made-by-the-game"));
    put(user, "config.dat", "music-turned-off");
    CHECK(car_race_studio_keep(user, why, sizeof why));
    CHECK(file_has(mine, "config.dat", "music-turned-off"));
    CHECK(car_race_temp_remove(temp));
    car_race_set_studio("");
}

/* The Drive settings of Studio's Settings window: the installed game's until Studio has its own; its own copied from one of the installed game's modes, or dropped again */
static void test_studio_from_installed(void)
{
    char temp[1024], user[1100], mine[1100], theirs[1100], why[300];
    CHECK(car_race_temp(temp, sizeof temp, user, sizeof user, why, sizeof why));
    snprintf(mine, sizeof mine, "%s/prefs/game-settings", temp);
    snprintf(theirs, sizeof theirs, "%s/installed", temp);
    CHECK(mkdir(theirs, 0777) == 0);
    put(theirs, "config.dat", "installed-config");
    put(theirs, "controls.cfg", "steer=axis7\n");
    put(theirs, "port.cfg", "profile=stock\nrefresh_hz=120\n");
    put(theirs, "restomod.cfg", "render_scale=3\nhud_units=metric\n");
    put(theirs, "stock.cfg", "render_scale=1\nhud_units=imperial\n");
    car_race_set_player(theirs);
    car_race_set_studio(mine);
    const RaceLook look = car_race_look_default();
    CHECK(!car_race_studio_own());
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why) && car_race_studio_settings(user, why, sizeof why));
    CHECK(file_has(user, "config.dat", "installed-config") && file_has(user, "controls.cfg", "steer=axis7") && file_has(user, "restomod.cfg", "render_scale=3\n") && file_has(user, "port.cfg", "refresh_hz=120\n"));
    CHECK(!car_race_studio_own());   /* reading made nothing of Studio's */

    CHECK(car_race_studio_copy(CAR_RACE_MODE_STOCK, why, sizeof why));
    CHECK(car_race_studio_own());
    CHECK(file_has(mine, "restomod.cfg", "render_scale=1") && file_has(mine, "restomod.cfg", "hud_units=imperial") && file_has(mine, "config.dat", "installed-config"));
    put(theirs, "config.dat", "changed-later");
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why) && car_race_studio_settings(user, why, sizeof why));
    CHECK(file_has(user, "config.dat", "installed-config") && file_has(user, "restomod.cfg", "render_scale=1\n"));   /* Studio's own now */

    CHECK(car_race_studio_reset(why, sizeof why));
    CHECK(!car_race_studio_own());
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why) && car_race_studio_settings(user, why, sizeof why));
    CHECK(file_has(user, "config.dat", "changed-later"));

    car_race_set_player("");
    CHECK(!car_race_studio_copy(CAR_RACE_MODE_RESTOMOD, why, sizeof why) && why[0] != '\0');   /* no installed game's folder: said, nothing made */
    CHECK(!car_race_studio_own());
    car_race_set_studio("");
    CHECK(car_race_temp_remove(temp));
}

static void test_files_and_temp(void)
{
    char temp[1024], user[1100], why[300], text[400], path[1200];
    CHECK(car_race_temp(temp, sizeof temp, user, sizeof user, why, sizeof why));
    CHECK(strstr(temp, "studio-race-") != NULL && strcmp(user + strlen(temp), "/user") == 0);
    struct stat st;
    CHECK(stat(user, &st) == 0 && S_ISDIR(st.st_mode));
    /* T5: Restomod whole, whatever the player's own settings: the mode, and the look's keys written out (the table could change under them) */
    RaceLook look = car_race_look_default();
    CHECK(look.reflections && look.car_colours && look.soft_shadow && look.texture_filter && look.scale == 2);   /* T6: all on, full detail */
    CHECK(car_race_user_files(user, 1, &look, why, sizeof why));
    snprintf(path, sizeof path, "%s/port.cfg", user);
    read_all(path, text, sizeof text);
    CHECK(strcmp(text, "profile=restomod\nfullscreen=0\n") == 0);
    snprintf(path, sizeof path, "%s/restomod.cfg", user);
    read_all(path, text, sizeof text);
    CHECK(strstr(text, "light_time=night\n") != NULL && strstr(text, "light_effects=1\n") != NULL && strstr(text, "render_scale=2\n") != NULL);
    CHECK(strstr(text, "body_shine=4\n") != NULL && strstr(text, "car_colours=1\n") != NULL && strstr(text, "car_soft_shadow=1\n") != NULL);
    CHECK(strstr(text, "texture_filter=1\n") != NULL && strstr(text, "extra_liveries=0\n") != NULL);   /* the project's livery, never another */
    CHECK(strstr(text, "fullscreen=0\n") != NULL);   /* the game the Studio starts (a test drive, a race, a photo) is in a window: its profile starts full screen */
    look.reflections = 0, look.texture_filter = 0, look.scale = 1;   /* T6: the switches */
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why));
    read_all(path, text, sizeof text);
    CHECK(strstr(text, "light_time=day\n") != NULL && strstr(text, "body_shine=0\n") != NULL && strstr(text, "texture_filter=0\n") != NULL);
    CHECK(strstr(text, "render_scale=1\n") != NULL && strstr(text, "car_colours=1\n") != NULL);
    char off[200];
    car_race_look_off(&look, off, sizeof off);   /* what the summary says was off */
    CHECK(strstr(off, "Reflections") != NULL && strstr(off, "Texture filter") != NULL && strstr(off, "640x480") != NULL && strstr(off, "Car colours") == NULL);
    look = car_race_look_default();
    car_race_look_off(&look, off, sizeof off);
    CHECK(off[0] == '\0');
    look.scale = 1;   /* the scale alone */
    car_race_look_off(&look, off, sizeof off);
    CHECK(strcmp(off, "640x480") == 0);
    look = (RaceLook){ 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0 };   /* every switch off: each key at 0, none read into another */
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why));
    read_all(path, text, sizeof text);
    CHECK(strstr(text, "body_shine=0\n") != NULL && strstr(text, "car_colours=0\n") != NULL && strstr(text, "car_soft_shadow=0\n") != NULL);
    CHECK(strstr(text, "texture_filter=0\n") != NULL && strstr(text, "render_scale=2\n") != NULL && strstr(text, "light_effects=1\n") != NULL);
    car_race_look_off(&look, off, sizeof off);
    CHECK(strcmp(off, "Reflections, Car colours, Soft shadow, Texture filter off") == 0);
    char small[12];   /* a short buffer: cut, still a string */
    car_race_look_off(&look, small, sizeof small);
    CHECK(strlen(small) < sizeof small);
    /* W5: Preview's colour: the catalogue paint of the car's model, the game's own digit (2 + k) at that model's place; none: the lines stay as they were */
    look = car_race_look_default();
    CHECK(look.paint == 0 && look.paint_model == 0);
    const ExportCar *drivable = car_export_car(0);   /* the colour a card has is the digit the game knows it by; any other colour, a traffic car or none: own */
    CHECK(drivable != NULL && drivable->model >= 0 && car_paint_count(drivable->model) > 1);
    CHECK(car_race_paint_digit(drivable, car_paint(drivable->model, 0)->rgb) == 2);
    const uint8_t odd[3] = { 1, 2, 3 };
    CHECK(car_race_paint_digit(drivable, odd) == 0 && car_race_paint_digit(drivable, NULL) == 0 && car_race_paint_digit(NULL, odd) == 0);
    CHECK(car_race_paint_digit(car_export_car(EXPORT_CARS - 1), car_paint(drivable->model, 0)->rgb) == 0);   /* the police car: no table */
    look.paint_model = 5, look.paint = 2 + 3;
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why));
    read_all(path, text, sizeof text);
    CHECK(strstr(text, "extra_liveries=1\n") != NULL && strstr(text, "car_paint=000005\n") != NULL);   /* digit 5 at index 5 (the file's digits stop there) */
    look.paint_model = 11, look.paint = 2 + 12;   /* the last car, a hex digit */
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why));
    read_all(path, text, sizeof text);
    CHECK(strstr(text, "car_paint=00000000000e\n") != NULL && strstr(text, "extra_liveries=1\n") != NULL && strstr(text, "extra_liveries=0\n") == NULL);
    look.paint_model = 12, look.paint = 3;   /* out of the table: refused, nothing is half written */
    CHECK(!car_race_user_files(user, 0, &look, why, sizeof why) && strstr(why, "paint") != NULL);
    look.paint_model = 2, look.paint = 0;   /* own colour: as before */
    CHECK(car_race_user_files(user, 0, &look, why, sizeof why));
    read_all(path, text, sizeof text);
    CHECK(strstr(text, "extra_liveries=0\n") != NULL && strstr(text, "car_paint") == NULL);
    CHECK(car_race_user_files(user, 0, NULL, why, sizeof why));   /* none: the default */
    read_all(path, text, sizeof text);
    CHECK(strstr(text, "render_scale=2\n") != NULL && strstr(text, "body_shine=4\n") != NULL);
    CHECK(strncmp(user, getenv("TMPDIR"), strlen(getenv("TMPDIR"))) == 0);   /* in the temp folder, never the player's own */
    CHECK(!car_race_user_files("/nonexistent-folder/user", 0, NULL, why, sizeof why) && strstr(why, "cannot write") != NULL);
    CHECK(car_race_temp_remove(temp) && stat(temp, &st) != 0);
    CHECK(car_race_temp_remove(temp));   /* already gone: fine */
    /* only what car_race_temp made is ever removed */
    char other[1100];
    snprintf(other, sizeof other, "%s/keep-me", base);
    mkdir(other, 0777);
    CHECK(!car_race_temp_remove(other) && stat(other, &st) == 0);
    CHECK(!car_race_temp_remove(NULL) && !car_race_temp_remove("/"));
    rmdir(other);
}

static void test_log(void)
{
    const char *log = "line\nrace car: slot 0 is TSupra\nrace car: slot 1 is LDiabl\nrace car: slot 3 is Wagon\nrace car: slot 4 is axxess\n";
    CHECK_EQ_INT(car_race_find_slot(log, "WAGON"), 3);
    CHECK_EQ_INT(car_race_find_slot(log, "axxess"), 4);
    CHECK_EQ_INT(car_race_find_slot(log, "AXXESS"), 4);
    CHECK_EQ_INT(car_race_find_slot(log, "probe"), -1);
    CHECK_EQ_INT(car_race_find_slot("", "Wagon"), -1);
    CHECK_EQ_INT(car_race_find_slot("race car: slot x is Wagon\n", "Wagon"), -1);
    CHECK_EQ_INT(car_race_find_slot("race car: slot 2 is CopMust", "COPMUST"), 2);
    CHECK_EQ_INT(car_race_line_kind("tick 60 (phase 1): node 20", 26), RACE_LINE_PLAIN);
    CHECK_EQ_INT(car_race_line_kind("car mask: /p/car_masks/Wagon/side_mask.png", 42), RACE_LINE_MASK);
    CHECK_EQ_INT(car_race_line_kind("platform: cannot read /p/TSupra/frnt_mask.png: Couldn't open /p", 64), RACE_LINE_NOTE);
    CHECK_EQ_INT(car_race_line_kind("platform: cannot read /p/x.cfm: Couldn't open /p", 47), RACE_LINE_ERROR);
    CHECK_EQ_INT(car_race_line_kind("FATAL: no game data", 19), RACE_LINE_ERROR);
    CHECK_EQ_INT(car_race_line_kind("car mask: cannot read it", 24), RACE_LINE_ERROR);
    CHECK_EQ_INT(car_race_line_kind("track not found", 15), RACE_LINE_ERROR);
    CHECK_EQ_INT(car_race_line_kind("", 0), RACE_LINE_PLAIN);
    const char *noisy = "a\nplatform: cannot read /p/TSupra/a_mask.png: Couldn't open /p\nb\nplatform: cannot read /p/TSupra/b_mask.png: Couldn't open /p\nplatform: cannot read /p/x.cfm: Couldn't open /p\n";
    CHECK_EQ_INT(car_race_count_notes(noisy, strlen(noisy)), 2);   /* the two masks; the car file is an error */
    CHECK_EQ_INT(car_race_count_notes("", 0), 0);
    { const char *last = "platform: cannot read /p/q_mask.png: Couldn't open /p"; CHECK_EQ_INT(car_race_count_notes(last, strlen(last)), 1); }   /* the last line without a newline */
}

static void write_text_file(const char *path, const char *text, mode_t mode)
{
    FILE *f = fopen(path, "wb");
    if (f != NULL) fputs(text, f), fclose(f);
    chmod(path, mode);
}

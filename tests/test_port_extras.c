/* The port's extras file (extras.cfg): defaults, text round trip, what a damaged file leaves alone, and the
 * cheat marks a race is filed under. */
#include "game/sys/port_extras.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "test.h"

#include "game/platform/platform.h"

#include <stdlib.h>
#include <string.h>

/* One in-memory user file stands in for the platform's storage. */
static char stored_name[32];
static uint8_t stored[512];   /* as port_extras_save's text (512) */
static size_t stored_size;
static int stored_present;

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    if (strcmp(name, "port.cfg") == 0) {   /* the mode that leaves everything free; port_profile's test has the others */
        static const char MODE[] = "profile=restomod\n";
        uint8_t *mode = malloc(sizeof MODE);
        memcpy(mode, MODE, sizeof MODE);
        *size = sizeof MODE - 1;
        return mode;
    }
    if (!stored_present || strcmp(name, stored_name) != 0)
        return NULL;
    uint8_t *copy = malloc(stored_size);
    memcpy(copy, stored, stored_size);
    *size = stored_size;
    return copy;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    if (strcmp(name, "port.cfg") == 0) return true;   /* the mode stays */
    if (size > sizeof stored)
        return false;
    snprintf(stored_name, sizeof stored_name, "%s", name);
    memcpy(stored, data, size);
    stored_size = size;
    stored_present = 1;
    return true;
}

void platform_free_file(uint8_t *data) { free(data); }

static void check_same(PortExtras a, PortExtras b)
{
    CHECK_EQ_INT(a.warrior, b.warrior);
    CHECK_EQ_INT(a.unlock_level, b.unlock_level);
    CHECK_EQ_INT(a.explode, b.explode);
    CHECK_EQ_INT(a.nitro, b.nitro);
    CHECK_EQ_INT(a.turbo, b.turbo);
    CHECK_EQ_INT(a.replay_cameras, b.replay_cameras);
    CHECK_EQ_INT(a.warrior_rival, b.warrior_rival);
    CHECK_EQ_INT(a.no_movies, b.no_movies);
    CHECK_EQ_INT(a.no_assists, b.no_assists);
    CHECK_EQ_INT(a.bumper_mirror, b.bumper_mirror);
    CHECK_EQ_INT(a.bumper_radar, b.bumper_radar);
    CHECK_EQ_INT(a.variant_time, b.variant_time);
    CHECK_EQ_INT(a.follow_camera, b.follow_camera);
    CHECK_EQ_INT(a.stats_overlay, b.stats_overlay);
    CHECK_EQ_INT(a.car_markers, b.car_markers);
    CHECK_EQ_INT(a.card_badges, b.card_badges);
    CHECK_EQ_INT(a.pad_keyboard, b.pad_keyboard);
    CHECK_EQ_INT(a.start, b.start);
    CHECK_EQ_INT(a.units, b.units);
}

static void test_defaults(void)
{
    const PortExtras d = port_extras_defaults();
    /* port: designated, so the fields added later (units, lunar_springs) keep their place in the struct and the
     * values here stay the ones the defaults have: every switch 0 but car_markers 1, the exe's. */
    check_same(d, (PortExtras){ .car_markers = 1, .card_badges = 1, .pad_keyboard = 1, .start = START_GAME_MODE });
    CHECK_EQ_INT(d.start, START_GAME_MODE);
    CHECK_EQ_INT(d.stats_overlay, 0);   /* the stats overlay starts off */
    CHECK_EQ_INT(d.follow_camera, 0);   /* the exe's cameras to start with */
    CHECK_EQ_INT(d.card_badges, 1);     /* the cards' badges start On */
    CHECK_EQ_INT(port_extras_parse("card_badges=0\n", 14).card_badges, 0);
    CHECK_EQ_INT(d.pad_keyboard, 1);    /* the on-screen keyboard starts On */
    CHECK_EQ_INT(port_extras_parse("pad_keyboard=0\n", 15).pad_keyboard, 0);
    CHECK_EQ_INT(port_extras_parse("follow_camera=1\n", 16).follow_camera, 1);
    CHECK_EQ_INT(d.mirrors, MIRRORS_INSIDE);   /* the original's: the inside mirror alone */
    /* BYTES-829: the door mirrors are hidden from players: a saved doors / doors_plain reads as Inside only */
    CHECK_EQ_INT(port_extras_parse("mirrors=doors\n", 14).mirrors, MIRRORS_INSIDE);
    CHECK_EQ_INT(port_extras_parse("mirrors=doors_plain\n", 20).mirrors, MIRRORS_INSIDE);
    setenv("TNFS_DOOR_MIRRORS", "1", 1);   /* the hidden switch for trying them */
    for (int m = MIRRORS_INSIDE; m <= MIRRORS_DOORS; m++) {   /* every choice survives its file */
        PortExtras chosen = port_extras_defaults();
        chosen.mirrors = (MirrorsShown)m;
        char file[1024];
        const size_t size = port_extras_format(&chosen, file, sizeof file);
        CHECK_EQ_INT(port_extras_parse(file, size).mirrors, m);
    }
    unsetenv("TNFS_DOOR_MIRRORS");
    CHECK_EQ_INT(port_extras_parse("mirrors=hidden\n", 15).mirrors, MIRRORS_HIDDEN);
    CHECK_EQ_INT(d.car_markers, 1);     /* the car markers start On: the exe's */
    CHECK_EQ_INT(d.pedals_hud, 0);      /* the pedals and wheel readout starts Off */
    CHECK_EQ_INT(port_extras_parse("pedals_hud=1\n", 13).pedals_hud, 1);
    {
        PortExtras on = port_extras_defaults();
        on.pedals_hud = 1;
        char text[2048];
        const size_t n = port_extras_format(&on, text, sizeof text);
        CHECK_EQ_INT(port_extras_parse(text, n).pedals_hud, 1);
    }
    CHECK_EQ_INT(d.movies_wide, 1);     /* the movies fill a wide screen */
}

/* traffic_amount 0 Original (the default), 1 Less, 2 None, 3 More; no_police 0 (the default) or 1: written and read back; another value keeps the default */
static void test_traffic_and_police_keys(void)
{
    CHECK_EQ_INT(port_extras_defaults().traffic_amount, 0);
    CHECK_EQ_INT(port_extras_defaults().no_police, 0);
    const char *text = "traffic_amount=2\nno_police=1\n";
    const PortExtras e = port_extras_parse(text, strlen(text));
    CHECK_EQ_INT(e.traffic_amount, 2);
    CHECK_EQ_INT(e.no_police, 1);
    char out[2048];
    const size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(n > 0);
    CHECK(strstr(out, "traffic_amount=2\n") != NULL);
    CHECK(strstr(out, "no_police=1\n") != NULL);
    CHECK_EQ_INT(port_extras_parse(out, n).traffic_amount, 2);
    CHECK_EQ_INT(port_extras_parse(out, n).no_police, 1);
    text = "pursuit=1\n";   /* 0.20.0 ships without Pursuit: a file that chose it races the original's police */
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).pursuit, 0);
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).no_police, 0);
    text = "traffic_amount=3\n";   /* More */
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).traffic_amount, 3);
    text = "traffic_amount=4\n";
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).traffic_amount, 0);
    /* the single race's traffic, its own switch: off by default, written and read back */
    CHECK_EQ_INT(port_extras_defaults().single_race_traffic, 0);
    text = "single_race_traffic=1\n";
    const PortExtras single = port_extras_parse(text, strlen(text));
    CHECK_EQ_INT(single.single_race_traffic, 1);
    CHECK_EQ_INT(single.traffic_amount, 0);
    const size_t len = port_extras_format(&single, out, sizeof out);
    CHECK(len > 0 && strstr(out, "single_race_traffic=1\n") != NULL);
    CHECK_EQ_INT(port_extras_parse(out, len).single_race_traffic, 1);
}

/* no_radar_beep 0 (the default, the original's beep) or 1: written and read back */
static void test_radar_beep_key(void)
{
    CHECK_EQ_INT(port_extras_defaults().no_radar_beep, 0);
    const char *text = "no_radar_beep=1\n";
    const PortExtras e = port_extras_parse(text, strlen(text));
    CHECK_EQ_INT(e.no_radar_beep, 1);
    char out[2048];
    const size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(strstr(out, "no_radar_beep=1\n") != NULL);
    CHECK_EQ_INT(port_extras_parse(out, n).no_radar_beep, 1);
    CHECK(!port_profile_key_free(PROFILE_STOCK, "no_radar_beep"));
    CHECK(!port_profile_key_free(PROFILE_RESTORED, "no_radar_beep"));
    CHECK(port_profile_key_free(PROFILE_RESTOMOD, "no_radar_beep"));
}

/* difficulty: 0 Easy, 1 Original (the default), 2 Hard; written and read back; another value keeps the default */
static void test_difficulty_key(void)
{
    CHECK_EQ_INT(port_extras_defaults().difficulty, 1);
    const char *text = "difficulty=2\n";
    PortExtras e = port_extras_parse(text, strlen(text));
    CHECK_EQ_INT(e.difficulty, 2);
    char out[1024];
    CHECK(port_extras_format(&e, out, sizeof out) > 0);
    CHECK(strstr(out, "difficulty=2\n") != NULL);
    CHECK_EQ_INT(port_extras_parse(out, strlen(out)).difficulty, 2);
    text = "difficulty=0\n";
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).difficulty, 0);
    text = "difficulty=3\n";
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).difficulty, 1);
    text = "difficulty=-1\n";
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).difficulty, 1);
}

/* movies_wide is a switch of its own: parsed, written and read back */
static void test_movies_wide(void)
{
    const char *text = "movies_wide=0\n";
    PortExtras e = port_extras_parse(text, strlen(text));
    CHECK_EQ_INT(e.movies_wide, 0);
    char out[1024];
    CHECK(port_extras_format(&e, out, sizeof out) > 0);
    CHECK(strstr(out, "movies_wide=0\n") != NULL);
    e = port_extras_parse(out, strlen(out));
    CHECK_EQ_INT(e.movies_wide, 0);
    text = "movies_wide=2\n";   /* not a switch value: the default stays */
    CHECK_EQ_INT(port_extras_parse(text, strlen(text)).movies_wide, 1);
}

/* the two race switches are read and written by their keys; a value other than 0 or 1 keeps the default */
static void test_race_switch_keys_parse(void)
{
    const char *text = "stats_overlay=1\ncar_markers=0\n";
    const PortExtras e = port_extras_parse(text, strlen(text));
    CHECK_EQ_INT(e.stats_overlay, 1);
    CHECK_EQ_INT(e.car_markers, 0);
    const char *bad = "car_markers=2\n";
    CHECK_EQ_INT(port_extras_parse(bad, strlen(bad)).car_markers, 1);
}

/* F12 and F6 keep the switches in extras.cfg: the other switches are kept, the default stands until a race sets it */
static void test_race_switches_are_saved(void)
{
    stored_present = 0;
    CHECK_EQ_INT(port_extras_race_on(RACE_SWITCH_STATS), 0);
    CHECK_EQ_INT(port_extras_race_on(RACE_SWITCH_MARKERS), 1);
    PortExtras e = port_extras_defaults();
    e.nitro = 1;
    CHECK(port_extras_save(&e));
    CHECK(port_extras_set_race_switch(RACE_SWITCH_STATS, 1));
    CHECK_EQ_INT(port_extras_race_on(RACE_SWITCH_STATS), 1);
    CHECK_EQ_INT(port_extras_race_on(RACE_SWITCH_MARKERS), 1);
    CHECK(port_extras_set_race_switch(RACE_SWITCH_MARKERS, 0));
    CHECK_EQ_INT(port_extras_race_on(RACE_SWITCH_MARKERS), 0);
    CHECK_EQ_INT(port_extras_race_on(RACE_SWITCH_STATS), 1);
    CHECK_EQ_INT(port_extras_load().nitro, 1);   /* the rest of the file is as it was */
}

static void test_units_default_to_mph(void)
{
    CHECK_EQ_INT(port_extras_defaults().units, UNITS_MPH);
    CHECK_EQ_INT(port_extras_parse("", 0).units, UNITS_MPH);
}

static void test_units_parse(void)
{
    const char *kmh = "units=kmh\n", *mph = "units=mph\n", *lang = "units=language\n", *bad = "units=knots\n";
    CHECK_EQ_INT(port_extras_parse(kmh, strlen(kmh)).units, UNITS_KMH);
    CHECK_EQ_INT(port_extras_parse(mph, strlen(mph)).units, UNITS_MPH);
    CHECK_EQ_INT(port_extras_parse(lang, strlen(lang)).units, UNITS_MPH);   /* an older file's `language` reads as mph, German or not */
    CHECK_EQ_INT(port_extras_parse(bad, strlen(bad)).units, UNITS_MPH);   /* an unknown name keeps the default */
    const char *lang_after_kmh = "units=kmh\nunits=language\n";
    CHECK_EQ_INT(port_extras_parse(lang_after_kmh, strlen(lang_after_kmh)).units, UNITS_MPH);
}

static void test_units_round_trip(void)
{
    const SpeedUnits all[] = { UNITS_MPH, UNITS_KMH };
    for (int i = 0; i < 2; i++) {
        PortExtras e = port_extras_defaults();
        e.units = all[i];
        char text[1024];
        const size_t n = port_extras_format(&e, text, sizeof text);
        CHECK(n > 0);
        CHECK_EQ_INT(port_extras_parse(text, n).units, all[i]);
    }
}

static void test_round_trip(void)
{
    const PortExtras e = { .warrior = 1, .explode = 1, .nitro = 1, .turbo = 1, .unlock_level = 1,
                            .replay_cameras = 1, .warrior_rival = 1, .no_movies = 1, .no_assists = 1,
                            .bumper_mirror = 1, .bumper_radar = 1, .variant_time = 1,
                            .stats_overlay = 1, .car_markers = 1, .follow_camera = 1, .start = START_CENTRAL };
    char text[1024];
    const size_t n = port_extras_format(&e, text, sizeof text);
    CHECK(n > 0 && n < sizeof text);
    check_same(port_extras_parse(text, n), e);
    CHECK_EQ_INT(port_extras_parse(text, n).start, 2);   /* START_CENTRAL is 2 */
}

static void test_parse_keys(void)
{
    const char *text = "turbo=1\nbumper_radar=1\nstart=network\nunlock_level=1\n";
    const PortExtras e = port_extras_parse(text, strlen(text));
    CHECK_EQ_INT(e.bumper_radar, 1);
    CHECK_EQ_INT(e.bumper_mirror, 0);
    CHECK_EQ_INT(e.variant_time, 0);
    CHECK_EQ_INT(port_extras_parse("variant_time=1\n", 15).variant_time, 1);
    CHECK_EQ_INT(e.turbo, 1);
    CHECK_EQ_INT(e.nitro, 0);          /* untouched keys keep the default */
    CHECK_EQ_INT(e.start, START_NETWORK);
    CHECK_EQ_INT(e.unlock_level, 1);
}

/* an older file's mirror, rally and vegas switches are not read (the unlock level gives them), and not written back */
static void test_old_variant_keys_are_dropped(void)
{
    const char *text = "mirror=1\nrally=1\nvegas=1\nwarrior=1\n";
    const PortExtras e = port_extras_parse(text, strlen(text));
    PortExtras want = port_extras_defaults();
    want.warrior = 1;
    check_same(e, want);
    char out[1024];
    const size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(n > 0);
    CHECK(strstr(out, "\nmirror=") == NULL && strstr(out, "\nrally=") == NULL && strstr(out, "\nvegas=") == NULL);
    CHECK(strstr(out, "unlock_level=0") != NULL);
}

static void test_bad_input_keeps_defaults(void)
{
    const char *text = "start=7\nno equals sign\nwarp=9\nwarrior=2\nunlock_level=3\nunlock_level=-1\n";
    check_same(port_extras_parse(text, strlen(text)), port_extras_defaults());
    check_same(port_extras_parse("", 0), port_extras_defaults());
}

static void test_cheat_marks(void)
{
    PortExtras e = port_extras_defaults();
    CHECK_EQ_INT(port_extras_cheat_marks(&e), 0);
    e.nitro = 1;
    CHECK_EQ_INT(port_extras_cheat_marks(&e), EXTRAS_MARK_NITRO);
    e.turbo = 1;
    CHECK_EQ_INT(port_extras_cheat_marks(&e), EXTRAS_MARK_NITRO | EXTRAS_MARK_TURBO);
    CHECK_EQ_INT(port_extras_cheat_marks(&e), 5);
    e.explode = 1;
    CHECK_EQ_INT(port_extras_cheat_marks(&e), 7);
    e.nitro = e.turbo = 0;             /* the switches without an announced effect are not marks */
    CHECK_EQ_INT(port_extras_cheat_marks(&e), EXTRAS_MARK_EXPLODE);
    e.explode = 0, e.no_tumble = 1;
    CHECK_EQ_INT(port_extras_cheat_marks(&e), EXTRAS_MARK_NO_TUMBLE);
    CHECK_EQ_INT(port_extras_defaults().no_tumble, 0);
    CHECK_EQ_INT(port_extras_parse("no_tumble=1\n", 12).no_tumble, 1);
    char text[4096];
    CHECK(port_extras_format(&e, text, sizeof text) > 0 && strstr(text, "no_tumble=1\n") != NULL);
}

static void test_load_save(void)
{
    check_same(port_extras_load(), port_profile_extras(PROFILE_RESTOMOD, port_extras_defaults()));   /* no file yet: the mode's */
    PortExtras e = port_extras_load();
    e.unlock_level = 1, e.explode = 1, e.nitro = 1, e.turbo = 1, e.replay_cameras = 1, e.no_assists = 1, e.stats_overlay = 1, e.start = START_NETWORK;
    CHECK(port_extras_save(&e));
    CHECK(strcmp(stored_name, "restomod.cfg") == 0);
    check_same(port_extras_load(), e);
}

/* the fullest file (every switch on, the longest words, every paint) still saves, and reads back the same: the save buffer has room to grow */
static void test_fullest_file_saves(void)
{
    PortExtras e = port_extras_defaults();
    e.start = START_NETWORK, e.units = UNITS_KMH, e.dash_box = DASH_BOX_HIDDEN, e.difficulty = 2;
    e.unlock_level = 2;
    int *const flags[] = { &e.warrior, &e.explode, &e.nitro, &e.turbo, &e.replay_cameras, &e.warrior_rival,
                           &e.no_movies, &e.no_assists, &e.bumper_mirror, &e.bumper_radar,
                           &e.variant_time, &e.stats_overlay, &e.car_markers, &e.lunar_springs, &e.movies_wide, &e.follow_camera, &e.card_badges, &e.pad_keyboard,
                           &e.extra_liveries, &e.reverse, &e.lunar_gravity };
    for (size_t i = 0; i < sizeof flags / sizeof flags[0]; i++) *flags[i] = 1;
    for (int c = 0; c < CAR_PAINT_SLOTS; c++) e.car_paint[c] = 15;
    memset(e.police_car, 'a', sizeof e.police_car - 1);
    char out[1024];
    const size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(n > 0 && n < PORT_EXTRAS_TEXT_MAX - 256);   /* the buffer is 1024: the test warns long before a key more would not fit */
    CHECK(port_extras_save(&e));
    check_same(port_extras_load(), port_extras_parse(out, n));
}

/* police_car: "" the track's (the default), "random", or an added car's id; anything that is no id keeps the default */
static void test_police_car_key(void)
{
    CHECK(strcmp(port_extras_defaults().police_car, "") == 0);
    const char *text = "police_car=cop-viper\n";
    const PortExtras e = port_extras_parse(text, strlen(text));
    CHECK(strcmp(e.police_car, "cop-viper") == 0);
    char out[1024];
    const size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(strstr(out, "police_car=cop-viper\n") != NULL);
    CHECK(strcmp(port_extras_parse(out, n).police_car, "cop-viper") == 0);
    text = "police_car=random\n";
    CHECK(strcmp(port_extras_parse(text, strlen(text)).police_car, "random") == 0);
    text = "police_car=Not An Id\n";
    CHECK(strcmp(port_extras_parse(text, strlen(text)).police_car, "") == 0);
    text = "police_car=abcdefghijklmnopqrstuvwxyz0123456789\n";
    CHECK(strcmp(port_extras_parse(text, strlen(text)).police_car, "") == 0);
}

/* The CD's files are not read by this test (the tables start as the built-in defaults). */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

/* VHS replay display (replay_vhs_display): Always by default, 1 fades, any other word ignored, written back */
static void test_replay_vhs_display(void)
{
    CHECK_EQ_INT(port_extras_defaults().replay_vhs_display, 0);
    CHECK_EQ_INT(port_extras_parse("replay_vhs_display=1\n", 21).replay_vhs_display, 1);
    CHECK_EQ_INT(port_extras_parse("replay_vhs_display=2\n", 21).replay_vhs_display, 0);
    PortExtras e = port_extras_defaults();
    e.replay_vhs_display = 1;
    char out[4096];
    const size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(n > 0 && port_extras_parse(out, n).replay_vhs_display == 1);
}

/* VHS replay (replay_vhs): Off by default, Off / Soft / Full read and written, any other word ignored */
static void test_replay_vhs(void)
{
    CHECK_EQ_INT(port_extras_defaults().replay_vhs, VHS_OFF);
    for (int v = VHS_OFF; v <= VHS_STRONG; v++) {
        char text[32], out[1024];
        const int len = snprintf(text, sizeof text, "replay_vhs=%d\n", v);
        const PortExtras e = port_extras_parse(text, (size_t)len);
        CHECK_EQ_INT(e.replay_vhs, v);
        const size_t n = port_extras_format(&e, out, sizeof out);
        CHECK(n > 0 && port_extras_parse(out, n).replay_vhs == v);
    }
    CHECK_EQ_INT(port_extras_parse("replay_vhs=3\n", 13).replay_vhs, VHS_OFF);
}

/* Body shine (paint_shine): Soft by default, the three positions read and written, any other word ignored */
static void test_paint_shine(void)
{
    CHECK_EQ_INT(port_extras_defaults().paint_shine, PAINT_SHINE_SOFT);
    for (int v = 0; v <= 2; v++) {
        char text[32], out[1024];
        const int len = snprintf(text, sizeof text, "paint_shine=%d\n", v);
        PortExtras e = port_extras_parse(text, (size_t)len);
        CHECK_EQ_INT(e.paint_shine, v);
        const size_t n = port_extras_format(&e, out, sizeof out);
        CHECK(n > 0 && strstr(out, text) != NULL);
    }
    CHECK_EQ_INT(port_extras_parse("paint_shine=3\n", 14).paint_shine, PAINT_SHINE_SOFT);
}

/* "Check for updates" (update_check): On by default, an Off sticks and is written */
static void test_update_check(void)
{
    CHECK_EQ_INT(port_extras_defaults().update_check, 1);
    CHECK_EQ_INT(port_extras_parse("update_check=0\n", 15).update_check, 0);
    CHECK_EQ_INT(port_extras_parse("update_check=1\n", 15).update_check, 1);
    CHECK_EQ_INT(port_extras_parse("update_check=2\n", 15).update_check, 1);   /* not a switch value: left as it was */
    CHECK_EQ_INT(port_extras_parse("", 0).update_check, 1);                     /* an old file with no key: On */
    PortExtras e = port_extras_defaults();
    e.update_check = 0;
    char out[1024];
    const size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(n > 0 && strstr(out, "update_check=0") != NULL);
    CHECK_EQ_INT(port_extras_parse(out, n).update_check, 0);
}

/* #417: "Right panel" takes a clear map (dash_box=clear), "Rev counter" is tach=dial|hidden: the original's look by default, read and written, any other word ignored */
static void test_clear_map_and_tach(void)
{
    CHECK_EQ_INT(port_extras_defaults().tach, TACH_DIAL);
    static const char TEXT[] = "dash_box=clear\ntach=hidden\n";
    PortExtras e = port_extras_parse(TEXT, sizeof TEXT - 1);
    CHECK_EQ_INT(e.dash_box, DASH_BOX_CLEAR);
    CHECK_EQ_INT(e.tach, TACH_HIDDEN);
    char out[1024];
    size_t n = port_extras_format(&e, out, sizeof out);
    CHECK(n > 0 && strstr(out, "dash_box=clear\n") != NULL && strstr(out, "tach=hidden\n") != NULL);
    CHECK_EQ_INT(port_extras_parse(out, n).dash_box, DASH_BOX_CLEAR);
    static const char OLD[] = "dash_box=lever\n";   /* an older file's word keeps its meaning */
    CHECK_EQ_INT(port_extras_parse(OLD, sizeof OLD - 1).dash_box, DASH_BOX_LEVER);
    static const char OTHER[] = "dash_box=glass\ntach=digital\n";
    CHECK_EQ_INT(port_extras_parse(OTHER, sizeof OTHER - 1).dash_box, DASH_BOX_MAP);
    CHECK_EQ_INT(port_extras_parse(OTHER, sizeof OTHER - 1).tach, TACH_DIAL);
}

/* Particle effects is one switch over port.cfg's four picture keys (sparks, exhaust vapour, the wheels' spray, the rally's): on only with all four; setting it sets all four and no
 * other: rain_tyre_roll is a sound and stays */
static void test_particle_effects_keys(void)
{
    PortSettings s;
    memset(&s, 0, sizeof s);
    s.rain_tyre_roll = 1;
    port_particles_set(&s, 1);
    CHECK_EQ_INT(s.sparks + s.exhaust_vapour + s.spray_v4 + s.rally_spray, 4);
    CHECK_EQ_INT(port_particles_on(&s), 1);
    int *const keys[] = { &s.sparks, &s.exhaust_vapour, &s.spray_v4, &s.rally_spray };
    for (size_t k = 0; k < sizeof keys / sizeof keys[0]; k++) {
        *keys[k] = 0;
        CHECK_EQ_INT(port_particles_on(&s), 0);
        *keys[k] = 1;
    }
    port_particles_set(&s, 0);
    CHECK_EQ_INT(s.sparks + s.exhaust_vapour + s.spray_v4 + s.rally_spray, 0);
    CHECK_EQ_INT(s.rain_tyre_roll, 1);
}

int main(void)
{
    test_clear_map_and_tach();
    test_paint_shine();
    test_replay_vhs();
    test_replay_vhs_display();
    test_update_check();
    test_defaults();
    test_movies_wide();
    test_difficulty_key();
    test_traffic_and_police_keys();
    test_radar_beep_key();
    test_police_car_key();
    test_units_default_to_mph();
    test_units_parse();
    test_units_round_trip();
    test_round_trip();
    test_parse_keys();
    test_old_variant_keys_are_dropped();
    test_bad_input_keeps_defaults();
    test_cheat_marks();
    test_load_save();
    test_fullest_file_saves();
    test_race_switch_keys_parse();
    test_race_switches_are_saved();
    test_particle_effects_keys();
    return TEST_REPORT();
}

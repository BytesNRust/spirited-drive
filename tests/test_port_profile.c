/* The modes (port_profile.h): the tables, the monitor's format, and the files: port.cfg names the mode, each mode's file keeps only the player's changes to what is free in it. */
#include "game/sys/port_profile.h"
#include "test.h"

#include "game/platform/platform.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    char name[32];
    uint8_t bytes[PORT_CFG_TEXT_MAX];
    size_t size;
    int present;
} Stored;

enum { FILES = 5 };
static Stored stored[FILES];

static Stored *slot_for(const char *name)
{
    for (int i = 0; i < FILES; i++)
        if (stored[i].name[0] != '\0' && strcmp(stored[i].name, name) == 0) return &stored[i];
    for (int i = 0; i < FILES; i++)
        if (stored[i].name[0] == '\0') {
            strcpy(stored[i].name, name);
            return &stored[i];
        }
    return &stored[0];
}

static void clear_files(void)
{
    port_settings_forget();
    memset(stored, 0, sizeof stored);
}

static void put_file(const char *name, const char *text)
{
    Stored *s = slot_for(name);
    snprintf((char *)s->bytes, sizeof s->bytes, "%s", text);
    s->size = strlen(text);
    s->present = 1;
    port_settings_forget();   /* the settings keep what they read */
}

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    for (int i = 0; i < FILES; i++)
        if (stored[i].present && strcmp(name, stored[i].name) == 0) {
            uint8_t *copy = malloc(stored[i].size);
            memcpy(copy, stored[i].bytes, stored[i].size);
            *size = stored[i].size;
            return copy;
        }
    return NULL;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    Stored *s = slot_for(name);
    if (size > sizeof s->bytes) return false;
    memcpy(s->bytes, data, size);
    s->size = size;
    s->present = 1;
    return true;
}

void platform_free_file(uint8_t *data) { free(data); }

static int display_w = 3440, display_h = 1440;   /* a 21:9 display */

static bool probe(int *w, int *h)
{
    *w = display_w;
    *h = display_h;
    return true;
}

static void test_names_and_monitor(void)
{
    CHECK_EQ_INT(port_profile_named("stock"), PROFILE_STOCK);
    CHECK_EQ_INT(port_profile_named("Restored"), PROFILE_RESTORED);
    CHECK_EQ_INT(port_profile_named("RESTOMOD"), PROFILE_RESTOMOD);
    CHECK_EQ_INT(port_profile_named("custom"), -1);   /* gone */
    CHECK_EQ_INT(port_profile_named("fast"), -1);
    CHECK(strcmp(port_profile_title(PROFILE_STOCK), "Stock '96") == 0);
    CHECK(strcmp(port_profile_file(PROFILE_RESTORED), "restored.cfg") == 0);
    CHECK(strcmp(port_profile_line1(PROFILE_RESTOMOD), "Original block, modern running gear.") == 0);
}

static void test_tables(void)
{
    const PortSettings base = port_settings_defaults();
    PortSettings s = port_profile_settings(PROFILE_STOCK, base);
    CHECK_EQ_INT(s.analog_pad, 1);   /* an axis-bound control is analog in all three, as the exe was with a joystick */
    CHECK_EQ_INT(s.format, SCREEN_4_3);
    CHECK_EQ_INT(s.refresh_hz, 30);   /* the exe's 30 steps a second, drawn once each */
    CHECK_EQ_INT(s.scale_integer, 0);   /* Fill: the default of all three modes (2026-11-25) */
    CHECK_EQ_INT(s.last_camera, 0);
    CHECK_EQ_INT(s.f3_ultra, 0);   /* the exe's three views */
    CHECK_EQ_INT(s.light_effects, 0);
    CHECK_EQ_INT(s.sky_fill_below, 0);
    CHECK_EQ_INT(s.radar_all_views, 0);
    CHECK_EQ_INT(s.tach_dim, 0);
    CHECK_EQ_INT(s.gauge_wheel, 0);
    CHECK_EQ_INT(s.police_glow, 0);
    CHECK_EQ_INT(s.rain_tyre_roll, 0);     /* the exe's: no wet-tyre roll */
    CHECK_EQ_INT(s.snow_weather, 0);     /* the snow: only Restomod's */
    CHECK_EQ_INT(s.reflectors, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.handbrake_lamps, 0);   /* the exe's */
    CHECK_EQ_INT(s.ghost, 0);
    CHECK_EQ_INT(s.rally_spray, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.snow_fx, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.traffic_halo, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.sun_shadow, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.sparks, 0);
    CHECK_EQ_INT(s.exhaust_vapour, 0);
    CHECK_EQ_INT(s.rally_dry_lamps, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.lamp_halos, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.shine_soft, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.wipers, 0);   /* Stock keeps the exe's */
    CHECK_EQ_INT(s.weather_fog, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.spray_v4, 0);   /* the exe's, in Stock and Restored */
    CHECK_EQ_INT(s.menu_pad_cancel, 1);   /* B cancels in every mode (2026-12-09: a pad can always go back) */
    CHECK_EQ_INT(s.tunnel_lamps, 0);
    CHECK_EQ_INT(s.wrong_way, 0);   /* the exe's: no warning */
    s = port_profile_settings(PROFILE_RESTORED, base);
    CHECK_EQ_INT(s.analog_pad, 1);
    CHECK_EQ_INT(s.format, SCREEN_AUTO);   /* the display's own shape */
    CHECK_EQ_INT(s.refresh_hz, PORT_REFRESH_AUTO);
    CHECK_EQ_INT(s.scale_integer, 0);   /* Fill: the default of all three modes (2026-11-25) */
    CHECK_EQ_INT(s.last_camera, 0);
    CHECK_EQ_INT(s.render_scale, 1);
    CHECK_EQ_INT(s.light_effects, 0);
    CHECK_EQ_INT(s.body_shine, 0);
    CHECK_EQ_INT(s.sky_fill_below, 0);
    CHECK_EQ_INT(s.radar_all_views, 0);
    CHECK_EQ_INT(s.tach_dim, 0);
    CHECK_EQ_INT(s.gauge_wheel, 0);
    CHECK_EQ_INT(s.police_glow, 0);
    CHECK_EQ_INT(s.rain_tyre_roll, 0);     /* the exe's: no wet-tyre roll */
    CHECK_EQ_INT(s.snow_weather, 0);     /* the snow: only Restomod's */
    CHECK_EQ_INT(s.reflectors, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.handbrake_lamps, 0);   /* the exe's */
    CHECK_EQ_INT(s.ghost, 0);
    CHECK_EQ_INT(s.rally_spray, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.snow_fx, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.traffic_halo, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.sun_shadow, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.sparks, 0);
    CHECK_EQ_INT(s.exhaust_vapour, 0);
    CHECK_EQ_INT(s.rally_dry_lamps, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.lamp_halos, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.shine_soft, 0);   /* Restomod's only */
    CHECK_EQ_INT(s.wipers, 0);   /* Restored keeps the exe's */
    CHECK_EQ_INT(s.weather_fog, 0);   /* off in every profile until we approve it */
    CHECK_EQ_INT(s.spray_v4, 0);   /* the exe's, in Stock and Restored */
    CHECK_EQ_INT(s.menu_pad_cancel, 1);   /* B cancels in every mode (2026-12-09: a pad can always go back) */
    CHECK_EQ_INT(s.tunnel_lamps, 0);
    CHECK_EQ_INT(s.wrong_way, 0);   /* the exe's: no warning */
    s = port_profile_settings(PROFILE_RESTOMOD, base);
    CHECK_EQ_INT(s.analog_pad, 1);
    CHECK_EQ_INT(s.format, SCREEN_AUTO);
    CHECK_EQ_INT(s.light_effects, 1);
    CHECK_EQ_INT(s.lamp_flares, 1);
    CHECK_EQ_INT(s.sky_fill_below, 1);
    CHECK_EQ_INT(s.radar_all_views, 1);
    CHECK_EQ_INT(s.tach_dim, 1);
    CHECK_EQ_INT(s.gauge_wheel, 1);
    CHECK_EQ_INT(s.police_glow, 1);
    CHECK_EQ_INT(s.perspective, 1);
    CHECK_EQ_INT(s.body_shine, 4);   /* the envmap */
    CHECK_EQ_INT(s.render_scale, 2);
    CHECK_EQ_INT(s.refresh_hz, PORT_REFRESH_AUTO);
    CHECK_EQ_INT(s.scale_integer, 0);   /* Fill */
    CHECK_EQ_INT(s.last_camera, 1);
    CHECK_EQ_INT(s.rain_grip, 1);   /* less grip in the rain is Restomod's default */
    CHECK_EQ_INT(s.gauge_light, 5);   /* the dash's own colours ("Car") are Restomod's default; orange where the car paints none */
    CHECK_EQ_INT(s.traffic_halo, 1);      /* the traffic's lit headlights keep their halo at night, as the racers' do */
    CHECK_EQ_INT(s.sun_shadow, 1);        /* (2026-11-23): the sun's cast shadow on by default in Restomod, at every hour (the light file's `sun` line sets it) */
    CHECK_EQ_INT(s.sparks, 1);
    CHECK_EQ_INT(s.exhaust_vapour, 1);
    CHECK_EQ_INT(s.rally_dry_lamps, 1);   /* (2026-11-06): no lamp reflections on a rally's dirt in the rain */
    CHECK_EQ_INT(s.snow_fx, 1);           /* (2026-11-08): "nieve bien" */
    CHECK_EQ_INT(s.rain_v2, 1);   /* the lighter rain, the storm's thunder, the carriageway reflections */
    CHECK_EQ_INT(s.rain_tyre_roll, 1);     /* the wet-tyre roll in the rain */
    CHECK_EQ_INT(s.snow_weather, 1);     /* the snow: only Restomod's */
    CHECK_EQ_INT(s.reflectors, 1);   /* the shine is Restomod's default (Stock and Restored keep 0) */
    CHECK_EQ_INT(s.handbrake_lamps, 1);   /* Restomod: the handbrake never lights the brake lamps */
    CHECK_EQ_INT(s.ghost, 1);   /* the time trial's ghost: Restomod's */
    CHECK_EQ_INT(s.rally_spray, 1);   /* on in Restomod (2026-11-08): every car throws the tinted trail in a rally */
    CHECK_EQ_INT(s.lamp_halos, 1);   /* on in Restomod (2026-11-08): the street lamps' halo; Stock and Restored keep 0 */
    CHECK_EQ_INT(s.shine_soft, 1);   /* on in Restomod (2026-11-23): the shine's soft edges; Stock and Restored keep 0 */
    CHECK_EQ_INT(s.wipers, 0);   /* off in every mode for now (BYTES-830) */
    CHECK_EQ_INT(s.spray_v4, 1);   /* on in Restomod (2026-11-09, "bastante bien"): the generated spray; Stock and Restored keep 0 */
    CHECK_EQ_INT(s.weather_fog, 1);   /* the whiter, denser snow fog and the denser storm fog, no dark mood over snow (2026-11-09) */
    CHECK_EQ_INT(s.menu_pad_cancel, 1);   /* B cancels (2026-11-10) */
    CHECK_EQ_INT(s.tunnel_lamps, 1);   /* on in Restomod, by day too (our overnight rule 2026-11-10, a revert is the flag): the tunnels' lamps light their pools; Stock and Restored keep 0 */
    CHECK_EQ_INT(s.wrong_way, 1);   /* on in Restomod, no menu row (2026-11-11, i196) */
    CHECK_EQ_INT(s.finish_gate_light, 1);   /* the gates are OK (the current tint, not the neutral one) */
    CHECK_EQ_INT(s.city_lift, 1);   /* the new City night is Restomod's default */
    CHECK_EQ_INT(s.rain_lamps, 1);   /* the lamps lit in rain, day included (we had it on and missed it on a fresh install, 2026-11-11) */
    CHECK_EQ_INT(s.gauge_exterior, 1);   /* the gauges lit with the exterior lights (our own setting, 2026-11-11) */
    CHECK_EQ_INT(s.sign_glow, 1);   /* the lit matrix sign is approved */
    PortExtras e = port_profile_extras(PROFILE_STOCK, port_extras_defaults());
    CHECK_EQ_INT(e.movies_wide, 0);
    CHECK_EQ_INT(port_profile_extras(PROFILE_RESTORED, port_extras_defaults()).movies_wide, 1);   /* Restored's movies fill a wide screen, Stock's keep the 4:3 frame (2026-11-26) */
    CHECK_EQ_INT(port_profile_extras(PROFILE_RESTOMOD, port_extras_defaults()).movies_wide, 1);
    CHECK(!port_profile_key_free(PROFILE_RESTORED, "stats_overlay"));   /* the F12 stats overlay is Restomod's */
    CHECK(port_profile_key_free(PROFILE_RESTORED, "format"));
    CHECK(port_profile_key_free(PROFILE_RESTOMOD, "stats_overlay"));
    CHECK_EQ_INT(e.paint_shine, PAINT_SHINE_OFF);   /* no body shine to set in Stock and Restored */
    CHECK_EQ_INT(port_profile_extras(PROFILE_RESTORED, port_extras_defaults()).paint_shine, PAINT_SHINE_OFF);
    e = port_profile_extras(PROFILE_RESTOMOD, e);
    CHECK_EQ_INT(e.paint_shine, PAINT_SHINE_SOFT);   /* a new Restomod profile starts on Soft (0.16.5 feedback) */
    CHECK_EQ_INT(e.extra_liveries, 1);
    CHECK_EQ_INT(e.rally_gravel, 1);
    CHECK_EQ_INT(e.bumper_mirror + e.bumper_radar + e.follow_camera, 3);
    CHECK_EQ_INT(e.mirrors, MIRRORS_INSIDE);   /* BYTES-829: the door mirrors are hidden from players */
    CHECK_EQ_INT(port_profile_extras(PROFILE_RESTORED, port_extras_defaults()).mirrors, MIRRORS_INSIDE);
    CHECK_EQ_INT(port_profile_extras(PROFILE_STOCK, port_extras_defaults()).mirrors, MIRRORS_INSIDE);
    CHECK_EQ_INT(e.variant_time, 1);   /* the time of day also with Mirror and Rally */
    CHECK_EQ_INT(port_profile_extras(PROFILE_RESTORED, port_extras_defaults()).variant_time, 0);
    CHECK_EQ_INT(port_profile_settings(PROFILE_STOCK, base).fullscreen, 1);   /* the three start full screen */
}

/* what is free, by mode */
static void test_free_keys(void)
{
    static const char *const ALL[] = { "fullscreen", "explode", "nitro", "turbo", "warrior", "units", "update_check", "scale" };
    static const char *const RESTORED[] = { "format", "refresh_hz", "render_bands" };
    static const char *const RESTOMOD[] = { "perspective", "texture_filter", "fog", "light_effects", "fov_adjust", "render_scale", "view_ultra", "weather", "light_time", "laps", "reverse", "car_paint", "extra_liveries",
                                            "lunar_springs", "lunar_gravity", "warrior_rival", "no_assists", "bumper_mirror", "bumper_radar", "replay_cameras", "car_markers", "dash_box", "follow_camera",
                                            "difficulty", "start", "no_movies", "body_shine", "paint_shine", "unlock_level", "stats_overlay", "traffic_amount", "no_police", "police_car", "pedals_hud", "single_race_traffic", "replay_vhs", "replay_vhs_display" };
    for (size_t i = 0; i < sizeof ALL / sizeof ALL[0]; i++)
        for (int p = 0; p < PROFILE_COUNT; p++) CHECK(port_profile_key_free((Profile)p, ALL[i]));
    for (size_t i = 0; i < sizeof RESTORED / sizeof RESTORED[0]; i++) {
        CHECK(!port_profile_key_free(PROFILE_STOCK, RESTORED[i]));
        CHECK(port_profile_key_free(PROFILE_RESTORED, RESTORED[i]));
        CHECK(port_profile_key_free(PROFILE_RESTOMOD, RESTORED[i]));
    }
    for (size_t i = 0; i < sizeof RESTOMOD / sizeof RESTOMOD[0]; i++) {
        CHECK(!port_profile_key_free(PROFILE_STOCK, RESTOMOD[i]));
        CHECK(!port_profile_key_free(PROFILE_RESTORED, RESTOMOD[i]));
        CHECK(port_profile_key_free(PROFILE_RESTOMOD, RESTOMOD[i]));
    }
    for (int p = 0; p < PROFILE_COUNT; p++) {
        CHECK(!port_profile_key_free((Profile)p, "profile"));
        CHECK(!port_profile_key_free((Profile)p, "psx_dir"));
    }
}

/* port (new light engine): port.cfg's `light_engine`, or TNFS_LIGHT_ENGINE; the old light in Stock and Restored whatever either says */
static void test_light_engine(void)
{
    clear_files();
    unsetenv("TNFS_LIGHT_ENGINE");
    put_file("port.cfg", "profile=restomod\n");
    CHECK_EQ_INT(port_light_engine(), 1);
    put_file("port.cfg", "profile=restomod\nlight_engine=2\n");
    CHECK_EQ_INT(port_light_engine(), 2);
    put_file("restomod.cfg", "light_engine=1\n");   /* the machine's: no mode file holds it */
    CHECK_EQ_INT(port_light_engine(), 2);
    setenv("TNFS_LIGHT_ENGINE", "1", 1);
    CHECK_EQ_INT(port_light_engine(), 1);
    put_file("port.cfg", "profile=restomod\n");
    setenv("TNFS_LIGHT_ENGINE", "2", 1);
    CHECK_EQ_INT(port_light_engine(), 2);
    put_file("port.cfg", "profile=stock\nlight_engine=2\n");
    CHECK_EQ_INT(port_light_engine(), 1);
    put_file("port.cfg", "profile=restored\nlight_engine=2\n");
    CHECK_EQ_INT(port_light_engine(), 1);
    unsetenv("TNFS_LIGHT_ENGINE");
}

/* port (online): the keys a guest may not change while in a host's game: what the host's rules carry (session_rules.h), whatever the mode */
static void test_keys_the_session_holds(void)
{
    static const char *const HELD[] = { "explode", "nitro", "turbo", "lunar_gravity", "lunar_springs", "extra_liveries", "unlock_level", "difficulty", "weather", "light_time", "reverse",
                                        "rain_grip", "snow_weather", "rally_gravel", "variant_mirror", "variant_rally", "variant_reverse", "warrior" };
    static const char *const OWN[] = { "fullscreen", "units", "scale", "format", "refresh_hz", "render_bands", "fov_adjust", "render_scale", "view_ultra", "perspective", "texture_filter",
                                       "fog", "light_effects", "warrior_rival", "no_assists", "bumper_mirror", "bumper_radar", "follow_camera", "replay_cameras",
                                       "car_markers", "stats_overlay", "dash_box", "start", "no_movies", "update_check" };
    for (size_t i = 0; i < sizeof HELD / sizeof HELD[0]; i++) CHECK(port_session_holds_key(HELD[i]));
    for (size_t i = 0; i < sizeof OWN / sizeof OWN[0]; i++) CHECK(!port_session_holds_key(OWN[i]));
}

/* the bytes of a user file, or "" */
static const char *file_text(const char *name)
{
    for (int i = 0; i < FILES; i++)
        if (stored[i].present && strcmp(stored[i].name, name) == 0) {
            stored[i].bytes[stored[i].size < sizeof stored[i].bytes ? stored[i].size : sizeof stored[i].bytes - 1] = 0;
            return (const char *)stored[i].bytes;
        }
    return "";
}

static void test_reading(void)
{
    port_settings_set_display_probe(probe);
    display_w = 3440, display_h = 1440;
    clear_files();
    /* each display of our table: Auto's columns; a fixed format keeps its own whatever the display */
    const struct { int w, h, columns; } screens[] = { { 1280, 800, 768 }, { 1920, 1080, 854 }, { 3440, 1440, 1146 }, { 3024, 1964, 740 }, { 1280, 1024, 640 }, { 5120, 1440, 1152 } };
    for (int i = 0; i < (int)(sizeof screens / sizeof screens[0]); i++) {
        display_w = screens[i].w, display_h = screens[i].h;
        CHECK_EQ_INT(port_screen_width(SCREEN_AUTO), screens[i].columns);
        CHECK_EQ_INT(port_screen_width(SCREEN_16_9), 854);
    }
    display_w = 3440, display_h = 1440;
    /* no file, no mode chosen: Stock, and it is said so */
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    CHECK(!port_settings_profile_chosen());
    CHECK_EQ_INT(port_settings_load().format, SCREEN_4_3);
    CHECK_EQ_INT(port_settings_load().refresh_hz, 30);
    /* a fixed key in the file of Stock is not believed; a free one is */
    put_file("stock.cfg", "format=16:9\nfog=1\nfullscreen=0\nwarrior=1\ndifficulty=2\n");
    CHECK_EQ_INT(port_settings_load().format, SCREEN_4_3);
    CHECK_EQ_INT(port_settings_load().fog, 0);
    CHECK_EQ_INT(port_settings_load().fullscreen, 0);
    CHECK_EQ_INT(port_settings_load().scale_integer, 0);   /* Scaling defaults to Fill in Stock too (2026-11-25) */
    put_file("stock.cfg", "scale=integer\n");
    CHECK_EQ_INT(port_settings_load().scale_integer, 1);   /* a player's saved Whole stays */
    put_file("stock.cfg", "format=16:9\nfog=1\nfullscreen=0\nwarrior=1\ndifficulty=2\n");
    CHECK_EQ_INT(port_extras_load().warrior, 1);
    CHECK_EQ_INT(port_extras_load().difficulty, 1);
    /* the same in Restored: its own free ones count */
    put_file("port.cfg", "profile=restored\n");
    CHECK(port_settings_profile_chosen());
    put_file("restored.cfg", "refresh_hz=60\nscale=fill\nfog=1\nstats_overlay=1\nlunar_gravity=1\n");
    CHECK_EQ_INT(port_settings_load().format, SCREEN_AUTO);   /* nothing saved: the new default */
    put_file("restored.cfg", "format=21:9\nrefresh_hz=60\nscale=fill\nfog=1\nstats_overlay=1\nlunar_gravity=1\n");
    CHECK_EQ_INT(port_settings_load().format, SCREEN_21_9);   /* a saved format stays */
    CHECK_EQ_INT(port_settings_load().refresh_hz, 60);
    CHECK_EQ_INT(port_settings_load().scale_integer, 0);
    /* a 2-core machine starts at 1x, but a saved render_scale 2 stays 2 */
    put_file("port.cfg", "profile=restomod\n");
    port_profile_set_cpus(2);
    put_file("restomod.cfg", "fog=1\n");
    CHECK_EQ_INT(port_settings_load().render_scale, 1);
    put_file("restomod.cfg", "render_scale=2\n");
    CHECK_EQ_INT(port_settings_load().render_scale, 2);
    port_profile_set_cpus(0);
    /* Body shine: a profile with no choice saved is on Soft; what a player saved (Off, Full) stays */
    put_file("port.cfg", "profile=restomod\n");
    put_file("restomod.cfg", "fog=1\n");
    CHECK_EQ_INT(port_extras_of_profile(PROFILE_RESTOMOD).paint_shine, PAINT_SHINE_SOFT);
    put_file("restomod.cfg", "replay_vhs=2\n");
    CHECK_EQ_INT(port_extras_of_profile(PROFILE_RESTOMOD).replay_vhs, VHS_STRONG);
    put_file("stock.cfg", "replay_vhs=2\n");
    CHECK_EQ_INT(port_extras_of_profile(PROFILE_STOCK).replay_vhs, VHS_OFF);
    put_file("restomod.cfg", "paint_shine=0\n");
    CHECK_EQ_INT(port_extras_of_profile(PROFILE_RESTOMOD).paint_shine, PAINT_SHINE_OFF);
    put_file("restomod.cfg", "paint_shine=2\n");
    CHECK_EQ_INT(port_extras_of_profile(PROFILE_RESTOMOD).paint_shine, PAINT_SHINE_FULL);
    put_file("port.cfg", "profile=restored\n");
    CHECK_EQ_INT(port_settings_load().fog, 0);
    CHECK_EQ_INT(port_extras_load().stats_overlay, 0);   /* the F12 stats overlay is Restomod's: a Restored file is not believed (2026-11-24) */
    CHECK_EQ_INT(port_extras_load().lunar_gravity, 0);
    /* in Restomod the file rules, also what has no menu */
    put_file("port.cfg", "profile=restomod\npsx_dir=/second\n");
    put_file("restomod.cfg", "light_effects=0\nbody_shine=0\nweather=rain\nlunar_gravity=1\nprofile=stock\npsx_dir=/other\n");
    PortSettings s = port_settings_load();
    CHECK_EQ_INT(s.light_effects, 0);
    CHECK_EQ_INT(s.body_shine, 0);
    CHECK_EQ_INT(s.perspective, 1);   /* what it does not name stays the table's */
    CHECK_EQ_INT(port_extras_load().lunar_gravity, 1);
    CHECK_EQ_INT(s.profile, PROFILE_RESTOMOD);   /* the machine's keys are port.cfg's alone */
    CHECK(strcmp(s.psx_dir, "/second") == 0);
    /* a name that is no mode, with no settings to move: Stock */
    put_file("port.cfg", "profile=custom\n");
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    CHECK_EQ_INT(port_settings_load().light_effects, 0);
    /* extras.cfg means nothing any more */
    clear_files();
    put_file("port.cfg", "profile=restomod\n");
    put_file("extras.cfg", "lunar_springs=1\n");
    CHECK_EQ_INT(port_extras_load().lunar_springs, 0);
}

static void test_saving(void)
{
    port_settings_set_display_probe(probe);
    clear_files();
    put_file("port.cfg", "profile=restomod\npsx_dir=/second\n");
    /* only what differs goes to the mode's file, and the machine's stays in port.cfg */
    PortSettings s = port_settings_load();
    s.fog = 0, s.laps = 3;
    CHECK(port_settings_save(&s));
    CHECK(strcmp(file_text("restomod.cfg"), "fog=0\nlaps=3\n") == 0 || strcmp(file_text("restomod.cfg"), "laps=3\nfog=0\n") == 0);
    CHECK(strstr(file_text("port.cfg"), "psx_dir=/second") != NULL);
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTOMOD);   /* a change is no change of mode */
    /* extras and settings share the file and keep each other's */
    PortExtras e = port_extras_load();
    e.lunar_springs = 1, e.car_paint[3] = 2;
    CHECK(port_extras_save(&e));
    CHECK(strstr(file_text("restomod.cfg"), "lunar_springs=1\n") != NULL);
    CHECK(strstr(file_text("restomod.cfg"), "car_paint=000200000000\n") != NULL);
    CHECK(strstr(file_text("restomod.cfg"), "laps=3\n") != NULL);
    s = port_settings_load();
    s.fullscreen = 0;
    CHECK(port_settings_save(&s));
    CHECK_EQ_INT(port_extras_load().lunar_springs, 1);
    CHECK_EQ_INT(port_settings_load().fog, 0);
    CHECK_EQ_INT(port_settings_load().fullscreen, 0);
    /* back to its value: out of the file */
    s = port_settings_load();
    s.fog = 1;
    CHECK(port_settings_save(&s));
    CHECK(strstr(file_text("restomod.cfg"), "fog=") == NULL);
    /* a better table value reaches who did not touch it: nothing of the table is in the file */
    CHECK(strstr(file_text("restomod.cfg"), "light_effects") == NULL);
    /* what is fixed in the mode is not written */
    clear_files();
    put_file("port.cfg", "profile=stock\n");
    s = port_settings_load();
    s.format = SCREEN_16_9, s.fullscreen = 0, s.fog = 1;
    CHECK(port_settings_save(&s));   /* the rest is written, what is fixed goes to the log */
    CHECK(strcmp(file_text("stock.cfg"), "fullscreen=0\n") == 0);
    e = port_extras_load();
    e.lunar_springs = 1, e.warrior = 1;
    CHECK(port_extras_save(&e));
    CHECK(strstr(file_text("stock.cfg"), "lunar_springs") == NULL);
    CHECK(strstr(file_text("stock.cfg"), "warrior=1\n") != NULL);
    /* F6 in Stock: the race's own, nothing kept */
    CHECK(!port_extras_set_race_switch(RACE_SWITCH_MARKERS, 0));
    CHECK_EQ_INT(port_extras_race_on(RACE_SWITCH_MARKERS), 1);
}

/* a value equal to the table stays while the file has it, and leaves when the player moves it back */
static void test_kept_lines(void)
{
    port_settings_set_display_probe(probe);
    clear_files();
    put_file("port.cfg", "profile=restomod\n");
    put_file("restomod.cfg", "fog=1\nlaps=3\n");
    PortSettings s = port_settings_load();
    CHECK(port_settings_save(&s));
    CHECK(strstr(file_text("restomod.cfg"), "fog=1\n") != NULL);
    put_file("restomod.cfg", "fog=0\n");
    s = port_settings_load();
    s.fog = 1;
    CHECK(port_settings_save(&s));
    CHECK(strstr(file_text("restomod.cfg"), "fog=") == NULL);
}

/* no room is not "no differences": the mode's file is not emptied */
static void test_no_room(void)
{
    char out[8];
    int dropped = 0;
    CHECK_EQ_INT((int)port_profile_differences(PROFILE_RESTOMOD, "", "laps=3\nfog=0\n", NULL, out, sizeof out, &dropped), -1);
    CHECK_EQ_INT((int)port_profile_differences(PROFILE_RESTOMOD, "fog=0\n", "fog=0\n", NULL, out, sizeof out, &dropped), 0);
    CHECK_EQ_INT(dropped, 0);
    CHECK_EQ_INT((int)port_profile_differences(PROFILE_STOCK, "", "laps=3\n", NULL, out, sizeof out, &dropped), 0);
    CHECK_EQ_INT(dropped, 1);
}

static void test_machine_file(void)
{
    port_settings_set_display_probe(probe);
    clear_files();
    put_file("port.cfg", "profile=restored\npsx_dir=/second\n");
    PortSettings s = port_settings_load();
    /* the settings of another mode are not saved over this one */
    s.profile = PROFILE_RESTOMOD;
    CHECK(!port_settings_save(&s));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTORED);
    CHECK(file_text("restomod.cfg")[0] == '\0');
    /* a line end in the folder would write another key */
    s = port_settings_load();
    snprintf(s.psx_dir, sizeof s.psx_dir, "/second\nprofile=stock");
    CHECK(!port_settings_save(&s));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTORED);
    CHECK(strcmp(file_text("port.cfg"), "profile=restored\npsx_dir=/second\n") == 0);
    /* a new folder is written, the same one is not */
    s = port_settings_load();
    snprintf(s.psx_dir, sizeof s.psx_dir, "/other");
    CHECK(port_settings_save(&s));
    CHECK(strcmp(port_settings_load().psx_dir, "/other") == 0);
    put_file("port.cfg", "profile=restored\npsx_dir=/other\n\n");   /* a mark: rewriting would take the empty line away */
    CHECK(port_settings_save(&s));
    CHECK(strcmp(file_text("port.cfg"), "profile=restored\npsx_dir=/other\n\n") == 0);
}

/* each mode remembers its own; a change of mode writes only the name; back to default empties that mode's file alone */
static void test_modes_remember(void)
{
    port_settings_set_display_probe(probe);
    clear_files();
    CHECK(port_profile_select(PROFILE_RESTOMOD));
    PortSettings s = port_settings_load();
    s.fog = 0;
    CHECK(port_settings_save(&s));
    CHECK(port_profile_select(PROFILE_RESTORED));
    s = port_settings_load();
    CHECK_EQ_INT(s.fog, 0);
    CHECK_EQ_INT(s.refresh_hz, PORT_REFRESH_AUTO);
    s.refresh_hz = 60;
    CHECK(port_settings_save(&s));
    CHECK(port_profile_select(PROFILE_STOCK));
    CHECK_EQ_INT(port_settings_load().refresh_hz, 30);
    CHECK(port_profile_select(PROFILE_RESTOMOD));
    CHECK_EQ_INT(port_settings_load().fog, 0);
    CHECK_EQ_INT(port_settings_load().refresh_hz, PORT_REFRESH_AUTO);
    CHECK(port_profile_select(PROFILE_RESTORED));
    CHECK_EQ_INT(port_settings_load().refresh_hz, 60);
    CHECK(port_profile_reset(PROFILE_RESTORED));
    CHECK_EQ_INT(port_settings_load().refresh_hz, PORT_REFRESH_AUTO);
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTORED);   /* the mode stays */
    CHECK(port_profile_select(PROFILE_RESTOMOD));
    CHECK_EQ_INT(port_settings_load().fog, 0);   /* the others keep theirs */
    CHECK(!port_profile_select(PROFILE_COUNT));
    CHECK(!port_profile_reset(-1));
    /* the folder survives a change of mode */
    put_file("port.cfg", "profile=stock\npsx_dir=/second\n");
    CHECK(port_profile_select(PROFILE_RESTOMOD));
    CHECK(strcmp(port_settings_load().psx_dir, "/second") == 0);
}

/* "Updates and statistics" is the machine's: the switch is written in every mode, the rest of each mode's file kept */
static void test_updates_for_every_mode(void)
{
    port_settings_set_display_probe(probe);
    clear_files();
    put_file("port.cfg", "profile=restored\n");
    put_file("stock.cfg", "units=kmh\n");
    port_updates_set_all(0);
    for (int p = 0; p < PROFILE_COUNT; p++) CHECK_EQ_INT(port_extras_of_profile(p).update_check, 0);
    CHECK(strstr(file_text("stock.cfg"), "units=kmh\n") != NULL);
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTORED);   /* the mode in use stays */
    port_updates_set_all(1);
    for (int p = 0; p < PROFILE_COUNT; p++) CHECK_EQ_INT(port_extras_of_profile(p).update_check, 1);
    CHECK(strstr(file_text("stock.cfg"), "units=kmh\n") != NULL);
    /* Restore profile defaults leaves what is saved, whatever the screen has pending: its Cancel must change nothing */
    port_updates_set_all(0);
    CHECK(port_profile_reset_keeping_updates(PROFILE_RESTORED));
    for (int p = 0; p < PROFILE_COUNT; p++) CHECK_EQ_INT(port_extras_of_profile(p).update_check, 0);
    CHECK(!port_profile_reset_keeping_updates(-1));
}

/* a machine with two logical cores or fewer starts at 1x whatever the mode's table says (2x was 13 fps on a 2010 MacBook, 1x 35); more cores keep the mode's scale;
 * a player's saved render_scale still wins, and a higher choice is saved */
static void test_low_cpu_starts_at_1x(void)
{
    const PortSettings base = port_settings_defaults();
    port_profile_set_cpus(2);
    CHECK_EQ_INT(port_profile_settings(PROFILE_RESTOMOD, base).render_scale, 1);
    CHECK_EQ_INT(port_profile_settings(PROFILE_STOCK, base).render_scale, 1);
    port_profile_set_cpus(1);
    CHECK_EQ_INT(port_profile_settings(PROFILE_RESTOMOD, base).render_scale, 1);
    port_profile_set_cpus(3);
    CHECK_EQ_INT(port_profile_settings(PROFILE_RESTOMOD, base).render_scale, 2);
    port_profile_set_cpus(8);
    CHECK_EQ_INT(port_profile_settings(PROFILE_RESTOMOD, base).render_scale, 2);
    CHECK_EQ_INT(port_profile_settings(PROFILE_RESTORED, base).render_scale, 1);
    port_profile_set_cpus(0);   /* back to the machine's own */
}

int main(void)
{
    test_low_cpu_starts_at_1x();
    test_names_and_monitor();
    test_tables();
    test_free_keys();
    test_light_engine();
    test_keys_the_session_holds();
    test_reading();
    test_saving();
    test_modes_remember();
    test_kept_lines();
    test_no_room();
    test_machine_file();
    test_updates_for_every_mode();
    return TEST_REPORT();
}

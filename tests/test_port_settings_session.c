/* The port's settings in a session: the host's rules over the player's own settings while one is set, the settings a race keeps, and the menu's changes between races. */
#include "port_settings_fixture.h"
#include "formats/track_piece.h"
#include "game/frontend/link_rules.h"
#include "game/frontend/race_settings.h"
#include "game/race/race_net.h"
#include "game/race/race_state.h"

#include <stddef.h>
#include <string.h>

/* a wet race: rain_grip on and the weather rain, both */
static void test_rain_grip_needs_the_rain(void)
{
    setenv("TNFS_RAIN_GRIP", "1", 1);
    setenv("TNFS_WEATHER", "rain", 1);
    CHECK_EQ_INT(port_rain_grip_active(), 1);
    setenv("TNFS_WEATHER", "clear", 1);
    CHECK_EQ_INT(port_rain_grip_active(), 0);
    setenv("TNFS_WEATHER", "rain", 1);
    setenv("TNFS_RAIN_GRIP", "0", 1);
    CHECK_EQ_INT(port_rain_grip_active(), 0);
    unsetenv("TNFS_RAIN_GRIP");
    unsetenv("TNFS_WEATHER");
}

/* port (online): the settings a link race reads are the host's while its rules are set (session_rules.h), and the machine's own again after */
static void test_the_hosts_rules_win_while_set(void)
{
    clear_files();
    unsetenv("TNFS_WEATHER"), unsetenv("TNFS_REVERSE"), unsetenv("TNFS_RAIN_GRIP"), unsetenv("TNFS_LIGHT_TIME");
    session_rules_set(NULL);
    const int weather = port_weather(), grip = port_rain_grip(), lt = port_light_time(), reverse = reverse_track_wanted();
    SessionRules r;
    memset(&r, 0, sizeof r);
    r.weather = (uint8_t)(weather == WEATHER_STORM ? WEATHER_FOG : WEATHER_STORM);
    r.rain_grip = (uint8_t)!grip, r.light_time = (uint8_t)((lt + 1) % 3), r.reverse = (uint8_t)!reverse;
    session_rules_set(&r);
    CHECK_EQ_INT(port_weather(), r.weather);
    CHECK_EQ_INT(port_rain_grip(), r.rain_grip);
    CHECK_EQ_INT(port_light_time(), r.light_time);
    CHECK_EQ_INT(reverse_track_wanted(), r.reverse);
    setenv("TNFS_WEATHER", "clear", 1);   /* a dev override stays the strongest */
    CHECK_EQ_INT(port_weather(), WEATHER_CLEAR);
    unsetenv("TNFS_WEATHER");
    session_rules_set(NULL);
    CHECK_EQ_INT(port_weather(), weather);
    CHECK_EQ_INT(port_rain_grip(), grip);
    CHECK_EQ_INT(port_light_time(), lt);
    CHECK_EQ_INT(reverse_track_wanted(), reverse);
}

/* port (online): radar and the 360 camera run in a link race only under a Restomod host; the machine's file is never changed by that, and its own values return after */
static void start_restomod_with(int weather);

static void restomod_with_radar_and_camera(void)
{
    start_restomod_with(WEATHER_CLEAR);
    PortExtras e = port_extras_load();
    e.bumper_radar = 1, e.follow_camera = 1;
    CHECK(port_extras_save(&e));
    unsetenv("TNFS_BUMPER_RADAR");
}

static void host_of(uint8_t mode, SessionRules *r)
{
    memset(r, 0, sizeof *r);
    r->mode = mode;
    session_rules_set(r);
}

static void test_a_stock_or_restored_host_turns_radar_and_the_360_camera_off(void)
{
    restomod_with_radar_and_camera();
    CHECK_EQ_INT(port_host_allows_radar_and_camera(), 1);
    SessionRules host;
    for (uint8_t mode = SESSION_STOCK; mode <= SESSION_RESTORED; mode++) {
        host_of(mode, &host);
        CHECK_EQ_INT(port_host_allows_radar_and_camera(), 0);
            const PortExtras e = port_extras_load();   /* the machine's own file is as it was */
        CHECK_EQ_INT(e.bumper_radar, 1);
        CHECK_EQ_INT(e.follow_camera, 1);
    }
    session_rules_set(NULL);
    clear_files();
}

static void test_a_restomod_host_leaves_radar_and_the_360_camera_to_each_player(void)
{
    restomod_with_radar_and_camera();
    SessionRules host;
    host_of(SESSION_RESTOMOD, &host);
    CHECK_EQ_INT(port_host_allows_radar_and_camera(), 1);
    session_rules_set(NULL);
    clear_files();
}

static void test_the_local_radar_and_camera_come_back_after_the_race(void)
{
    restomod_with_radar_and_camera();
    SessionRules host;
    host_of(SESSION_STOCK, &host);
    CHECK_EQ_INT(port_host_allows_radar_and_camera(), 0);
    PortSettings now = port_settings_load();   /* the race's end saves the settings */
    now.camera_kind = 2;
    CHECK(port_settings_save(&now));
    session_rules_set(NULL);
    CHECK_EQ_INT(port_host_allows_radar_and_camera(), 1);
    CHECK_EQ_INT(port_extras_load().bumper_radar, 1);
    clear_files();
}

/* port (online): the frame-budget cache and the host's session rules (session_rules.h) */
static void start_restomod_with(int weather)
{
    clear_files();
    unsetenv("TNFS_WEATHER");
    put_file("port.cfg", "profile=restomod\n");
    session_rules_set(NULL);
    PortSettings s = port_settings_load();   /* the cache is filled */
    s.weather = weather;
    CHECK(port_settings_save(&s));
}

/* rules active, then a save (the race's end keeps the camera): the file keeps the machine's weather, not the host's */
static void test_a_save_during_a_race_keeps_the_machines_weather(void)
{
    start_restomod_with(WEATHER_CLEAR);
    SessionRules host;
    memset(&host, 0, sizeof host);
    host.weather = WEATHER_RAIN;
    session_rules_set(&host);
    CHECK_EQ_INT(port_weather(), WEATHER_RAIN);
    PortSettings now = port_settings_load();
    now.camera_kind = 3;
    CHECK(port_settings_save(&now));
    CHECK_EQ_INT(port_settings_load().weather, WEATHER_CLEAR);
    session_rules_set(NULL);
    CHECK_EQ_INT(port_weather(), WEATHER_CLEAR);
    clear_files();
}

/* race 1's rules, cleared, a menu save, race 2's rules, cleared: each read is the one in force */
static void test_a_menu_change_between_two_races_takes_effect(void)
{
    start_restomod_with(WEATHER_CLEAR);
    SessionRules host;
    memset(&host, 0, sizeof host);
    host.weather = WEATHER_RAIN;
    session_rules_set(&host);
    CHECK_EQ_INT(port_weather(), WEATHER_RAIN);
    session_rules_set(NULL);
    CHECK_EQ_INT(port_weather(), WEATHER_CLEAR);
    PortSettings menu = port_settings_load();
    menu.weather = WEATHER_FOG;
    CHECK(port_settings_save(&menu));
    CHECK_EQ_INT(port_weather(), WEATHER_FOG);   /* at once: the writers drop the cache */
    host.weather = WEATHER_STORM;
    session_rules_set(&host);
    CHECK_EQ_INT(port_weather(), WEATHER_STORM);
    session_rules_set(NULL);
    CHECK_EQ_INT(port_weather(), WEATHER_FOG);
    clear_files();
}

/* the host's value wins in a link race (port_snow_weather), as the rain's grip does; the local setting rules without one */
static void test_the_host_decides_the_snow(void)
{
    unsetenv("TNFS_SNOW_WEATHER");
    SessionRules r = { .mode = SESSION_RESTOMOD, .snow_weather = 1 };
    session_rules_set(&r);
    CHECK_EQ_INT(port_snow_weather(), 1);
    r.snow_weather = 0;
    session_rules_set(&r);
    CHECK_EQ_INT(port_snow_weather(), 0);
    session_rules_set(NULL);
}

/* the rules a host in `mode` composes, as a guest reads them off the wire; the host's Restomod file keeps the night whatever mode it is in */
static SessionRules hosted_after_a_restomod_night(int mode)
{
    start_restomod_with(WEATHER_CLEAR);
    PortSettings s = port_settings_load();
    s.light_time = LIGHT_TIME_NIGHT;
    CHECK(port_settings_save(&s));
    CHECK(port_profile_select(mode));
    static const uint8_t records[SESSION_SLOTS * 0x40];
    SessionRules composed, got;
    link_rules_compose(records, 0, &composed);
    uint8_t wire[SESSION_RULES_SIZE];
    session_rules_put(&composed, wire);
    memset(&got, 0, sizeof got);
    CHECK_EQ_INT(session_rules_get(wire, sizeof wire, &got), 1);
    return got;
}

/* a Restomod guest, its own file by day, under those rules: the time its race is lit with */
static int guests_time(const SessionRules *host)
{
    start_restomod_with(WEATHER_CLEAR);
    session_rules_set(host);
    const int t = port_light_time();
    session_rules_set(NULL);
    return t;
}

static void test_a_night_host_gives_a_night_race(void)
{
    unsetenv("TNFS_LIGHT_TIME");
    const SessionRules host = hosted_after_a_restomod_night(PROFILE_RESTOMOD);
    CHECK_EQ_INT(host.light_time, LIGHT_TIME_NIGHT);
    CHECK_EQ_INT(guests_time(&host), LIGHT_TIME_NIGHT);
    clear_files();
}

/* Stock and Restored keep the day (their light time is not the player's to set): a night kept by Restomod does not reach the guest */
static void test_a_stock_or_restored_host_sends_no_night(void)
{
    unsetenv("TNFS_LIGHT_TIME");
    for (int mode = PROFILE_STOCK; mode <= PROFILE_RESTORED; mode++) {
        const SessionRules host = hosted_after_a_restomod_night(mode);
        CHECK_EQ_INT(host.light_time, LIGHT_TIME_DAY);
        CHECK_EQ_INT(guests_time(&host), LIGHT_TIME_DAY);
    }
    clear_files();
}

/* port (online): the host composes its Warrior as its Control Central offers it: the mode's switch or the level (1 and up), and says so (warrior_sent) */
static void test_the_host_sends_its_warrior(void)
{
    clear_files();
    CHECK(port_profile_select(PROFILE_STOCK));   /* config.dat's level (the stub's blank one: 0) and the mode's own switch */
    static const uint8_t records[SESSION_SLOTS * 0x40];
    SessionRules r;
    link_rules_compose(records, 0, &r);
    CHECK(r.warrior_sent == 1 && r.warrior == 0);
    PortExtras e = port_extras_load();
    e.warrior = 1;
    CHECK(port_extras_save(&e));
    link_rules_compose(records, 0, &r);
    CHECK(r.warrior_sent == 1 && r.warrior == 1);
    clear_files();
}

/* port (online): a guest's car 11 in a host-off session is car 0 in the records the host sends (an older or modified guest); the host's own entry, a session
 * whose host has it on, and an older host's rules (no word) are left */
static void set_car(uint8_t *records, int slot, int32_t car)
{
    memcpy(records + slot * RACE_NET_INFO + 2 + offsetof(RaceEntry, car), &car, sizeof car);
}

static int32_t car_of(const uint8_t *records, int slot)
{
    int32_t car;
    memcpy(&car, records + slot * RACE_NET_INFO + 2 + offsetof(RaceEntry, car), sizeof car);
    return car;
}

static void test_the_host_refuses_a_guests_warrior(void)
{
    uint8_t records[SESSION_SLOTS * RACE_NET_INFO] = { 0 };
    SessionRules off = { 0 }, on = { 0 }, older = { 0 };
    off.warrior_sent = 1, on.warrior_sent = 1, on.warrior = 1;   /* older: warrior_sent 0 */
    set_car(records, 0, CAR_WARRIOR), set_car(records, 1, CAR_WARRIOR), set_car(records, 2, 6), set_car(records, 3, CAR_WARRIOR);
    CHECK_EQ_INT(link_rules_refuse_warrior(records, 4, &on), 0);
    CHECK_EQ_INT(link_rules_refuse_warrior(records, 4, &older), 0);
    CHECK_EQ_INT(link_rules_refuse_warrior(records, 4, NULL), 0);
    CHECK_EQ_INT(car_of(records, 1), CAR_WARRIOR);
    CHECK_EQ_INT(link_rules_refuse_warrior(records, 4, &off), 2);
    CHECK_EQ_INT(car_of(records, 0), CAR_WARRIOR);   /* the host's own */
    CHECK_EQ_INT(car_of(records, 1), 0);
    CHECK_EQ_INT(car_of(records, 2), 6);
    CHECK_EQ_INT(car_of(records, 3), 0);
    CHECK_EQ_INT(link_rules_refuse_warrior(records, 4, &off), 0);   /* again: nothing left */
    set_car(records, 5, CAR_WARRIOR);
    CHECK_EQ_INT(link_rules_refuse_warrior(records, 4, &off), 0);   /* only the humans of the session */
}

/* port (online): the host's Single race, Traffic switch goes to a session of two players, in Restomod only; three or more race as before */
static void test_the_host_sends_its_single_race_traffic(void)
{
    static const uint8_t records[SESSION_SLOTS * 0x40];
    SessionRules r;
    clear_files();
    CHECK(port_profile_select(PROFILE_RESTOMOD));
    link_rules_compose(records, 2, &r);
    CHECK_EQ_INT(r.single_race_traffic, 0);   /* the switch is off */
    PortExtras e = port_extras_load();
    e.single_race_traffic = 1;
    CHECK(port_extras_save(&e));
    link_rules_compose(records, 2, &r);
    CHECK_EQ_INT(r.single_race_traffic, 1);
    link_rules_compose(records, 3, &r);
    CHECK_EQ_INT(r.single_race_traffic, 0);
    link_rules_compose(NULL, 0, &r);          /* the lobby's: no race is built from it */
    CHECK_EQ_INT(r.single_race_traffic, 0);
    CHECK(port_profile_select(PROFILE_STOCK));
    link_rules_compose(records, 2, &r);
    CHECK_EQ_INT(r.single_race_traffic, 0);
    clear_files();
}

/* Restomod without the light effects has one weather, clear, whatever the file keeps; the file is left as it is */
static void test_the_weather_follows_the_light_effects(void)
{
    for (int w = WEATHER_CLEAR; w < WEATHER_COUNT; w++) {
        start_restomod_with(w);
        PortSettings s = port_settings_load();
        s.light_effects = 0;
        CHECK(port_settings_save(&s));
        CHECK_EQ_INT(port_weather(), WEATHER_CLEAR);
        CHECK_EQ_INT(port_settings_load().weather, w);
        s.light_effects = 1;
        CHECK(port_settings_save(&s));
        CHECK_EQ_INT(port_weather(), w);
    }
    PortSettings s = port_settings_load();
    s.light_effects = 0;
    CHECK(port_settings_save(&s));
    SessionRules host;   /* a guest runs the host's */
    memset(&host, 0, sizeof host);
    host.weather = WEATHER_RAIN;
    session_rules_set(&host);
    CHECK_EQ_INT(port_weather(), WEATHER_RAIN);
    session_rules_set(NULL);
    port_conditions_force(1, LIGHT_TIME_DAY, WEATHER_RAIN);   /* a replay keeps its own */
    CHECK_EQ_INT(port_weather(), WEATHER_RAIN);
    port_conditions_force(0, 0, 0);
    CHECK_EQ_INT(port_light_effects(), 0);
    port_light_effects_force(1);   /* a tournament that needs the light: on for its race, the file left alone */
    CHECK_EQ_INT(port_light_effects(), 1);
    CHECK_EQ_INT(port_weather_held(), 0);
    CHECK_EQ_INT(port_settings_load().light_effects, 0);
    port_light_effects_force(0);
    CHECK_EQ_INT(port_light_effects(), 0);
    CHECK_EQ_INT(port_weather_held(), 1);
    clear_files();
}

/* conditions somebody else fixed (a replay's, a link host's) that are not clear by day run under the light; a clear day keeps the player's look */
/* the race's track takes some hours and weathers: a saved or fixed one it does not take gives its first */
static void test_the_tracks_conditions_hold(void)
{
    port_conditions_force(1, LIGHT_TIME_DUSK, WEATHER_CLEAR);
    port_track_conditions_set(TRACK_TIME_DAY | TRACK_TIME_NIGHT, TRACK_WEATHER_RAIN);
    CHECK_EQ_INT(port_light_time(), LIGHT_TIME_DAY);
    CHECK_EQ_INT(port_weather(), WEATHER_RAIN);
    port_conditions_force(1, LIGHT_TIME_NIGHT, WEATHER_RAIN);
    CHECK_EQ_INT(port_light_time(), LIGHT_TIME_NIGHT);
    port_track_conditions_set(0, 0);
    port_conditions_force(1, LIGHT_TIME_DUSK, WEATHER_CLEAR);
    CHECK_EQ_INT(port_light_time(), LIGHT_TIME_DUSK);
    CHECK_EQ_INT(port_weather(), WEATHER_CLEAR);
    port_conditions_force(0, 0, 0);
}

static void test_fixed_conditions_bring_the_light(void)
{
    unsetenv("TNFS_LIGHT_TIME"), unsetenv("TNFS_WEATHER"), unsetenv("TNFS_LIGHT_EFFECTS"), unsetenv("TNFS_PSX_LIGHT");
    start_restomod_with(WEATHER_CLEAR);
    PortSettings s = port_settings_load();
    s.light_effects = 0, s.light_time = LIGHT_TIME_NIGHT;
    CHECK(port_settings_save(&s));
    port_conditions_force(1, LIGHT_TIME_NIGHT, WEATHER_CLEAR);
    CHECK_EQ_INT(port_light_effects(), 1);
    port_conditions_force(1, LIGHT_TIME_DAY, WEATHER_RAIN);
    CHECK_EQ_INT(port_light_effects(), 1);
    port_conditions_force(1, LIGHT_TIME_DAY, WEATHER_CLEAR);
    CHECK_EQ_INT(port_light_effects(), 0);
    port_conditions_force(0, 0, 0);
    SessionRules host;
    memset(&host, 0, sizeof host);
    host.light_time = LIGHT_TIME_DUSK;
    session_rules_set(&host);
    CHECK_EQ_INT(port_light_effects(), 1);
    host.light_time = LIGHT_TIME_DAY, host.weather = WEATHER_FOG;
    session_rules_set(&host);
    CHECK_EQ_INT(port_light_effects(), 1);
    host.weather = WEATHER_CLEAR;
    session_rules_set(&host);
    CHECK_EQ_INT(port_light_effects(), 0);
    session_rules_set(NULL);
    CHECK_EQ_INT(port_light_effects(), 0);
    CHECK_EQ_INT(port_settings_load().light_effects, 0);
    clear_files();
}

/* a host without the light effects races a clear day, whatever time its file keeps, and says so */
static void test_a_host_without_the_light_sends_a_clear_day(void)
{
    start_restomod_with(WEATHER_RAIN);
    PortSettings s = port_settings_load();
    s.light_effects = 0, s.light_time = LIGHT_TIME_NIGHT;
    CHECK(port_settings_save(&s));
    static const uint8_t records[SESSION_SLOTS * 0x40];
    SessionRules r;
    link_rules_compose(records, 0, &r);
    CHECK_EQ_INT(r.weather, WEATHER_CLEAR);
    CHECK_EQ_INT(r.light_time, LIGHT_TIME_DAY);
    clear_files();
}

/* without the light effects a race is by day, whatever time the file keeps: what a replay of it records */
static void test_the_time_is_day_without_the_light(void)
{
    unsetenv("TNFS_LIGHT_TIME"), unsetenv("TNFS_LIGHT_EFFECTS"), unsetenv("TNFS_PSX_LIGHT");
    start_restomod_with(WEATHER_CLEAR);
    PortSettings s = port_settings_load();
    s.light_effects = 0, s.light_time = LIGHT_TIME_NIGHT;
    CHECK(port_settings_save(&s));
    CHECK_EQ_INT(port_light_time(), LIGHT_TIME_DAY);
    CHECK_EQ_INT(port_settings_load().light_time, LIGHT_TIME_NIGHT);
    s.light_effects = 1;
    CHECK(port_settings_save(&s));
    CHECK_EQ_INT(port_light_time(), LIGHT_TIME_NIGHT);
    clear_files();
}

int main(void)
{
    test_the_time_is_day_without_the_light();
    test_the_tracks_conditions_hold();
    test_fixed_conditions_bring_the_light();
    test_a_host_without_the_light_sends_a_clear_day();
    test_the_weather_follows_the_light_effects();
    test_the_host_sends_its_single_race_traffic();
    test_the_host_refuses_a_guests_warrior();
    test_the_host_sends_its_warrior();
    test_a_night_host_gives_a_night_race();
    test_a_stock_or_restored_host_sends_no_night();
    test_the_host_decides_the_snow();
    test_a_save_during_a_race_keeps_the_machines_weather();
    test_a_menu_change_between_two_races_takes_effect();
    test_the_hosts_rules_win_while_set();
    test_a_stock_or_restored_host_turns_radar_and_the_360_camera_off();
    test_a_restomod_host_leaves_radar_and_the_360_camera_to_each_player();
    test_the_local_radar_and_camera_come_back_after_the_race();
    test_rain_grip_needs_the_rain();
    clear_files();
    return TEST_REPORT();
}

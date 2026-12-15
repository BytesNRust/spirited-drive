/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: what usage statistics v2 tells of a race (game/frontend/usage_race.h) and what the drive counts for it (game/viewer/drive_told.h). */
#include "game/frontend/usage_race.h"
#include "game/viewer/drive_told.h"
#include "test.h"

#include <string.h>

static UsageRaceRaw plain(void)
{
    return (UsageRaceRaw){ .track = 0, .car = 0, .mode = "stock", .race_type = 2, .over = 1, .end_request = 1, .place = 0, .seconds = 95,
                           .told = { .laps = 2, .camera = -1 }, .racers = 8, .automatic = 1 };
}

static void test_result_and_position(void)
{
    UsageRaceRaw r = plain();
    r.place = 2;
    UsageRaceEnd e = usage_race_of(&r);
    CHECK(strcmp(e.result, "finished") == 0);
    CHECK_EQ_INT(e.position, 3);
    CHECK(strcmp(e.kind, "single") == 0 && strcmp(e.track, "city") == 0 && strcmp(e.car, "rx7") == 0 && strcmp(e.mode, "stock") == 0);
    CHECK_EQ_INT(e.seconds, 95);
    CHECK_EQ_INT(e.laps, 2);
    CHECK_EQ_INT(e.racers, 8);
    CHECK(strcmp(e.gearbox, "auto") == 0);
    CHECK(e.net == NULL && e.drop == NULL && e.humans == 0 && !e.has_camera);
    CHECK(e.weather == NULL && e.light == NULL && e.difficulty == NULL);
    r.end_request = 0x10;
    e = usage_race_of(&r);
    CHECK(strcmp(e.result, "dnf") == 0);
    CHECK_EQ_INT(e.position, 0);
    r.over = 0;
    CHECK(strcmp(usage_race_of(&r).result, "quit") == 0);
    r.over = 1, r.end_request = 0;
    CHECK(strcmp(usage_race_of(&r).result, "quit") == 0);
}

static void test_kind_track_car(void)
{
    static const char *const KINDS[4] = { "time_trial", "head_to_head", "single", "tournament" };
    UsageRaceRaw r = plain();
    for (int k = 0; k < 4; k++) {
        r.race_type = k;
        CHECK(strcmp(usage_race_of(&r).kind, KINDS[k]) == 0);
    }
    r.track = 10, r.car = 11;
    CHECK(strcmp(usage_race_of(&r).track, "lunar") == 0 && strcmp(usage_race_of(&r).car, "warrior") == 0);
    r.track = -1, r.car = -1;
    CHECK(strcmp(usage_race_of(&r).track, "added") == 0 && strcmp(usage_race_of(&r).car, "added") == 0);
}

static void test_conditions(void)
{
    UsageRaceRaw r = plain();
    r.told = (DriveTold){ .laps = 4, .weather = 1, .light = 3, .reverse = 1, .camera = 2, .fps = 59, .hz = 60, .difficulty = 2 };
    r.mirror = 1, r.rally = 1, r.cheats = 1, r.automatic = 0;
    UsageRaceEnd e = usage_race_of(&r);
    CHECK(strcmp(e.weather, "fog") == 0 && strcmp(e.light, "night") == 0 && strcmp(e.difficulty, "hard") == 0 && strcmp(e.gearbox, "manual") == 0);
    CHECK(e.mirror && e.rally && e.reverse && e.cheats);
    CHECK(e.has_camera && e.camera == 2);
    CHECK_EQ_INT(e.fps, 59);
    CHECK_EQ_INT(e.hz, 60);
    r.told.weather = 2, r.told.light = 1, r.told.difficulty = 0;
    e = usage_race_of(&r);
    CHECK(strcmp(e.weather, "rain") == 0 && strcmp(e.light, "dawn") == 0);
    r.told.weather = 3, r.told.light = 2, r.told.difficulty = 1;
    e = usage_race_of(&r);
    CHECK(strcmp(e.weather, "storm") == 0 && strcmp(e.light, "dusk") == 0 && strcmp(e.difficulty, "easy") == 0);
    r.told.snow = 1;
    CHECK(strcmp(usage_race_of(&r).weather, "snow") == 0);
    r.told.camera = 6;   /* the attached camera has no number of the contract's */
    CHECK(!usage_race_of(&r).has_camera);
}

static void test_network(void)
{
    UsageRaceRaw r = plain();
    r.linked = 1, r.host = 1, r.humans = 3;
    UsageRaceEnd e = usage_race_of(&r);
    CHECK(strcmp(e.net, "host") == 0 && e.humans == 3 && e.drop == NULL);
    r.host = 0, r.others_dropped = 1;
    e = usage_race_of(&r);
    CHECK(strcmp(e.net, "guest") == 0 && strcmp(e.drop, "others") == 0);
    r.watching = 1, r.lost = 1;
    e = usage_race_of(&r);
    CHECK(strcmp(e.net, "watch") == 0 && strcmp(e.drop, "me") == 0);
    r = plain();
    r.humans = 3, r.others_dropped = 1, r.lost = 1;   /* old words of a link that is over */
    e = usage_race_of(&r);
    CHECK(e.net == NULL && e.humans == 0 && e.drop == NULL);
}

/* the frames counted while the race runs: a pause or a load between two of them is left out */
static void test_drive_counts(void)
{
    DriveCount c;
    drive_count_start(&c);
    DriveTold t = { 0 };
    drive_count_end(&c, &t);
    CHECK_EQ_INT(t.fps, 0);
    CHECK_EQ_INT(t.camera, -1);
    uint32_t now = 1000;
    drive_count_frame(&c, now, 0, 3);   /* the countdown: no camera, no time */
    for (int i = 0; i <= 120; i++) drive_count_frame(&c, now += 20, 1, 2);
    drive_count_frame(&c, now += 30000, 1, 4);   /* a pause */
    for (int i = 0; i < 120; i++) drive_count_frame(&c, now += 20, 1, 4);
    drive_count_frame(&c, now += 20, 1, -1);   /* the view on another car: its camera is not the player's */
    drive_count_frame(&c, now += 20, 0, 1);   /* the finish's outside view */
    drive_count_end(&c, &t);
    CHECK_EQ_INT(t.fps, 50);
    CHECK_EQ_INT(t.camera, 4);
}

/* how far the player's car got, per cent of the race distance ((lap - 1) * nodes + node + 1 - moved over (nodes - moved) * laps, as the finish estimate) */
static void test_progress(void)
{
    CHECK_EQ_INT(drive_told_progress(1, 0, 1000, 0, 2, 0), 0);              /* just off the line */
    CHECK_EQ_INT(drive_told_progress(1, 499, 1000, 0, 2, 0), 25);           /* half of the first of two laps */
    CHECK_EQ_INT(drive_told_progress(2, 499, 1000, 0, 2, 0), 75);
    CHECK_EQ_INT(drive_told_progress(3, 0, 1000, 0, 2, 0), 100);            /* past the last lap: finished */
    CHECK_EQ_INT(drive_told_progress(1, 1500, 1000, 0, 1, 0), 100);         /* never more than 100 */
    CHECK_EQ_INT(drive_told_progress(1, 300, 1000, 200, 1, 0), 12);         /* the moved grid's road behind is not raced: 101 of 800 */
    CHECK_EQ_INT(drive_told_progress(1, 10, 1000, 200, 1, 0), 0);           /* behind the grid: not negative */
    CHECK_EQ_INT(drive_told_progress(1, 5, 0, 0, 1, 0), 0);                 /* a track with no nodes: nothing to divide by */
    CHECK_EQ_INT(drive_told_progress(1, 5, 1000, 0, 0, 0), 0);
    CHECK_EQ_INT(drive_told_progress(1, 10, 1000, 0, 1, 1), 100);           /* finished is 100 whatever the node says */
}

/* the race's words carry the progress and whether it is the install's first race */
static void test_progress_and_first(void)
{
    UsageRaceRaw r = plain();
    r.end_request = 0, r.over = 0, r.progress = 37, r.has_progress = 1, r.first = 1;
    UsageRaceEnd e = usage_race_of(&r);
    CHECK(strcmp(e.result, "quit") == 0);
    CHECK(e.has_progress && e.progress == 37 && e.first == 1);
    r.has_progress = 0, r.first = 0;
    e = usage_race_of(&r);
    CHECK(!e.has_progress && e.first == 0);
}

/* a game found at one of --net-host's addresses is "direct", any other "lan"; the address is the driver's (IP, then port) */
static void test_found(void)
{
    static const char *const HOSTS[] = { "192.168.1.20:9495", "not an address", "10.0.0.5:9497", NULL };
    const uint8_t direct[6] = { 10, 0, 0, 5, 0x25, 0x17 }, other[6] = { 192, 168, 1, 21, 0x25, 0x17 };
    CHECK(strcmp(usage_net_found(direct, HOSTS), "direct") == 0);
    CHECK(strcmp(usage_net_found(other, HOSTS), "lan") == 0);
    CHECK(strcmp(usage_net_found(direct, NULL), "lan") == 0);
}

int main(void)
{
    test_result_and_position();
    test_progress();
    test_progress_and_first();
    test_kind_track_car();
    test_conditions();
    test_network();
    test_drive_counts();
    test_found();
    return TEST_REPORT();
}

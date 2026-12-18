/* The head to head opponent's arrows (central_select.c): 0..7 as the original steps them, and the Warrior (11)
 * between 7 and 0 with the port's Warrior-as-a-rival extra. dep59 step 4 (T6): in an edition its cars (car_list.h), for the player's
 * car and the head to head rival; a single race, a tournament, a link game and the standard edition as they were. */
#include "game/frontend/central_run.h"
#include "game/race/car_registry.h"
#include "game/sys/track_registry.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

#include "game/platform/platform.h"

/* central_draw.c reaches variant_rule.c, whose rule reads the Mirror and Rally switches through
 * port_extras_load, which reads user/extras.cfg through the platform; the test has no file */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }
bool platform_user_file_exists(const char *name)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(name, &size);
    if (data != NULL) platform_free_file(data);
    return data != NULL;
}

static int16_t race_type = 1, opponent, net_self, rival, player_car, warrior, track, warrior_keep = 1;
static Edition edition;   /* cars 0: the standard edition */
static int16_t lost;

static void bind(ControlCentralState *st)
{
    st->race_type = &race_type, st->opponent = &opponent, st->net_self = &net_self, st->warrior_rival = &rival, st->edition = &edition;
    st->player_car = &player_car, st->warrior = &warrior, st->track = &track, st->warrior_keep = &warrior_keep, st->lost = lost;
}

static int16_t up(int16_t from)
{
    ControlCentralState st = { 0 };
    bind(&st);
    CentralRun r = { 0 };
    r.st = &st;
    opponent = from;
    central_opponent_up(&r, 0);
    return opponent;
}

static int16_t down(int16_t from)
{
    ControlCentralState st = { 0 };
    bind(&st);
    CentralRun r = { 0 };
    r.st = &st;
    opponent = from;
    central_opponent_down(&r, 0);
    return opponent;
}

static void no_flags(void *ctx) { (void)ctx; }

/* the player's car one on (`step` 1) or back from `from` */
static int16_t car(int16_t from, int step)
{
    ControlCentralState st = { 0 };
    bind(&st);
    ControlCentralOps o = { 0 };
    o.car_flags = no_flags;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o;
    player_car = from;
    if (step > 0) central_car_up(&r);
    else central_car_down(&r);
    return player_car;
}

static void add(const char *id, const char *stem)
{
    CarPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "%s", id);
    snprintf(p.stem, sizeof p.stem, "%s", stem);
    p.dash_model = -1;
    CHECK(car_registry_add(&p, NULL, 0) >= CAR_ADDED_FIRST);
}

static void edition_of(const char *const *ids, int n)
{
    memset(&edition, 0, sizeof edition);
    for (int i = 0; i < n; i++) snprintf(edition.car[i], sizeof edition.car[i], "%s", ids[i]);
    edition.cars = n;
}

/* dep59 step 4 T6: the standard edition's arrows are the original's; an edition's step through its cars (car_list.h), the player's
 * car's and the head to head rival's */
static void test_edition_cars(void)
{
    car_registry_clear();
    add("a", "A1"), add("b", "B1");   /* 16 and 17 */
    race_type = 1, rival = 0, warrior = 0, lost = 0;
    edition_of(NULL, 0);   /* the standard edition: the added cars never offered */
    CHECK_EQ_INT(up(7), 0);
    CHECK_EQ_INT(down(0), 7);
    CHECK_EQ_INT(car(7, 1), 0);
    CHECK_EQ_INT(car(0, -1), 7);
    edition_of((const char *const[]){ "rx7", "nsx" }, 2);
    CHECK_EQ_INT(up(0), 1);   /* head to head */
    CHECK_EQ_INT(up(1), 0);
    CHECK_EQ_INT(down(0), 1);
    CHECK_EQ_INT(car(0, 1), 1);
    CHECK_EQ_INT(car(0, -1), 1);
    CHECK_EQ_INT(up(5), 0);   /* a car it does not list: its first */
    edition_of((const char *const[]){ "viper", "a", "b" }, 3);
    CHECK_EQ_INT(up(5), 16);
    CHECK_EQ_INT(up(17), 5);
    CHECK_EQ_INT(down(5), 17);
    rival = 1, warrior = 1;   /* the Warrior only when the edition lists it */
    CHECK_EQ_INT(up(17), 5);
    CHECK_EQ_INT(car(17, 1), 5);
    edition_of((const char *const[]){ "viper", "warrior" }, 2);
    CHECK_EQ_INT(up(5), 11);
    CHECK_EQ_INT(car(11, 1), 5);
    rival = 0, warrior = 0;
    edition_of((const char *const[]){ "viper", "a", "b" }, 3);
    race_type = 0;   /* a time trial: the player's car only, no rival */
    CHECK_EQ_INT(car(5, 1), 16);
    race_type = 2;   /* a single race: the opponent keeps its 0..8 (the field), the player's car its list */
    CHECK_EQ_INT(up(8), 0);
    CHECK_EQ_INT(down(0), 8);
    race_type = 3, track = 0;   /* a tournament: its class */
    CHECK_EQ_INT(car(2, 1), 0);
    CHECK_EQ_INT(car(0, -1), 2);
    race_type = 1, lost = 1, net_self = 1;   /* a link game: the original's */
    CHECK_EQ_INT(car(7, 1), 0);
    CHECK_EQ_INT(car(0, -1), 7);
    lost = 0, net_self = 0;
    /* the screen's start: a car the edition lists stays; one it does not becomes its first, the player's and the head to head rival */
    ControlCentralState st = { 0 };
    bind(&st);
    player_car = 17, opponent = 16;
    central_car_start(&st);
    CHECK(player_car == 17 && opponent == 16);
    player_car = 3, opponent = 40;
    central_car_start(&st);
    CHECK(player_car == 5 && opponent == 5);
    race_type = 2, opponent = 8;   /* a single race's opponent is the field's, not a car */
    central_car_start(&st);
    CHECK_EQ_INT(opponent, 8);
    race_type = 1;
    edition_of(NULL, 0), player_car = 17, opponent = 16;   /* the standard edition: an added car goes back to car 0 */
    central_car_start(&st);
    CHECK(player_car == 0 && opponent == 0);
    car_registry_clear();
}

/* dep59 step 4 T8: the screen's start: a track the edition lists stays, one it does not becomes its first (the hidden track is never
 * listed); the standard edition leaves the original's tracks to the original's start */
static void test_edition_tracks_at_the_start(void)
{
    ControlCentralState st = { 0 };
    bind(&st);
    memset(&edition, 0, sizeof edition);
    edition.cars = 1, snprintf(edition.car[0], sizeof edition.car[0], "rx7");
    edition.tracks = 2, snprintf(edition.track[0], sizeof edition.track[0], "rusty"), snprintf(edition.track[1], sizeof edition.track[1], "vegas");
    track = 8;
    central_track_start(&st);
    CHECK_EQ_INT(track, 8);
    track = 0;
    central_track_start(&st);
    CHECK_EQ_INT(track, 3);
    snprintf(edition.track[1], sizeof edition.track[1], "hidden");
    track = 9;
    central_track_start(&st);
    CHECK_EQ_INT(track, 3);
    memset(&edition, 0, sizeof edition);   /* the standard edition */
    track = 5;
    central_track_start(&st);
    CHECK_EQ_INT(track, 5);
}

static int16_t add_track(const char *id, const char *stem)
{
    TrackPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "%s", id), snprintf(p.name, sizeof p.name, "%s", id), snprintf(p.stem, sizeof p.stem, "%s", stem);
    p.spec.kind = TRACK_KIND_STAGE, p.spec.segments = 1, p.spec.times = TRACK_TIME_DAY, p.fingerprint = 7;
    return (int16_t)track_registry_add(&p, NULL, 0);
}

/* an added track left picked (an edition's, then the standard one again, then Multiplayer) is never the start of a screen that does not
 * offer it: the standard edition lists none, and a link game's guests know the original's nine alone (race_net_track_ok) */
static void test_added_track_at_the_start(void)
{
    ControlCentralState st = { 0 };
    track_registry_clear();
    const int16_t added = add_track("alp-pass", "ZZA");
    CHECK(added >= TRACK_ADDED_FIRST);
    for (lost = 0; lost <= 1; lost++) {   /* a single player screen, then a link game's */
        bind(&st);
        memset(&edition, 0, sizeof edition);   /* the standard edition */
        track = added;
        central_track_start(&st);
        CHECK_EQ_INT(track, 0);
    }
    edition.cars = 1, snprintf(edition.car[0], sizeof edition.car[0], "rx7");
    edition.tracks = 2, snprintf(edition.track[0], sizeof edition.track[0], "alp-pass"), snprintf(edition.track[1], sizeof edition.track[1], "rusty");
    lost = 0, bind(&st), track = added;   /* an edition's own track stays */
    central_track_start(&st);
    CHECK_EQ_INT(track, added);
    lost = 1, bind(&st);   /* never in a link game: the first of the original's */
    central_track_start(&st);
    CHECK_EQ_INT(track, 3);
    edition.tracks = 1, track = added;   /* an edition of added tracks alone */
    central_track_start(&st);
    CHECK_EQ_INT(track, 0);
    lost = 0;
    memset(&edition, 0, sizeof edition);
    track_registry_clear();
}

/* The CD's files are not read by this test (the tables start as the built-in defaults). */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

/* a link game's guests have their own added cars, under numbers that need not match: no screen starts on one, whatever the edition */
static void test_added_car_at_the_start_of_a_link_game(void)
{
    ControlCentralState st = { 0 };
    car_registry_clear();
    add("a", "A1"), add("b", "B1");   /* 16 and 17 */
    edition_of((const char *const[]){ "a", "nsx", "b" }, 3);
    race_type = 1, lost = 1, player_car = 17, opponent = 16;
    bind(&st);
    central_car_start(&st);
    CHECK_EQ_INT(player_car, 1);
    CHECK_EQ_INT(opponent, 1);
    edition_of((const char *const[]){ "a" }, 1);   /* added cars alone: car 0 */
    player_car = 16, opponent = 3;
    central_car_start(&st);
    CHECK_EQ_INT(player_car, 0);
    lost = 0;
    car_registry_clear();
}

int main(void)
{
    rival = 0;
    CHECK_EQ_INT(up(6), 7);
    CHECK_EQ_INT(up(7), 0);
    CHECK_EQ_INT(down(0), 7);
    CHECK_EQ_INT(up(11), 0);      /* the original's own way back from 11 */
    CHECK_EQ_INT(down(11), 7);
    rival = 1;
    CHECK_EQ_INT(up(7), 11);
    CHECK_EQ_INT(up(11), 0);
    CHECK_EQ_INT(down(0), 11);
    CHECK_EQ_INT(down(11), 7);
    CHECK_EQ_INT(up(3), 4);
    /* a single race (type 2) keeps its 0..8 */
    race_type = 2;
    rival = 0;   /* the Warrior Rival Car switch Off: the field's 8 is the last */
    CHECK_EQ_INT(up(8), 0);
    CHECK_EQ_INT(down(0), 8);
    rival = 1;   /* On: a single race offers the Warrior too, after the field (8) and before car 0 */
    CHECK_EQ_INT(up(7), 8);
    CHECK_EQ_INT(up(8), 11);
    CHECK_EQ_INT(up(11), 0);
    CHECK_EQ_INT(down(0), 11);
    CHECK_EQ_INT(down(11), 8);
    rival = 0;
    CHECK_EQ_INT(up(11), 0);   /* a Warrior left over with the switch Off steps on to car 0 as before */
    test_edition_cars();
    test_edition_tracks_at_the_start();
    test_added_track_at_the_start();
    test_added_car_at_the_start_of_a_link_game();
    return TEST_REPORT();
}

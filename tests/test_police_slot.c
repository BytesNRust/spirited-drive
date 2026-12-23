/* The police car's slot (race_state.h): after the last racer, 2 in a head to head; what asks for the police car finds it there. */
#include "game/race/ai_lanes.h"
#include "game/race/ai_manager.h"
#include "game/race/ai_police.h"
#include "game/race/car_held.h"
#include "game/race/police_lights.h"
#include "game/race/race_models.h"
#include "game/race/race_chase.h"
#include "game/race/race_replay_image.h"
#include "test.h"

#include <string.h>

static void test_slot(void)
{
    static RaceState race;
    race.racers = 2, race.cops = 1;
    CHECK_EQ_INT(race_police_slot(&race), 2);
    race.racers = 1;
    CHECK_EQ_INT(race_police_slot(&race), 2);
    race.racers = 8, race.cops = 0;
    CHECK_EQ_INT(race_police_slot(&race), 2);      /* no police: the callers' slot 2 as before */
    race.cops = 1;
    CHECK_EQ_INT(race_police_slot(&race), 8);      /* behind the eight racers, not the third one */
}

/* eight racers and one police car: slot 2 is a racer, the police car is in slot 8 */
static void test_eight_racers(void)
{
    static RaceState race;
    static Car player, third, cop;
    race.racers = 8, race.cops = 1, race.unknown_4fbab8 = 1;
    race.cars[0] = &player, race.cars[2] = &third, race.cars[8] = &cop;
    player.index = 0, player.node = 110;
    third.index = 2, third.flags_51a = 4, third.flags_175 = 4;
    cop.index = 8, cop.flags_51a = 4, cop.flags_175 = 4, cop.node = 100;

    CHECK(police_lights_on(&race, &cop));
    CHECK(!police_lights_on(&race, &third));

    CHECK(race_chase_ahead_of_police(&race, 0, 20));   /* the player 10 nodes ahead of the police car */

    player.flags_176[0] = 1, player.throttle = 100;
    third.x = 1000, cop.x = -1000, cop.z = third.z = 1000;
    car_pulled_over(&player, &race);
    const int32_t steer = player.steer;
    player.steer = 0, cop.x = third.x = -1000;
    car_pulled_over(&player, &race);
    CHECK_EQ_INT(steer, player.steer);                /* it steered toward the police car, not the third racer */

    cop.flags_175 = 4, third.flags_175 = 4;
    ai_release_cops(&race, 0);
    CHECK_EQ_INT(cop.flags_175 & 4, 0);
    CHECK_EQ_INT(third.flags_175 & 4, 4);
}

/* several police cars (cops > 1): they sit in a row behind the racers */
static void test_several(void)
{
    static RaceState race;
    static Car car[9];
    race.racers = 2, race.cops = 1;
    CHECK(race_is_police(&race, 2));
    CHECK(!race_is_police(&race, 3) && !race_is_police(&race, 1));
    race.cops = 0;
    CHECK(race_is_police(&race, 2));                  /* no police: slot 2 as before, the callers' own guards say there is none */
    CHECK(!race_is_police(&race, 3));
    race.cops = 5;
    CHECK(race_is_police(&race, 2) && race_is_police(&race, 6));
    CHECK(!race_is_police(&race, 1) && !race_is_police(&race, 7));

    race.cops = 3, race.unknown_4fbab8 = 1;
    for (int i = 0; i < 9; i++) car[i].index = i, race.cars[i] = &car[i];
    car[0].node = 100, car[1].node = 100;
    car[2].node = 10, car[3].node = 90, car[4].node = 300, car[5].node = 100;   /* car 5 is traffic */
    for (int i = 2; i < 5; i++) car[i].flags_51a = 4, car[i].flags_175 = 4;
    CHECK_EQ_INT(race_police_nearest(&race, 100), 3);
    car[3].flags_51a = 0;                             /* not out yet: the nearest of those that are */
    CHECK_EQ_INT(race_police_nearest(&race, 100), 2);

    CHECK(police_lights_on(&race, &car[4]));
    CHECK(!police_lights_on(&race, &car[5]));
    ai_release_cops(&race, 0);
    for (int i = 2; i < 5; i++) CHECK_EQ_INT(car[i].flags_175 & 4, 0);
}

/* every police car gets the police model, and the traffic sits behind the last of them */
static void test_models(void)
{
    static RaceState race;
    race.race_type = 1, race.humans = 1, race.racers = 2, race.cops = 5, race.traffic_setting = 2;
    race.entries[0].car = 0, race.entries[1].car = 1;
    race_random_seed(&race, 7);
    race_models(&race);
    for (int i = 3; i < 7; i++) CHECK_EQ_INT(race.models[i], race.models[2]);
    CHECK(race.models[7] != race.models[2] && race.models[8] != race.models[2]);
}

/* a patrol each in the track's (patrols + 1) parts, at most an eighth of a part off its place */
static void test_patrol_nodes(void)
{
    for (int i = 0; i < 5; i++) {
        CHECK_EQ_INT(race_patrol_node(6000, i, 5, 0x8000), 1000 * (i + 1));
        CHECK_EQ_INT(race_patrol_node(6000, i, 5, 0), 1000 * (i + 1) - 125);
        CHECK_EQ_INT(race_patrol_node(6000, i, 5, 0xffff), 1000 * (i + 1) + 124);
    }
    CHECK_EQ_INT(race_patrol_node(0, 0, 5, 0), 0);
}

/* with several patrols nobody is chased in the race's first ten seconds (600 ticks) */
static void test_quiet_start(void)
{
    static RaceState race;
    static Car player, cop;
    static Tri tri;
    race.tri = &tri, race.cops = 5, race.racers = 2, race.cars[0] = &player, race.cars[2] = &cop;
    player.node = 100, player.ai_speed = 0x200000, cop.node = 101;
    int32_t wish[3] = { 0, 0, 0 };
    race.tick = 599;
    ai_police_stop(&cop, &race, 0, wish);
    CHECK_EQ_INT(race.unknown_4c5cd8, 0);
    race.tick = 600;
    ai_police_stop(&cop, &race, 0, wish);
    CHECK_EQ_INT(race.unknown_4c5cd8, 1);
}

/* a patrol stays where it drives: the head to head's respawn of cars out of the player's sight leaves it */
static void test_patrols_stay(void)
{
    static RaceState race;
    static Car player, rival, cop;
    static uint8_t data[0x15b0c + 3 * 1024];
    static Tri tri;
    tri.data = data, tri.size = sizeof data;
    race.tri = &tri, race.cops = 5, race.racers = 2, race.humans = 1, race.car_count = 3, race.cars[0] = &player, race.cars[1] = &rival, race.cars[2] = &cop;
    player.index = 0, rival.index = 1, cop.index = 2, cop.node = 500, cop.flags_174 = AI_COP;
    CHECK_EQ_INT(ai_lane_update(&cop, &race), 1);
    CHECK_EQ_INT(cop.node, 500);
    ai_recheck_cars(&race);
    CHECK_EQ_INT(cop.node, 500);
}

static void test_replay_setup(void)
{
    static uint8_t setup[REPLAY_SETUP_SIZE];
    RaceState race;
    memset(&race, 0, sizeof race);
    strcpy(race.track_name, "cy1");
    ReplayRace out;
    race.racers = 2, race.cops = 5, race.traffic_setting = 2, race.humans = 1, race.race_type = 1, race.laps_setting = 1;
    race_replay_image_setup(&race, 1, setup);
    CHECK(race_replay_image_race(setup, &out));
    CHECK_EQ_INT(out.field.cops, 5);
    race.cops = 6, race.traffic_setting = 0;
    race_replay_image_setup(&race, 1, setup);
    CHECK(!race_replay_image_race(setup, &out));      /* more than the nine cars hold beside the two racers */
}

int main(void)
{
    test_slot();
    test_eight_racers();
    test_several();
    test_models();
    test_patrol_nodes();
    test_quiet_start();
    test_patrols_stay();
    test_replay_setup();
    return TEST_REPORT();
}

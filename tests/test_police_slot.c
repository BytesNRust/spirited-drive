/* The police car's slot (race_state.h): after the last racer, 2 in a head to head; what asks for the police car finds it there. */
#include "game/race/ai_lanes.h"
#include "game/race/car_held.h"
#include "game/race/police_lights.h"
#include "game/race/race_chase.h"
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

int main(void)
{
    test_slot();
    test_eight_racers();
    return TEST_REPORT();
}

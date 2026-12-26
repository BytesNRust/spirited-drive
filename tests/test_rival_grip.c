/* port (rival grip, Restomod): in rain and on snow the computer rivals lose grip as the player does: the share of its dry grip a rival
 * has, and of its target speed it keeps. Dry roads, police, traffic and the flag off are as the exe's. */
#include "game/race/ai_grip.h"
#include "game/race/ai_lanes.h"
#include "game/race/rally_gravel.h"
#include "test.h"

#include <string.h>

enum { ONE = 0x10000 };

static RaceState race;
static Car car;

static void wet_road(void)
{
    memset(&race, 0, sizeof race), memset(&car, 0, sizeof car);
    race.surfaces[0].grip = 0xcc, race.port_grip_dry[0] = 0x100;
    race.surfaces[1].grip = 0x80, race.port_grip_dry[1] = 0x80;
    race.port_rival_grip = 1;
    car.flags_174 = AI_RACER;
}

static void test_only_the_rivals_lose_it(void)
{
    wet_road();
    CHECK_EQ_INT(ai_grip_share(&race, &car), (0xcc << 16) / 0x100);
    car.flags_174 = 0;
    CHECK_EQ_INT(ai_grip_share(&race, &car), ONE);   /* traffic */
    car.flags_174 = AI_RACER | AI_COP;
    CHECK_EQ_INT(ai_grip_share(&race, &car), ONE);   /* police */
    car.flags_174 = AI_RACER;
    race.port_rival_grip = 0;
    CHECK_EQ_INT(ai_grip_share(&race, &car), ONE);
    CHECK_EQ_INT(ai_grip_pace(&race, &car), ONE);
}

static void test_a_dry_race_is_untouched(void)
{
    wet_road();
    race.surfaces[0].grip = 0x100;
    CHECK_EQ_INT(ai_grip_share(&race, &car), ONE);
    car.surface = 1;   /* a dry shoulder grips less than the road, and still counts as dry */
    CHECK_EQ_INT(ai_grip_share(&race, &car), ONE);
    CHECK_EQ_INT(ai_grip_pace(&race, &car), ONE);
}

/* the speed goes down only in bends, the whole cut in a sharp one */
static void test_the_pace_drops_in_bends(void)
{
    wet_road();
    race.ai.bend = 0;
    CHECK_EQ_INT(ai_grip_pace(&race, &car), ONE);
    race.ai.bend = 0x40000;
    const int32_t sharp = ai_grip_pace(&race, &car);
    CHECK(sharp > 0xe300 && sharp < 0xe500);   /* sqrt(0.797) */
    race.ai.bend = 0x1000000 - 0x40000;        /* the other way round */
    CHECK_EQ_INT(ai_grip_pace(&race, &car), sharp);
    race.ai.bend = 0x10000;
    CHECK(ai_grip_pace(&race, &car) > sharp && ai_grip_pace(&race, &car) < ONE);
}

static void test_snow_has_its_own_share(void)
{
    wet_road();
    race.port_rally_gravel = RALLY_GRAVEL_SNOW;
    race.ai.bend = 0x40000;
    CHECK_EQ_INT(ai_grip_share(&race, &car), AI_GRIP_SNOW);
    CHECK(ai_grip_pace(&race, &car) > 0xc000 && ai_grip_pace(&race, &car) < 0xd000);   /* about a fifth off, as the player loses */
    race.port_rally_gravel = RALLY_GRAVEL_COMPACT;
    race.surfaces[0].grip = 0x100;
    CHECK_EQ_INT(ai_grip_share(&race, &car), ONE);
}

int main(void)
{
    test_only_the_rivals_lose_it();
    test_a_dry_race_is_untouched();
    test_the_pace_drops_in_bends();
    test_snow_has_its_own_share();
    return TEST_REPORT();
}

/* The pursuit with several police cars (pursuit.h): whom a patrol takes, how fast it goes, and escaping it. */
#include "game/race/ai_lanes.h"
#include "game/race/ai_police.h"
#include "game/race/pursuit.h"
#include "test.h"

#include <string.h>

#define MPS(v) ((v) << 16)

static uint8_t track_data[0x15b0c + 3 * 1024];
static Tri tri;
static RaceState race;
static Car human, rival, cop, second;

/* a head to head on a 30 m/s road, five patrols of which two are here; the human in slot 0, the rival in slot 1 */
static void reset(void)
{
    memset(&race, 0, sizeof race);
    memset(&human, 0, sizeof human);
    memset(&rival, 0, sizeof rival);
    memset(&cop, 0, sizeof cop);
    memset(&second, 0, sizeof second);
    for (size_t i = 0; i < 1024; i++) track_data[0x15b0c + 3 * i + 1] = 30;
    tri.data = track_data, tri.size = sizeof track_data;
    race.tri = &tri, race.cops = 5, race.racers = 2, race.humans = 1, race.laps_setting = 1, race.loop_nodes = 2000;
    race.tick = PURSUIT_QUIET_TICKS;
    race.cars[0] = &human, race.cars[1] = &rival, race.cars[2] = &cop, race.cars[3] = &second;
    human.index = 0, rival.index = 1, cop.index = 2, second.index = 3;
    human.node = rival.node = 110, cop.node = second.node = 100;
    cop.flags_51a = second.flags_51a = 4;
}

static void test_pick(void)
{
    reset();
    CHECK_EQ_INT(pursuit_pick(&race, &cop), -1);           /* nobody speeds */
    human.ai_speed = MPS(32);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), -1);           /* 2 m/s over is let go */
    human.ai_speed = MPS(33);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 0);
    human.node = 126;
    CHECK_EQ_INT(pursuit_pick(&race, &cop), -1);           /* 26 nodes off */
    human.node = 110;
    rival.ai_speed = MPS(42);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 0);            /* 3 + 10 for the human against 12 */
    rival.ai_speed = MPS(44);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 1);            /* 14 against 13: the rival */
    race.pursuit.escapes[0] = 1;
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 0);            /* an escape weighs 3 */
    race.players[0].finish = 100;
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 1);            /* the finished are left alone */
}

static void test_chase_and_escape(void)
{
    reset();
    rival.ai_speed = MPS(40);
    cop.flags_175 = 0x10, cop.flags_176[0] = 2;            /* oncoming and waiting */
    race.tick = PURSUIT_QUIET_TICKS - 1;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 0);
    race.tick = PURSUIT_QUIET_TICKS;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 2);               /* slot 1, plus one */
    CHECK_EQ_INT(cop.flags_175 & 0x14, 4);                 /* chasing, turned the race's way */
    CHECK_EQ_INT(cop.flags_176[0] & 2, 0);
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.target[3], 2);
    rival.node = 179;                                      /* 79 nodes ahead */
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 0);
    CHECK_EQ_INT(cop.flags_175 & 4, 0);
    CHECK_EQ_INT(race.pursuit.escapes[1], 0);              /* the second still follows */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.escapes[1], 1);
}

/* what calls every chase off (ai_release_cops) is no escape */
static void test_released(void)
{
    reset();
    rival.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    ai_release_cops(&race, 1);
    rival.ai_speed = 0;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 0);
    CHECK_EQ_INT(race.pursuit.escapes[1], 0);
}

/* on a circuit the gap goes round the lap's end */
static void test_lap_end(void)
{
    reset();
    race.laps_setting = 2;
    cop.node = 1995, rival.node = 5, rival.ai_speed = MPS(40);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 1);
}

static void test_speed(void)
{
    reset();
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(30) / 100 * 119);   /* cruising */
    cop.flags_175 = 0x10;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), -(MPS(30) / 100 * 119));   /* and as fast coming the other way */
    cop.flags_175 = 0;
    race.pursuit.target[2] = 2;
    rival.ai_speed = MPS(40), rival.node = 110;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(45));               /* near: 10 nodes, half a m/s each */
    rival.node = 120;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(50));               /* far */
    rival.node = 95;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(12));               /* ahead: braking in its way */
}

/* the computer cars' tick asks the police stop: with several police cars the patrol takes the rival */
static void test_from_police_stop(void)
{
    reset();
    rival.ai_speed = MPS(40);
    int32_t wish[3] = { 0, 0, 0 };
    ai_police_stop(&cop, &race, 0, wish);                  /* the patrol's lane across the road, not its car's slot */
    CHECK_EQ_INT(race.pursuit.target[2], 2);
    CHECK_EQ_INT(race.pursuit.target[0], 0);
    ai_police_stop(&cop, &race, 1, wish);                  /* a lane change keeps the chase */
    CHECK_EQ_INT(race.pursuit.target[2], 2);
    CHECK_EQ_INT(cop.flags_175 & 4, 4);
}

int main(void)
{
    test_pick();
    test_chase_and_escape();
    test_released();
    test_lap_end();
    test_speed();
    test_from_police_stop();
    return TEST_REPORT();
}

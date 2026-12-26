/* The pursuit with several police cars (pursuit.h): whom a patrol takes, how fast it goes, and escaping it. */
#include "game/race/ai_drive.h"
#include "game/race/ai_lanes.h"
#include "game/race/ai_manager.h"
#include "game/race/ai_police.h"
#include "game/race/car_collide.h"
#include "game/race/car_held.h"
#include "game/race/car_registry.h"
#include "game/race/pursuit.h"
#include "game/race/race_sound.h"
#include "game/race/roadblock.h"
#include "game/race/spikes.h"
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
    memset(track_data, 0, sizeof track_data);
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
    CHECK_EQ_INT(cop.flags_175 & 0x14, 0x14);              /* chasing, still to turn the race's way */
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

static void road(void);

static void both_chase(void)
{
    cop.flags_174 = second.flags_174 = 8;                  /* the police */
    cop.flags_175 = second.flags_175 = 4;
    race.pursuit.target[2] = race.pursuit.target[3] = 1;
}

/* a patrol that slides or spins gives up its own chase, not the others' */
static void test_slide_is_its_own(void)
{
    road();
    both_chase();
    race.racers = 3;                                       /* in the players' sight, wherever */
    cop.on_ground = 1, cop.steer = 0x210000;               /* past a chasing patrol's slide limit */
    ai_model_tick(&cop, &race);
    CHECK_EQ_INT(cop.flags_175 & 4, 0);
    CHECK_EQ_INT(second.flags_175 & 4, 4);
    road();
    both_chase();
    ai_spun_tick(&cop, &race);
    CHECK_EQ_INT(cop.flags_175 & 4, 0);
    CHECK_EQ_INT(second.flags_175 & 4, 4);
    race.cops = 1;                                         /* the original's one police car: as it was */
    both_chase();
    ai_spun_tick(&cop, &race);
    CHECK_EQ_INT(cop.flags_175 & 4, 0);
}

/* nor does a racer hit into a spin shake the patrols off */
static void test_hit_racer_still_chased(void)
{
    road();
    both_chase();
    human.flags_174 = 4;
    car_push_spin(&human, &race, 0, 0, 0);
    CHECK_EQ_INT(cop.flags_175 & 4, 4);
    CHECK_EQ_INT(second.flags_175 & 4, 4);
    race.cops = 1;
    car_push_spin(&human, &race, 0, 0, 0);
    CHECK_EQ_INT(cop.flags_175 & 4, 0);                    /* the original's one lets go */
}

/* on a circuit the gap goes round the lap's end */
static void test_lap_end(void)
{
    reset();
    race.laps_setting = 2;
    cop.node = 1995, rival.node = 5, rival.ai_speed = MPS(40);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 1);
}

/* a circuit raced over one lap is a ring all the same */
static void test_one_lap_ring(void)
{
    reset();
    race.circuit = 1;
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
    rival.ai_speed = rival.speed = MPS(40), rival.node = 110;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(40) + MPS(2) + MPS(8) / 13 * 10);   /* near: 2 m/s and a share of the rest up to the far speed */
    rival.node = 120;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(50));               /* far */
    rival.node = 95;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(40) / 5 * 4);       /* the one ahead holds it up, at four fifths of its speed */
    rival.speed = rival.ai_speed = MPS(11);
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), -0x9cccd);              /* backing up, 9.8 m/s, to one that all but stopped */
    rival.node = 90;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), -0x9cccd);              /* from further ahead too */
    rival.node = 98;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), 0);                     /* and waiting beside it */
    rival.speed = rival.ai_speed = 0, rival.node = 103;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2) >= MPS(8), 1);           /* from behind it comes up to one that stopped */
    rival.node = 102;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2) < MPS(8), 1);            /* slowing down beside it */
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

static void steps(int n)
{
    while (n-- > 0) pursuit_step(&race);
}

/* slower than 40 km/h within 20 m of its patrol for three seconds: stopped, ticketed, and one patrol stays */
static void test_stop(void)
{
    reset();
    rival.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    pursuit_tick(&race, &second, 3);
    rival.x = MPS(19), rival.speed = MPS(12);
    second.x = MPS(10);                                    /* the nearer one */
    rival.throttle = 1;
    steps(200);
    CHECK_EQ_INT(race.pursuit.tickets[1], 0);              /* too fast */
    rival.speed = MPS(11);
    steps(89);
    CHECK_EQ_INT(race.pursuit.tickets[1], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.tickets[1], 1);
    CHECK_EQ_INT(pursuit_held(&race, 1), 1);
    CHECK_EQ_INT(race.pursuit.target[3], 2);               /* the nearer stays */
    CHECK_EQ_INT(race.pursuit.target[2], 0);
    CHECK_EQ_INT(cop.flags_175 & 4, 0);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), 0);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), -1);
    steps(180);                                            /* six seconds held */
    CHECK_EQ_INT(pursuit_held(&race, 1), 0);
    CHECK_EQ_INT(race.pursuit.target[3], 0);
    CHECK_EQ_INT(second.flags_175 & 4, 0);
    steps(419);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), -1);           /* fourteen more left alone */
    steps(1);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 1);
    CHECK_EQ_INT(race.pursuit.escapes[1], 0);
}

/* off the throttle the player's wait is half; the hold is the original's, and the ticket after the laps' count ends the race */
static void test_arrest(void)
{
    reset();
    race.phase = 1;
    human.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    human.throttle = 0, human.speed = 0;
    steps(44);
    CHECK_EQ_INT(race.pursuit.tickets[0], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.tickets[0], 1);
    CHECK_EQ_INT(human.physics, 1);
    CHECK_EQ_INT(human.unknown_148, 180);
    CHECK_EQ_INT(race.players[0].police_stops[0], 1);
    CHECK_EQ_INT(race_stop_notice_up(&race), 1);
    CHECK_EQ_INT(race.end_request, 0);
    steps(600);
    pursuit_tick(&race, &cop, 2);
    steps(45);
    CHECK_EQ_INT(race.pursuit.tickets[0], 2);              /* one lap: the second is the arrest */
    CHECK_EQ_INT(race.end_request, 4);
    CHECK_EQ_INT(race.end_state, 4);
}

/* an arrested rival stays where it stopped */
static void test_rival_arrested(void)
{
    reset();
    race.pursuit.tickets[1] = 1;
    rival.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    rival.speed = 0;
    steps(90);
    CHECK_EQ_INT(race.pursuit.tickets[1], 2);
    CHECK_EQ_INT(race.end_request, 0);
    steps(2000);
    CHECK_EQ_INT(pursuit_held(&race, 1), 1);
}

/* a patrol on its roof is set back on the road after six seconds */
static void test_rolled(void)
{
    reset();
    for (int i = 0; i < 179; i++) CHECK_EQ_INT(pursuit_rolled(&race, 2), 0);
    CHECK_EQ_INT(pursuit_rolled(&race, 2), 1);
    CHECK_EQ_INT(pursuit_rolled(&race, 2), 0);             /* counts anew */
}

/* a human in a police car (mod.ini police=yes) is left alone by the patrols; the rival is still chased */
static void test_police_car(void)
{
    reset();
    CarPiece p;
    char why[160];
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "cop-car");
    snprintf(p.name, sizeof p.name, "Cop car");
    snprintf(p.stem, sizeof p.stem, "COPCAR");
    p.ai = (CarAiTuning){ CAR_AI_PACE_MIN, CAR_AI_COAST_DEFAULT }, p.dash_model = -1, p.police = 1;
    car_registry_clear();
    const int car = car_registry_add(&p, why, sizeof why);
    CHECK(car >= 0);
    race.entries[0].car = car;
    human.ai_speed = MPS(60);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), -1);
    rival.ai_speed = MPS(40);
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 1);
    race.entries[1].car = car;                 /* the computer's is not the player's: still chased */
    CHECK_EQ_INT(pursuit_pick(&race, &cop), 1);

    /* the one patrol: no chase starts, and the radar's mark is still set */
    for (int police = 1; police >= 0; police--) {
        reset();
        race.cops = 1;
        race.entries[0].car = police ? car : 0;
        human.ai_speed = MPS(60);
        cop.node = 108;
        int32_t wish[3] = { 0, 0, 0 };
        ai_police_stop(&cop, &race, 0, wish);
        CHECK_EQ_INT(race.unknown_4c5cd8, police ? 0 : 1);
        CHECK_EQ_INT(cop.flags_175 & 4, police ? 0 : 4);
        CHECK(human.flags_175 & 8);
    }
    car_registry_clear();
}

/* the sim's own step, thirty a second: the three seconds are three seconds, not three of the computer cars' manager, which runs every fourth */
static void test_stop_in_seconds(void)
{
    reset();
    race.manager_countdown = 1;
    race.unknown_4c5cdc = 0;
    race.track_flags = 0;
    human.ai_speed = MPS(40), human.throttle = 1;
    pursuit_tick(&race, &cop, 2);
    human.speed = 0;
    race.leader = &human;
    race.police_node = INT32_MAX;                          /* the patrols are out already */
    for (int i = 0; i < 89; i++) race_cars_contacts(&race);
    CHECK_EQ_INT(race.pursuit.tickets[0], 0);
    race_cars_contacts(&race);
    CHECK_EQ_INT(race.pursuit.tickets[0], 1);
    CHECK_EQ_INT(pursuit_held(&race, 0), 1);
    for (int i = 0; i < 180; i++) race_cars_contacts(&race);
    CHECK_EQ_INT(pursuit_held(&race, 0), 0);               /* the player drives off when the original's hold ends, and so does the patrol */
}

/* a straight road of two lanes each way for the computer cars' tick, the patrol its only car */
static void road(void)
{
    reset();
    tri.node_count = tri.ring_nodes = 256;
    for (int32_t i = 0; i < 256; i++) {
        uint8_t *const node = track_data + 0x98c + 36 * i;
        const int32_t z = i * MPS(6);
        node[0] = node[1] = 80, node[2] = node[3] = 160;   /* the verges and the barriers, 10 and 20 m out */
        node[4] = 0x22;                                    /* two lanes each way */
        for (int k = 0; k < 4; k++) node[16 + k] = (uint8_t)((uint32_t)z >> (8 * k));
    }
    for (size_t i = 0; i < sizeof race.ai.lane_width / sizeof race.ai.lane_width[0]; i++) race.ai.lane_width[i] = 0x400;
    race.police_node = INT32_MAX, race.leader = &human, race.segments = 64;
    race.car_count = 1, race.by_node[0] = 2;
    cop.flags_174 = 8;                                     /* the police */
}

/* the backing patrol through the computer cars' tick: their floor for a target (a crawl backwards) is not for it */
static void test_backs_up(void)
{
    road();
    human.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    human.ai_speed = human.speed = 0;
    human.node = 90;
    ai_manager_tick(&race);
    CHECK_EQ_INT(cop.ai_target_speed, -0x9cccd);
}

static int32_t race_sound_lights;

static int siren_heard(void)
{
    race_sound_lights = 0;
    for (int i = 0; i < 3; i++) race_sound_others(&race, &race_sound_lights);
    return race.siren_on;
}

/* the siren: a patrol after somebody has it on, one on patrol or with its stop made has not */
static void test_siren(void)
{
    reset();
    race.unknown_4fbab8 = 1;
    for (int i = 0; i < RACE_PLAYERS; i++) race.entries[i].sound_volume = 100;
    human.node = 101;
    CHECK_EQ_INT(siren_heard(), 0);                        /* on patrol */
    human.ai_speed = MPS(40), human.throttle = 1;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 1);
    CHECK_EQ_INT(siren_heard(), 1);
    second.node = 101, cop.node = 98;                      /* one on patrol is nearer: the chaser is heard all the same */
    CHECK_EQ_INT(siren_heard(), 1);
    human.speed = 0;
    steps(90);
    CHECK_EQ_INT(race.pursuit.tickets[0], 1);
    CHECK_EQ_INT(siren_heard(), 0);                        /* stopped: off, as the original's */

    reset();
    race.unknown_4fbab8 = 1;
    race.entries[0].sound_volume = 100;
    rival.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(siren_heard(), 1);                        /* after the rival, near the player */
    rival.node = 179;
    pursuit_tick(&race, &cop, 2);                          /* escaped */
    CHECK_EQ_INT(siren_heard(), 0);

    rival.node = 110;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(siren_heard(), 1);
    ai_release_cops(&race, 0);
    pursuit_tick(&race, &cop, 2);                          /* called off */
    CHECK_EQ_INT(siren_heard(), 0);
}

/* of the patrols ahead of a racer only the nearest holds it up; the rest fall back to it at 12 m/s */
static void test_blocker(void)
{
    reset();
    race.pursuit.target[2] = race.pursuit.target[3] = 1;
    human.speed = human.ai_speed = MPS(50), human.node = 100;
    cop.node = 104, second.node = 108;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(40));
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(12));
    second.node = 102;                                     /* they swap */
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(12));
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(40));
    second.node = 104;                                     /* side by side: one of the two */
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(40));
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(12));
    race.pursuit.target[2] = 2;                            /* the other goes after the rival */
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(40));
}

/* the speed has no step where near becomes far */
static void test_speed_joins(void)
{
    reset();
    race.pursuit.target[2] = 1;
    human.speed = human.ai_speed = MPS(20);
    human.node = 113;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(40));  /* the limit's 30 and 10 */
    human.node = 114;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(40));
    human.node = 100;
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), MPS(22));  /* level: it goes on past */
}

/* which way the chase pulls a patrol in lane `slot`, the racer in lane `racers`, on a road of two lanes each way (2..5, the shoulders 1 and 6): -1, 0, 1 */
static int pull(int32_t slot, int32_t racers)
{
    int32_t wish[3] = { 0, 0, 0 };
    pursuit_lanes(&race, &cop, slot, racers, 1, 6, wish);
    return wish[0] > wish[1] && wish[0] > wish[2] ? -1 : wish[2] > wish[1] && wish[2] > wish[0] ? 1 : 0;
}

static void test_lanes(void)
{
    reset();
    CHECK_EQ_INT(pull(4, 5), 0);                           /* on patrol: nothing */
    race.pursuit.target[2] = 1;
    human.speed = human.ai_speed = MPS(40);
    human.node = 107;                                      /* seven nodes behind: the racer's lane */
    CHECK_EQ_INT(pull(4, 5), 1);
    CHECK_EQ_INT(pull(5, 5), 0);
    CHECK_EQ_INT(pull(5, 3), -1);
    human.node = 106;                                      /* nearer: the lane beside */
    CHECK_EQ_INT(pull(5, 5), -1);                          /* the other side is the shoulder */
    CHECK_EQ_INT(pull(4, 5), 0);
    CHECK_EQ_INT(pull(3, 5), 1);
    CHECK_EQ_INT(pull(2, 2), 1);
    CHECK_EQ_INT(pull(5, 4), 0);                           /* on either side it stays there */
    CHECK_EQ_INT(pull(3, 4), 0);
    human.node = 96;                                       /* ahead: into its lane, to hold it up */
    CHECK_EQ_INT(pull(4, 5), 1);
    CHECK_EQ_INT(pull(5, 5), 0);
    race.pursuit.target[3] = 1, second.node = 98;          /* the one that does not hold it up gets out of its lane */
    CHECK_EQ_INT(pull(5, 5), -1);
    CHECK_EQ_INT(pull(4, 5), 0);
    race.pursuit.target[3] = 0;
    human.node = 110, human.speed = human.ai_speed = -MPS(20);   /* coming at the patrol: out of its way */
    CHECK_EQ_INT(pull(5, 5), -1);
    CHECK_EQ_INT(pull(4, 5), 0);
}

static Car third, fourth;

/* a third and a fourth patrol, in slots 4 and 5 */
static void more_patrols(void)
{
    memset(&third, 0, sizeof third);
    memset(&fourth, 0, sizeof fourth);
    race.cars[4] = &third, race.cars[5] = &fourth;
    third.index = 4, fourth.index = 5;
    third.flags_51a = fourth.flags_51a = 4;
}

/* a patrol chasing a racer at speed calls the free one ahead after ten seconds, then one every twenty */
static void test_reinforcements(void)
{
    reset();
    more_patrols();
    race.car_count = 6;
    human.speed = human.ai_speed = MPS(50);
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 1);
    second.node = 60, third.node = 400, fourth.node = 700;   /* 50 behind the racer, 290 and 590 ahead */
    third.flags_176[0] = 2;                                /* waiting at the road's side */
    steps(299);
    CHECK_EQ_INT(race.pursuit.sent[3] + race.pursuit.sent[4] + race.pursuit.sent[5], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.sent[4], 1);                 /* the nearest of those ahead, not the nearest */
    CHECK_EQ_INT(race.pursuit.sent[3] + race.pursuit.sent[5], 0);
    CHECK_EQ_INT(third.flags_176[0] & 2, 0);               /* it sets off */
    CHECK_EQ_INT(race.pursuit.target[4], 0);
    steps(599);
    CHECK_EQ_INT(race.pursuit.sent[5], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.sent[5], 1);
    steps(600);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);                 /* none is left ahead */
    steps(700);                                            /* and nobody at all */
    CHECK_EQ_INT(race.pursuit.target[2], 1);
}

/* the clock stands still while the racer is not speeding, and starts again when nobody chases it */
static void test_no_reinforcements(void)
{
    reset();
    human.speed = human.ai_speed = MPS(50);
    pursuit_tick(&race, &cop, 2);
    second.node = 400;
    steps(200);
    human.ai_speed = MPS(31);
    steps(1000);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    human.ai_speed = MPS(50);
    race.pursuit.target[2] = 0;
    steps(1);
    race.pursuit.target[2] = 1;
    steps(299);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);
    race.pursuit.sent[3] = 0;
    second.flags_51a = 0;                                  /* a patrol that is out of the race is not called */
    steps(700);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
}

/* the called patrol waits, goes slowly to meet the racer from ahead, is up to speed when it comes, and joins the chase */
static void test_sent_joins(void)
{
    reset();
    human.speed = human.ai_speed = MPS(31);                /* not speeding by enough to be noticed */
    race.pursuit.target[2] = 1, cop.flags_175 = 4;
    race.pursuit.sent[3] = 1;
    second.node = 300;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);                 /* 190 nodes off: no escape */
    CHECK_EQ_INT(race.pursuit.target[3], 0);
    CHECK_EQ_INT(race.pursuit.escapes[0], 0);
    human.speed = human.ai_speed = MPS(50);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), 0);     /* no lanes to come by: it waits for the racer */
    second.node = 230;
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(12));
    second.node = 165;
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(40));
    second.node = 40;                                      /* behind: as fast as a chase far off */
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(60));
    second.node = 300, second.flags_175 = 0x10;            /* coming the other way: at its patrol speed */
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3) < -MPS(30), 1);
    second.flags_175 = 0, second.node = 135;
    human.ai_speed = MPS(31);
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.target[3], 1);               /* called, it needs no speeding to see */
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    CHECK_EQ_INT(second.flags_175 & 4, 4);
}

/* with nobody after the racer, or the racer stopped, the called patrol goes back on patrol */
static void test_sent_called_off(void)
{
    reset();
    human.speed = human.ai_speed = MPS(31);
    race.pursuit.sent[3] = 1, second.node = 300;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    race.pursuit.target[2] = race.pursuit.sent[3] = 1;
    race.pursuit.stopped[0] = 500;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
}

/* the lanes of the node: left of the centre, right of it */
static void lanes(int32_t node, uint8_t left_right)
{
    track_data[0x98c + 36 * node + 4] = left_right;
}

/* called from far ahead, out of every player's sight, the patrol drives towards the racer, and turns the race's way before it comes in sight */
static void test_sent_from_far(void)
{
    road();
    tri.node_count = 1024;
    race.tick = PURSUIT_QUIET_TICKS;
    human.speed = human.ai_speed = MPS(50), human.node = 10;
    race.pursuit.target[2] = 1, cop.flags_175 = 4, cop.node = 5;
    race.pursuit.sent[3] = 1;
    lanes(0, 0x22), lanes(200, 0x22), lanes(120, 0x22), lanes(140, 0x22);
    second.node = 200, second.ai_speed = MPS(30);          /* 190 ahead */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0x10);
    CHECK_EQ_INT(second.ai_speed, 0);                      /* never driven backwards */
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3) < -MPS(30), 1);
    second.ai_speed = -MPS(33);
    second.node = 140;                                     /* still on its way */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0x10);
    CHECK_EQ_INT(second.ai_speed, -MPS(33));
    second.node = 120;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    CHECK_EQ_INT(second.ai_speed, 0);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(12));
    second.node = 140;                                     /* and does not change its mind */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);

    second.node = 200, lanes(200, 0x02);                   /* a road one way only */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    lanes(200, 0x22);
    race.humans = 2, rival.node = 180;                     /* the other player would see it */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    race.humans = 1;                                       /* a computer car does not */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0x10);
}

/* a racer on a two lane road, one patrol after it, one called 160 nodes ahead and another free further on */
static void roadblock_scene(uint32_t seed)
{
    road();
    more_patrols();
    tri.node_count = 1024, race.car_count = 6;
    for (int32_t i = 0; i < 256; i++) lanes(i, 0x11);
    race_random_seed(&race, seed);
    for (int i = 0; i < 16; i++) race_random(&race);       /* as well into a race: the first ones of small seeds are alike */
    third.flags_174 = fourth.flags_174 = 8;
    second.physics = third.physics = fourth.physics = 3;
    human.speed = human.ai_speed = MPS(50), human.node = 10, rival.node = 10;
    race.pursuit.target[2] = 1, cop.flags_175 = 4, cop.node = 5;
    race.pursuit.sent[3] = 1;
    second.node = 170, third.node = 220, fourth.node = 700;
    second.ai_speed = MPS(12), third.ai_speed = -MPS(30), third.flags_175 = 0x10;
}

static int crossed(int32_t slot)
{
    const int32_t angle = pursuit_swing(&race, race.cars[slot]);
    return angle > 0x800000 / 180 * 61 && angle < 0x800000 / 180 * 96;
}

/* the first seed whose draw sets a roadblock up */
static uint32_t blocking_seed(void)
{
    for (uint32_t seed = 1; seed < 100; seed++) {
        roadblock_scene(seed);
        pursuit_tick(&race, &second, 3);
        if (crossed(3)) return seed;
    }
    return 0;
}

/* half of the patrols called ahead stand across the road with another, four nodes on, before the racer comes in sight */
static void test_roadblock(void)
{
    const uint32_t seed = blocking_seed();
    CHECK_EQ_INT(seed != 0, 1);
    CHECK_EQ_INT(crossed(4), 1);                           /* the free one is fetched */
    CHECK_EQ_INT(race.pursuit.sent[4], 1);
    CHECK_EQ_INT(crossed(5), 0);
    CHECK_EQ_INT(third.node - second.node, 4);
    CHECK_EQ_INT(second.ai_target_lateral > 0 && third.ai_target_lateral < 0, 1);   /* a half of the road each */
    CHECK_EQ_INT(second.flags_51a & third.flags_51a & 4, 4);
    CHECK_EQ_INT((second.flags_175 | third.flags_175) & 0x10, 0);
    CHECK_EQ_INT(second.ai_speed | third.ai_speed, 0);
    human.node = 155;                                      /* in sight: they stay */
    steps(100);
    pursuit_tick(&race, &second, 3);
    pursuit_tick(&race, &third, 4);
    CHECK_EQ_INT(crossed(3) && crossed(4), 1);
    CHECK_EQ_INT(race.pursuit.target[3] | race.pursuit.target[4], 0);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), 0);
    human.node = 180;                                      /* past: both turn along the road and chase */
    pursuit_tick(&race, &second, 3);
    pursuit_tick(&race, &third, 4);
    CHECK_EQ_INT(race.pursuit.target[3], 1);
    CHECK_EQ_INT(race.pursuit.target[4], 1);
    steps(30);
    CHECK_EQ_INT(pursuit_swing(&race, &second) | pursuit_swing(&race, &third), 0);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3) > MPS(40), 1);
}

/* the draw is once for each call, and one in two */
static void test_roadblock_draw(void)
{
    int set = 0;
    for (uint32_t seed = 1; seed <= 400; seed++) {
        roadblock_scene(seed);
        for (int i = 0; i < 10; i++) pursuit_tick(&race, &second, 3);
        set += crossed(3);
    }
    CHECK_EQ_INT(set > 150, 1);
    CHECK_EQ_INT(set < 250, 1);
}

/* not on a wide road, not where a player sees it done, not half a minute and more ahead, not with nobody to help */
static void test_no_roadblock(void)
{
    const uint32_t seed = blocking_seed();
    roadblock_scene(seed);
    for (int32_t i = 0; i < 256; i++) lanes(i, 0x22);
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
    for (int32_t i = 0; i < 256; i++) lanes(i, 0x11);      /* where the road narrows it is still to draw */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 1);
    roadblock_scene(seed);
    human.node = 100;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
    roadblock_scene(seed);
    human.speed = human.ai_speed = MPS(31);
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
    roadblock_scene(seed);
    race.humans = 2, rival.node = 225;                     /* the other player is by the one to fetch */
    third.flags_51a = 0, fourth.node = 230;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
}

/* with the chase over, or one of them hit, it goes back on patrol */
static void test_roadblock_ends(void)
{
    blocking_seed();
    race.pursuit.target[2] = 0;
    pursuit_tick(&race, &second, 3);
    pursuit_tick(&race, &third, 4);
    CHECK_EQ_INT(race.pursuit.sent[3] | race.pursuit.sent[4], 0);
    steps(30);
    CHECK_EQ_INT(pursuit_swing(&race, &second) | pursuit_swing(&race, &third), 0);
    blocking_seed();
    second.physics = 4;
    steps(30);
    CHECK_EQ_INT(pursuit_swing(&race, &second), 0);
    CHECK_EQ_INT(crossed(4), 1);
}

/* three cones and three flares lie before the roadblock, on the side of its first car; they outlast it by five to thirty five seconds */
static void test_roadblock_pieces(void)
{
    blocking_seed();
    const Roadblock *const site = &race.pursuit.sites[0];
    CHECK_EQ_INT(site->node, second.node);
    CHECK_EQ_INT(site->standing, 7);
    CHECK_EQ_INT(site->burn >= 150 && site->burn <= 1050, 1);
    const int burn = site->burn;
    int32_t cone[3], flare[3];
    CHECK_EQ_INT(roadblock_piece(&race, site, ROADBLOCK_CONE, 1, cone), 1);
    CHECK_EQ_INT(roadblock_piece(&race, site, ROADBLOCK_FLARE, 1, flare), 1);
    CHECK_EQ_INT(flare[2] < cone[2] && cone[2] < second.z, 1);   /* the road runs along z */
    steps(200);
    CHECK_EQ_INT(site->burn, burn);                        /* lit as long as it stands */
    race.pursuit.sent[3] = race.pursuit.sent[4] = 0;
    steps(burn - 1);
    CHECK_EQ_INT(site->burn, 1);
    steps(1);
    CHECK_EQ_INT(site->burn, 0);
    CHECK_EQ_INT(roadblock_piece(&race, site, ROADBLOCK_CONE, 1, cone), 0);
}

/* the same call with no roadblock: ten seconds before the racer comes one patrol in three leaves a spike strip in its lane */
static void spikes_scene(uint32_t seed)
{
    roadblock_scene(seed);
    race.pursuit.block[3] = 1;                             /* drawn: none */
    human.node = 100;                                      /* 70 nodes at 50 m/s: 8.4 s */
    second.flags_175 = 0;
    second.road_lateral = MPS(2);
}

static void test_spikes_draw(void)
{
    int laid = 0;
    for (uint32_t seed = 1; seed <= 600; seed++) {
        spikes_scene(seed);
        for (int i = 0; i < 10; i++) pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
        if (!race.pursuit.strips[3].laid) continue;
        CHECK_EQ_INT(race.pursuit.strips[3].node, 170);
        CHECK_EQ_INT(race.pursuit.strips[3].lateral, MPS(2));
    }
    CHECK_EQ_INT(laid > 160, 1);
    CHECK_EQ_INT(laid < 240, 1);
}

/* not further off than ten seconds, not by a patrol standing in a roadblock, not by one that comes towards the racer */
static void test_no_spikes(void)
{
    int laid = 0;
    for (uint32_t seed = 1; seed <= 60; seed++) {
        spikes_scene(seed);
        human.node = 80;                                   /* 10.8 s */
        pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
        spikes_scene(seed);
        race.pursuit.block[3] = 2;
        pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
        spikes_scene(seed);
        race.humans = 2, rival.node = 150, second.flags_175 = 0x10;   /* another player by it: it does not face round */
        pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
    }
    CHECK_EQ_INT(laid, 0);
}

/* the steps run the strips: a racer that drives over one has flat tyres */
static void test_spikes_run(void)
{
    spikes_scene(1);
    spikes_lay(&race, 3, MPS(3));
    steps(SPIKES_ARMING);
    rival.flags_51a = 4, rival.speed = MPS(30), rival.node = 170, rival.road_lateral = MPS(2), rival.body_extent_a = 0xe000;
    steps(1);
    CHECK_EQ_INT(spikes_flat(&race, 1), SPIKES_LEFT | SPIKES_RIGHT);
}

/* a car driving over a cone knocks it down; the ones beside it stand */
static void test_roadblock_cones(void)
{
    blocking_seed();
    const Roadblock *const site = &race.pursuit.sites[0];
    human.flags_51a = 4;
    human.node = site->node - ROADBLOCK_CONE_NODES, human.speed = MPS(20);
    human.body_extent_a = 0x8000;
    human.road_lateral = roadblock_lateral(site, 0);
    steps(1);
    CHECK_EQ_INT(site->standing, 6);
    human.road_lateral = -MPS(3);                          /* the open half of the road */
    steps(1);
    CHECK_EQ_INT(site->standing, 6);
}

/* behind the racer the nearest patrol leads beside it, the second takes the other side, the rest hold places further back */
static void test_group(void)
{
    reset();
    more_patrols();
    human.speed = human.ai_speed = MPS(40), human.node = 110;
    cop.node = 107, second.node = 109, third.node = 107, fourth.node = 106;
    for (int i = 2; i < 6; i++) race.pursuit.target[i] = 1;
    second.road_lateral = -MPS(3);                         /* the leader is on the racer's left */
    CHECK_EQ_INT(pull(3, 4), 1);                           /* the second in line goes for its right */
    CHECK_EQ_INT(pull(5, 4), 0);
    CHECK_EQ_INT(pull(5, 5), -1);                          /* no lane there: the one beside, as alone */
    second.road_lateral = MPS(3);
    CHECK_EQ_INT(pull(5, 4), -1);
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2) > MPS(42), 1);     /* three behind: it closes up */
    CHECK_EQ_INT(pursuit_speed(&race, &third, 4), MPS(40));       /* the third's place is three behind: level with it */
    CHECK_EQ_INT(pursuit_speed(&race, &fourth, 5), MPS(38));      /* the fourth's six: too near */
    fourth.node = 100;
    CHECK_EQ_INT(pursuit_speed(&race, &fourth, 5) > MPS(40), 1);
    human.speed = human.ai_speed = MPS(1), fourth.node = 106;     /* the places hold round a slow racer too */
    CHECK_EQ_INT(pursuit_speed(&race, &fourth, 5), 0);
}

/* the chase reaches the lane a patrol steers for: the racer is just ahead in its lane, the patrol goes for the one beside */
static void test_steers_beside(void)
{
    road();
    human.ai_speed = human.speed = MPS(40);
    cop.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    human.node = 103;
    cop.use_matrix = 1;
    cop.road_axes[0] = cop.road_axes[4] = cop.road_axes[8] = 0x10000;
    human.road_lateral = cop.x = 0x60000;                  /* 6 m right of the centre: the right one of the two 4 m lanes */
    ai_manager_tick(&race);
    CHECK_EQ_INT(cop.ai_target_lateral, 0x20000);          /* the middle of the other */
}

/* the speed the patrol gains in one go of the driver */
static int32_t gain(void)
{
    cop.ai_speed = MPS(30), cop.ai_target_speed = MPS(70);
    cop.ai_countdown = 0, cop.on_ground = 1;
    ai_drive(&cop, &race, 0);
    return cop.ai_speed - MPS(30);
}

/* a patrol after a racer that got away from it picks up speed twice as fast as its car's table says */
static void test_picks_up_speed(void)
{
    road();
    race.tick = 3000;
    for (int i = 0; i < 100; i++) cop.ai_speed_table[i] = 0x4000;
    cop.use_matrix = 1;
    cop.road_axes[0] = cop.road_axes[4] = cop.road_axes[8] = 0x10000;
    human.ai_speed = human.speed = MPS(60), human.node = 140;
    const int32_t patrol = gain();
    CHECK_EQ_INT(patrol > 0, 1);
    race.pursuit.target[2] = 1;
    CHECK_EQ_INT(gain(), 2 * patrol);
    human.node = 95;                                       /* ahead of it there is nothing to make up */
    CHECK_EQ_INT(gain(), patrol);
    human.node = 140;
    race.pursuit.target[2] = 0, race.pursuit.sent[2] = 1;  /* called and behind, the same */
    CHECK_EQ_INT(gain(), 2 * patrol);
    race.cops = 1;                                         /* the original's police car */
    CHECK_EQ_INT(gain(), patrol);
}

/* on the road the turn starts from the way the patrol was facing and goes round to the road's */
static void test_turn_seen(void)
{
    road();
    cop.on_ground = 1, cop.progress = 1000;
    cop.road_axes[0] = cop.road_axes[4] = cop.road_axes[8] = 0x10000;
    race.pursuit.target[2] = 1, race.pursuit.swing[2] = 46;
    steps(1);                                              /* the first of the turn */
    ai_model_tick(&cop, &race);
    CHECK_EQ_INT(cop.matrix[8] < -0xf800, 1);              /* backwards, no jump */
    int32_t last = cop.matrix[8], smooth = 1;
    for (int i = 0; i < 45; i++) {
        steps(1);
        ai_model_tick(&cop, &race);
        if (cop.matrix[8] < last - 0x100 || cop.matrix[8] - last > 0x2000) smooth = 0;
        last = cop.matrix[8];
    }
    CHECK_EQ_INT(smooth, 1);
    CHECK_EQ_INT(last > 0xf800, 1);                        /* along the road */
}

/* a patrol coming the other way slows down, waits for a clear stretch and turns round */
static void test_turns_round(void)
{
    reset();
    race.car_count = 4;
    cop.flags_175 = 0x10, cop.ai_speed = -MPS(30);
    human.flags_51a = rival.flags_51a = 4;
    human.ai_speed = human.speed = MPS(40), human.node = 90;
    second.node = 500, rival.node = 600;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 1);
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), 0);        /* braking */
    CHECK_EQ_INT(pursuit_chased(&race, &cop) == NULL, 1);
    human.node = 120;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0x10);              /* too fast to turn */
    cop.ai_speed = -MPS(1);
    rival.node = 97;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0x10);              /* the rival is about to pass */
    rival.node = 110;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x14, 4);
    CHECK_EQ_INT(pursuit_swing(&race, &cop), 0x800000);    /* it faces the way it came */
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), 0);        /* and stands until it has turned */
    steps(22);
    CHECK_EQ_INT(pursuit_swing(&race, &cop) > 0 && pursuit_swing(&race, &cop) < 0x800000, 1);
    steps(23);
    CHECK_EQ_INT(pursuit_swing(&race, &cop), 0);           /* a second and a half */
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2) > MPS(40), 1);
    CHECK_EQ_INT(pursuit_chased(&race, &cop) == &human, 1);
}

/* a car that stays by it does not hold the turn up for ever: four seconds */
static void test_turn_waits_no_longer(void)
{
    reset();
    cop.flags_175 = 0x10;
    human.flags_51a = 4;
    human.ai_speed = human.speed = MPS(40), human.node = 102;
    for (int i = 0; i < 30; i++) pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0x10);
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0);
}

/* let go before it turned, it drives on the way it came */
static void test_turn_called_off(void)
{
    reset();
    cop.flags_175 = 0x10, cop.ai_speed = -MPS(30);
    human.ai_speed = human.speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    ai_release_cops(&race, 0);
    pursuit_tick(&race, &cop, 2);
    human.ai_speed = 0;
    CHECK_EQ_INT(race.pursuit.target[2], 0);
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), -(MPS(30) / 100 * 119));
}

int main(void)
{
    test_pick();
    test_police_car();
    test_chase_and_escape();
    test_released();
    test_slide_is_its_own();
    test_hit_racer_still_chased();
    test_lap_end();
    test_one_lap_ring();
    test_speed();
    test_from_police_stop();
    test_stop();
    test_arrest();
    test_rival_arrested();
    test_rolled();
    test_stop_in_seconds();
    test_siren();
    test_backs_up();
    test_blocker();
    test_speed_joins();
    test_lanes();
    test_reinforcements();
    test_no_reinforcements();
    test_sent_joins();
    test_sent_called_off();
    test_sent_from_far();
    test_roadblock();
    test_roadblock_draw();
    test_no_roadblock();
    test_roadblock_ends();
    test_roadblock_pieces();
    test_roadblock_cones();
    test_spikes_draw();
    test_no_spikes();
    test_spikes_run();
    test_group();
    test_steers_beside();
    test_picks_up_speed();
    test_turn_seen();
    test_turns_round();
    test_turn_waits_no_longer();
    test_turn_called_off();
    return TEST_REPORT();
}

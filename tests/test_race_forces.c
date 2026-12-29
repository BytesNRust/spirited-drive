/* The force-feedback jolts (race_forces.h race_jolt) against the start clock: the exe's timer (004bb8e0) runs in every
 * race, cheat or not, so a jolt more than the 25-tick window after the last goes through without the NITRO cheat. */
#include "game/race/race_forces.h"
#include "game/race/start_keys.h"
#include "test.h"

#include <string.h>

enum { GAP = 0x19, HIT = 0x1000, RACE_TICKS = 120, JOLT_TICK = 60 };

static int tones, last_strength, last_from, last_time;

static void tone(void *user, int32_t strength, int32_t from, int32_t time)
{
    (void)user;
    tones++, last_strength = strength, last_from = from, last_time = time;
}

static RaceSounds sounds_with_tone(void)
{
    RaceSounds s;
    memset(&s, 0, sizeof s);
    s.tone = tone;
    return s;
}

/* the window: a jolt at a clock within the gap of the last one is dropped, one past it goes through */
static void test_a_jolt_past_the_window_goes_through(void)
{
    RaceForces f = { 0 };
    const RaceSounds s = sounds_with_tone();
    tones = 0;
    race_jolt(&f, 26, 0, 0, 0, HIT, &s);
    CHECK_EQ_INT(tones, 1);
    race_jolt(&f, 26 + GAP - 1, 0, 0, 0, HIT, &s);   /* inside the window: dropped */
    CHECK_EQ_INT(tones, 1);
    race_jolt(&f, 26 + GAP + 1, 0, 0, 0, HIT, &s);   /* past it: through */
    CHECK_EQ_INT(tones, 2);
}

/* The port's clock is the start clock fed each step (start_keys.h start_clock_fill) with no cheat on: a hit in a
 * race goes through. The clock held at 0 (the port before the fix) dropped every jolt. */
static void test_jolts_go_through_without_the_cheat(void)
{
    RaceState race;
    memset(&race, 0, sizeof race);
    race.start_input = 0;   /* no NITRO cheat */
    RaceForces f = { 0 };
    const RaceSounds s = sounds_with_tone();
    tones = 0;
    for (int32_t ticks = 0; ticks < RACE_TICKS * 2; ticks += 2) {   /* the input clock: two per step */
        start_clock_fill(&race.start_clock, ticks);
        if (ticks == JOLT_TICK * 2) race_jolt(&f, race.start_clock, 0, 0, 0, HIT, &s);
    }
    CHECK_EQ_INT(tones, 1);
    CHECK_EQ_INT(race.start_clock, (RACE_TICKS * 2) - 2);
}

static void test_a_clock_held_at_zero_drops_the_jolt(void)
{
    RaceForces f = { 0 };
    const RaceSounds s = sounds_with_tone();
    tones = 0;
    race_jolt(&f, 0, 0, 0, 0, HIT, &s);
    CHECK_EQ_INT(tones, 0);
}

/* port (replay_no_ffb): the stick stays still in a replay with the flag on, and only then */
static void test_a_replay_is_silent_only_with_the_flag(void)
{
    RaceState race;
    memset(&race, 0, sizeof race);
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 0);   /* a live race shakes */
    CHECK_EQ_INT(race_forces_replay_silent(&race, 0), 0);
    race.replay = 1;
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 1);
    CHECK_EQ_INT(race_forces_replay_silent(&race, 0), 0);   /* the exe's: a replay shakes as well */
    CHECK_EQ_INT(race_forces_replay_silent(NULL, 1), 0);
}

/* the replay played from the race's menu (Replay, with the race still open) is no file's replay: race->replay stays 0 and the phase leaves racing. Rewinding, going to an end or stopping puts the cut word (512f78) back to -2, and it stays there as the replay plays on, so the phase says it */
static void test_the_replay_of_the_menu_is_silent(void)
{
    enum { RACING = 1, SEEKING = 2, CATCHING_UP = 3, STOPPED = 4 };
    RaceState race;
    memset(&race, 0, sizeof race);
    race.unknown_4fbb0c = 1;      /* the race records */
    race.unknown_512f78 = -2;     /* recording, no replay playing */
    race.phase = RACING;
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 0);
    race.phase = SEEKING;
    race.unknown_512f78 = -1;     /* the last minutes play */
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 1);
    CHECK_EQ_INT(race_forces_replay_silent(&race, 0), 0);   /* the flag decides, as for a file's replay */
    race.unknown_512f78 = 2;      /* a cut of the director */
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 1);
    race.unknown_512f78 = -2;     /* rewound, then played on: no cut word any more */
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 1);
    race.phase = CATCHING_UP;     /* a jump being simulated, its bumps with it */
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 1);
    race.phase = STOPPED;
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 1);
    race.phase = RACING;          /* back to the race: the stick shakes again */
    CHECK_EQ_INT(race_forces_replay_silent(&race, 1), 0);
}

static void test_the_replay_clears_once_as_it_begins(void)
{
    int was = 0;
    CHECK_EQ_INT(race_forces_edge(&was, 0), 0);
    CHECK_EQ_INT(race_forces_edge(&was, 1), 1);   /* the replay begins */
    CHECK_EQ_INT(race_forces_edge(&was, 1), 0);   /* and not again while it runs */
    CHECK_EQ_INT(race_forces_edge(&was, 0), 0);
    CHECK_EQ_INT(race_forces_edge(&was, 1), 1);   /* a second replay clears again */
}

/* a wall hit is felt by its size: a harder hit is a stronger and longer push, from the side of the wall, and a graze under the
 * noted size is not a push of its own (the scrape tone covers it) */
static void test_a_wall_hit_is_felt_by_its_size(void)
{
    RaceState race;
    memset(&race, 0, sizeof race);
    race.sounds = sounds_with_tone();
    race.effects = 1;
    tones = 0;
    race_wall_jolt(&race, 0x40000, 0x40000, 1);   /* a graze */
    CHECK_EQ_INT(tones, 0);
    race_wall_jolt(&race, 0x80000, 0x80000, 1);   /* a light hit on the right wall */
    CHECK_EQ_INT(tones, 1);
    CHECK_EQ_INT(last_strength, 0x50);
    CHECK_EQ_INT(last_from, 0x5a);
    const int light_time = last_time;
    race_wall_jolt(&race, 0x200000, 0x200000, 0);   /* a hard one on the left wall */
    CHECK_EQ_INT(tones, 2);
    CHECK_EQ_INT(last_strength, 0x64);
    CHECK_EQ_INT(last_from, 0x10e);
    CHECK(last_time > light_time);
    race.effects = 0;   /* no effects: nothing is sent */
    race_wall_jolt(&race, 0x200000, 0x200000, 0);
    CHECK_EQ_INT(tones, 2);
}

static int buffets, on_wheel, knocks, knock_strength, knock_ms;
static void knock(void *user, int32_t strength, int32_t ms) { (void)user; knocks++, knock_strength = strength, knock_ms = ms; }
static void buffeting(void *user, int32_t level) { (void)user, (void)level, buffets++; }
static int32_t wheel(void *user) { (void)user; return on_wheel; }

/* a crash's buffeting never ends by itself: a wheel gets one jolt instead, and one a bounce; a stick or a pad keeps the original's buffeting */
static void test_a_wheel_is_jolted_in_a_crash_and_never_buffeted(void)
{
    RaceState race;
    memset(&race, 0, sizeof race);
    race.effects = 1;
    race.sounds = sounds_with_tone();
    race.sounds.buffeting = buffeting;
    race.sounds.wheel = wheel;
    tones = buffets = 0, on_wheel = 1;
    race_buffet(&race, 1);
    CHECK_EQ_INT(buffets, 0);
    CHECK_EQ_INT(tones, 1);
    CHECK_EQ_INT(race.force_off, 1);   /* the slip and the torque still stay out of the crash */
    race_bounce_jolt(&race);
    CHECK_EQ_INT(tones, 2);
    race_buffet(&race, 0);
    race.effects = 0;
    race_bounce_jolt(&race);
    CHECK_EQ_INT(tones, 2);
    race.effects = 1;
    tones = buffets = 0, on_wheel = 0;
    race_buffet(&race, 1);
    race_bounce_jolt(&race);
    CHECK_EQ_INT(buffets, 1);
    CHECK_EQ_INT(tones, 0);
}

/* a wheel: a wall hit or a landing is a push and a short back-and-forth shake, by the car's whole speed; a stick or a pad keeps the push alone, and no landing */
static void test_a_wheel_is_knocked_by_the_whole_speed(void)
{
    enum { TOUCH = 0x30000, SLOW = 0x80000, FAST = 0x280000, SHAKE_MS = 300 };
    RaceState race;
    memset(&race, 0, sizeof race);
    race.effects = 1;
    race.sounds = sounds_with_tone();
    race.sounds.wheel = wheel;
    race.sounds.knock = knock;
    tones = knocks = 0, on_wheel = 1;
    race_wall_jolt(&race, 0x10000, FAST, 1);   /* sliding along the wall: no hit */
    CHECK_EQ_INT(tones + knocks, 0);
    race_wall_jolt(&race, TOUCH, SLOW, 1);
    CHECK_EQ_INT(tones, 1);
    CHECK_EQ_INT(knocks, 1);
    CHECK_EQ_INT(knock_strength, 0x50);
    CHECK_EQ_INT(knock_ms, SHAKE_MS);
    race_wall_jolt(&race, TOUCH, FAST, 0);   /* the same angle at speed: the strongest */
    CHECK_EQ_INT(knock_strength, 0x64);
    CHECK_EQ_INT(last_strength, 0x64);
    CHECK_EQ_INT(last_from, 0x10e);
    race_landing_jolt(&race, FAST);
    CHECK_EQ_INT(tones, 3);
    CHECK_EQ_INT(knocks, 3);
    race_bounce_jolt(&race);   /* a blow of a tumbling car */
    CHECK_EQ_INT(knocks, 4);
    race.effects = 0;
    race_landing_jolt(&race, FAST);
    CHECK_EQ_INT(knocks, 4);
    race.effects = 1, on_wheel = 0;
    tones = knocks = 0;
    race_wall_jolt(&race, TOUCH, FAST, 1);
    race_landing_jolt(&race, FAST);
    CHECK_EQ_INT(tones + knocks, 0);
}

int main(void)
{
    test_a_wheel_is_knocked_by_the_whole_speed();
    test_a_wheel_is_jolted_in_a_crash_and_never_buffeted();
    test_a_wall_hit_is_felt_by_its_size();
    test_a_jolt_past_the_window_goes_through();
    test_jolts_go_through_without_the_cheat();
    test_a_clock_held_at_zero_drops_the_jolt();
    test_a_replay_is_silent_only_with_the_flag();
    test_the_replay_of_the_menu_is_silent();
    test_the_replay_clears_once_as_it_begins();
    return TEST_REPORT();
}

/* The force-feedback stick's effects (race_forces.h). */
#include "game/race/race_forces.h"

#include "game/race/race_camera.h"

enum { JOLT_GAP = 0x19, FROM_SIDE = 0x2d, FROM_FRONT = 0x13b, BY_IMPULSE = 5, BUFFETING = 0x50 };

/* the impulses each step stays below, and its strength and time */
static const int32_t BELOW[BY_IMPULSE - 1] = { 0x2000, 0x5000, 0x10000, 0x100000 };
static const int32_t STRENGTH[BY_IMPULSE] = { 0x50, 0x55, 0x5a, 0x5f, 0x64 };
static const int32_t TIME[BY_IMPULSE] = { 100, 0x96, 200, 0xf0, 0x118 };

/* 0043cc84 */
void race_jolt(RaceForces *f, int32_t clock, int32_t viewed, int32_t player_a, int32_t x, int32_t impulse,
               const RaceSounds *sounds)
{
    if (clock >= f->jolt_at && (int32_t)((uint32_t)f->jolt_at + JOLT_GAP) > clock) return;
    f->jolt_at = clock;
    int step = 0;
    while (step < BY_IMPULSE - 1 && impulse >= BELOW[step]) step++;
    const int32_t from = x > 0 && player_a != viewed ? FROM_SIDE : FROM_FRONT;
    sounds->tone(sounds->user, STRENGTH[step], from, TIME[step]);
}

/* port (wall_hit_ffb) */
void race_wall_jolt(const RaceState *race, int32_t hit, int right)
{
    enum { WALL_HARD = 0x60000, WALL_HEAVY = 0x100000, WALL_CRASH = 0x180000, FROM_RIGHT = 0x5a, FROM_LEFT = 0x10e };
    if (race->effects == 0 || race->sounds.tone == NULL || hit <= WALL_HARD) return;
    const int step = hit < WALL_HEAVY ? 0 : hit < WALL_CRASH ? 1 : 2;
    static const int32_t WALL_STRENGTH[3] = { 0x50, 0x5a, 0x64 }, WALL_TIME[3] = { 150, 200, 280 };
    race->sounds.tone(race->sounds.user, WALL_STRENGTH[step], right ? FROM_RIGHT : FROM_LEFT, WALL_TIME[step]);
}

/* port (wheel_forces) */
void race_bounce_jolt(const RaceState *race)
{
    enum { BOUNCE_MS = 150 };
    if (race->effects == 0 || race->sounds.tone == NULL || race->sounds.wheel == NULL || race->sounds.wheel(race->sounds.user) == 0) return;
    race->sounds.tone(race->sounds.user, BUFFETING, FROM_FRONT, BOUNCE_MS);
}

/* 0043d120 */
void race_buffet(RaceState *race, int32_t on)
{
    if (race->force_off != 0 && on == 0) race_forces_clear(race);
    if (race->force_off == 0 && on != 0) {
        race_forces_clear(race);
        race->force_off = 1;
        if (race->sounds.wheel != NULL && race->sounds.wheel(race->sounds.user) != 0) race_bounce_jolt(race);   /* port: a jolt, not a shake without end */
        else if (race->sounds.buffeting != NULL) race->sounds.buffeting(race->sounds.user, BUFFETING);
    }
}

/* port (replay_no_ffb) */
int race_forces_replay_silent(const RaceState *race, int replay_no_ffb)
{
    enum { NO_CUT = -2 };   /* 00512f78 while no replay of the race plays (race_replay_seek.c) */
    if (replay_no_ffb == 0 || race == NULL) return 0;
    /* a replay file (race->replay), or the replay of the race's own menu: the race records and a cut plays */
    return race->replay != 0 || (race->unknown_4fbb0c != 0 && race->unknown_512f78 > NO_CUT);
}

/* port (replay_no_ffb) */
int race_forces_edge(int *was, int now)
{
    const int rose = now != 0 && *was == 0;
    *was = now != 0;
    return rose;
}

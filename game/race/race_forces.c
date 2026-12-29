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

static int on_wheel(const RaceState *race) { return race->sounds.wheel != NULL && race->sounds.wheel(race->sounds.user) != 0; }

/* a wheel's knock and push share three sizes of hit */
enum { KNOCK_MS = 300, WALL_HEAVY = 0x100000, WALL_CRASH = 0x180000, WHEEL_HEAVY = 0x100000, WHEEL_CRASH = 0x200000 };
static const int32_t WALL_STRENGTH[3] = { 0x50, 0x5a, 0x64 }, WALL_TIME[3] = { 150, 200, 280 };

static void knock(const RaceState *race, int step)
{
    if (race->sounds.knock != NULL) race->sounds.knock(race->sounds.user, WALL_STRENGTH[step], KNOCK_MS);
}

static void push_and_knock(const RaceState *race, int step, int32_t from)
{
    if (race->sounds.tone != NULL) race->sounds.tone(race->sounds.user, WALL_STRENGTH[step], from, WALL_TIME[step]);
    knock(race, step);
}

/* port (wall_hit_ffb) */
void race_wall_jolt(const RaceState *race, int32_t hit, int32_t speed, int right)
{
    enum { WALL_TOUCH = 0x20000, WALL_HARD = 0x60000, FROM_RIGHT = 0x5a, FROM_LEFT = 0x10e };
    const int wheel = on_wheel(race);
    if (race->effects == 0 || hit <= (wheel ? WALL_TOUCH : WALL_HARD)) return;
    const int32_t size = wheel ? speed : hit;
    const int step = size < (wheel ? WHEEL_HEAVY : WALL_HEAVY) ? 0 : size < (wheel ? WHEEL_CRASH : WALL_CRASH) ? 1 : 2;
    if (wheel) {
        push_and_knock(race, step, right ? FROM_RIGHT : FROM_LEFT);
    } else if (race->sounds.tone != NULL) {
        race->sounds.tone(race->sounds.user, WALL_STRENGTH[step], right ? FROM_RIGHT : FROM_LEFT, WALL_TIME[step]);
    }
}

void race_landing_jolt(const RaceState *race, int32_t speed)
{
    if (race->effects == 0 || !on_wheel(race)) return;
    push_and_knock(race, speed < WHEEL_HEAVY ? 0 : speed < WHEEL_CRASH ? 1 : 2, FROM_FRONT);
}

/* port (wheel_forces) */
void race_bounce_jolt(const RaceState *race)
{
    enum { BOUNCE_MS = 150 };
    if (race->effects == 0 || !on_wheel(race)) return;
    if (race->sounds.tone != NULL) race->sounds.tone(race->sounds.user, BUFFETING, FROM_FRONT, BOUNCE_MS);
    knock(race, 2);
}

/* port: the length of the car's speed over the ground, near enough for a force's three sizes */
int32_t race_impact_speed(const Car *car)
{
    const int32_t x = car->velocity_x < 0 ? -car->velocity_x : car->velocity_x;
    const int32_t z = car->velocity_z < 0 ? -car->velocity_z : car->velocity_z;
    return x > z ? x + z / 2 : z + x / 2;
}

/* 0043d120 */
void race_buffet(RaceState *race, int32_t on)
{
    if (race->force_off != 0 && on == 0) race_forces_clear(race);
    if (race->force_off == 0 && on != 0) {
        race_forces_clear(race);
        race->force_off = 1;
        if (on_wheel(race)) race_bounce_jolt(race);   /* port: a jolt, not a shake without end */
        else if (race->sounds.buffeting != NULL) race->sounds.buffeting(race->sounds.user, BUFFETING);
    }
}

/* port (replay_no_ffb) */
int race_forces_replay_silent(const RaceState *race, int replay_no_ffb)
{
    enum { RACING = 1 };   /* 004c5390: above it the replay of the race's own menu is up */
    if (replay_no_ffb == 0 || race == NULL) return 0;
    /* a replay file (race->replay), or the replay of the race's own menu. Not its cut word (512f78): rewinding, an end button or stop put it back to none, and it stays so as the replay plays on */
    return race->replay != 0 || race->phase > RACING;
}

/* port (replay_no_ffb) */
int race_forces_edge(int *was, int now)
{
    const int rose = now != 0 && *was == 0;
    *was = now != 0;
    return rose;
}

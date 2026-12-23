/* The force-feedback stick's effects as the race asks for them (0043cc84,
 * 0043d120): which jolt a hit gives, and the buffeting on and off. The
 * stick itself is the platform's (IFORCE.DLL in the exe), behind RaceSounds'
 * ops. */
#ifndef TNFS_RACE_FORCES_H
#define TNFS_RACE_FORCES_H

#include "game/race/race_state.h"

typedef struct RaceForces {
    int32_t jolt_at;  /* 004bb8f4: the clock (004bb8e0) of the last jolt */
} RaceForces;

/* 0043cc84 (watcall eax car a, edx car b, then x, y, z, the impulse on the
 * stack; ret 0x10): a car-to-car hit felt by the followed car. None within
 * 0x19 ticks of the last (unless the clock went back, which starts again
 * from it); else _Jolt (sounds' tone) with the strength and the time by the
 * impulse (below 0x2000 0x50 / 100, 0x5000 0x55 / 150, 0x10000 0x5a / 200,
 * 0x100000 0x5f / 240, else 0x64 / 280), from 0x2d when x is above 0 and car
 * a's player (+0x47d) is not the followed one (004fbb04), else from 0x13b. */
void race_jolt(RaceForces *f, int32_t clock, int32_t viewed, int32_t player_a, int32_t x, int32_t impulse,
               const RaceSounds *sounds);

/* port (wall_hit_ffb): a hit against the track's wall, `hit` the car's speed into it and `speed` its whole speed (16.16 m/s), `right` its side.
 * A stick or a pad: none below a `hit` of 0x60000 (a graze: the scrape tone covers it), else a push by its size, as a car-to-car hit's (strength
 * 0x50 / 0x5a / 0x64, time 150 / 200 / 280 ms), from the wall's side. A wheel: none below a `hit` of 0x20000 (sliding along the wall), else that
 * push and a knock (sounds.knock) by `speed`. Nothing when the race has no effects. */
void race_wall_jolt(const RaceState *race, int32_t hit, int32_t speed, int right);

/* port (wheel_forces): a wheel's push from the front and a knock as a car lands from a jump, by its speed. Nothing on a stick or a pad. */
void race_landing_jolt(const RaceState *race, int32_t speed);

/* port: the car's speed over the ground (16.16 m/s, near enough): what sizes a knock */
int32_t race_impact_speed(const Car *car);

/* 0043d120 (watcall eax on; all registers kept): the buffeting. Off (on 0)
 * while 004fcdd4 (force_off) is set: 0043cbf4 (race_forces_clear). On while
 * it is not: 0043cbf4, 004fcdd4 = 1 and _Buffeting (sounds.buffeting) 0x50.
 * The race's buffet op is it with 1, force_release with 0. */
void race_buffet(RaceState *race, int32_t on);

/* port (wheel_forces): a wheel has no buffeting in a crash (an endless shake until the car is back on the road): race_buffet gives it one jolt, and this one (with a knock) for each
 * blow the tumbling car takes. Nothing on a stick or a pad, or when the race has no effects. */
void race_bounce_jolt(const RaceState *race);

/* port (replay_no_ffb): 1 when the stick stays still: the flag is on and a replay plays: a replay file (race->replay) or the replay of the race's own menu (the race records, unknown_512f78 above -2). The exe shakes it in a replay as in a race. */
int race_forces_replay_silent(const RaceState *race, int replay_no_ffb);
/* port (replay_no_ffb): the rising edge of `now` against `*was` (which it updates): 1 the moment the replay begins to be silent, so the effects already running are cleared once. */
int race_forces_edge(int *was, int now);

/* port (wheel_forces): the torque and the centring last sent are forgotten: the next race_send_force sends both again (after a clear stopped the device's effects; a device that became a wheel in the race gets them at the next change) */
void race_forces_resend(RaceState *race);

#endif

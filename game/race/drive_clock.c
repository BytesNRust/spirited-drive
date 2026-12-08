/* port: the race's steps by real time (drive_clock.h) */
#include "game/race/drive_clock.h"

#include <stdlib.h>

#include "game/race/race_timer.h"

enum { FIRST_TICKS = 3, STEPS_A_ROUND = 3, MS_PER_SECOND = 1000 };

DriveClock drive_clock_of_level(int32_t level)
{
    RaceTimerLevel l = { 0 };
    race_timer_level(&l, DRIVE_CLOCK_LEVEL);
    race_timer_level(&l, level);   /* an unknown level leaves level 1's */
    return (DriveClock){ l.unknown_4fcd88, l.unknown_4fcd8c };
}

int32_t drive_clock_round_ticks(const DriveClock *c) { return 2 * c->short_ticks + c->long_ticks; }

int32_t drive_clock_steps(const DriveClock *c, uint32_t ms)
{
    const int64_t base = (int64_t)ms * DRIVE_CLOCK_BASE_HZ / MS_PER_SECOND;
    if (base < FIRST_TICKS) return 0;
    const int64_t after = base - FIRST_TICKS, rest = after % drive_clock_round_ticks(c);
    int64_t steps = 1 + STEPS_A_ROUND * (after / drive_clock_round_ticks(c));
    if (rest >= c->short_ticks) steps++;
    if (rest >= 2 * c->short_ticks) steps++;
    return (int32_t)steps;
}

uint32_t drive_clock_ms_of(const DriveClock *c, int32_t steps)
{
    if (steps <= 0) return 0;
    const int64_t k = steps - 1;
    const int64_t base = FIRST_TICKS + k / STEPS_A_ROUND * drive_clock_round_ticks(c) + k % STEPS_A_ROUND * c->short_ticks;
    return (uint32_t)((base * MS_PER_SECOND + DRIVE_CLOCK_BASE_HZ - 1) / DRIVE_CLOCK_BASE_HZ);
}

uint32_t drive_clock_rate_of(const char *v, int network, int loopback)
{
    const long n = v != NULL ? strtol(v, NULL, 10) : 1;
    return (!network || loopback) && n >= 2 && n <= 8 ? (uint32_t)n : 1u;
}

uint32_t drive_clock_catch_up_base(const DriveClock *c, uint32_t base_ms, uint32_t now, uint32_t rate, int32_t done, int32_t most)
{
    if (drive_clock_steps(c, (now - base_ms) * rate) - done <= most) return base_ms;
    return now - (drive_clock_ms_of(c, done + most) + rate - 1) / rate;   /* rounded up: the race's ms reach the step's first one */
}

DriveClockDue drive_clock_due(const DriveClock *c, uint32_t base_ms, uint32_t now, uint32_t rate, int32_t done, int32_t most)
{
    const uint32_t base = most >= 0 ? drive_clock_catch_up_base(c, base_ms, now, rate, done, most) : base_ms;
    return (DriveClockDue){ base, drive_clock_steps(c, (now - base) * rate) };
}

uint32_t drive_test_stall_ms(const char *ms, const char *at, int loopback, int32_t tick, int *stalled)
{
    if (!loopback || *stalled || ms == NULL || at == NULL) return 0;
    const long n = strtol(ms, NULL, 10), from = strtol(at, NULL, 10);
    if (n < 1 || n > 60000 || from < 0 || tick < from) return 0;
    *stalled = 1;
    return (uint32_t)n;
}

uint32_t drive_clock_anchor_ms(const DriveClock *c, uint32_t base_ms, uint32_t rate, int32_t timer, uint32_t now)
{
    if (timer <= 0 || rate == 0) return now;
    const uint32_t due = base_ms + (drive_clock_ms_of(c, timer) + rate - 1) / rate;
    const uint32_t step = (drive_clock_ms_of(c, timer + 1) - drive_clock_ms_of(c, timer)) / rate;
    return (int32_t)(now - due) >= 0 && now - due < step ? due : now;
}

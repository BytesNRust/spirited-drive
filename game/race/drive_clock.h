/* port: the race's steps by real time as the original's timer gives them. 0043b9e8 runs at a 90 Hz base and wakes
 * the race (0043b970) when its countdown 004fcd78 runs out: 3 ticks first (0043ba6c), then 004fcd8c, 004fcd8c and
 * 004fcd88 in turn (the counter 004fcd7c), the two by the level 004fbabc (0043bb44): 1 in a race (3, 3: 30 steps a
 * second), 3 with the Turbo cheat (004275f8 on 004fb7d8 bit 3: 3, 2). */
#ifndef TNFS_DRIVE_CLOCK_H
#define TNFS_DRIVE_CLOCK_H

#include <stdint.h>

enum { DRIVE_CLOCK_BASE_HZ = 90, DRIVE_CLOCK_LEVEL = 1, DRIVE_CLOCK_TURBO_LEVEL = 3 };

typedef struct {
    int32_t long_ticks;     /* 004fcd88 */
    int32_t short_ticks;    /* 004fcd8c */
} DriveClock;

DriveClock drive_clock_of_level(int32_t level);
/* the steps due `ms` after the start */
int32_t drive_clock_steps(const DriveClock *c, uint32_t ms);
/* a round's base ticks (three steps): 9 on level 1, 7 on Turbo's */
int32_t drive_clock_round_ticks(const DriveClock *c);
/* the first ms at which `steps` are due */
uint32_t drive_clock_ms_of(const DriveClock *c, int32_t steps);
/* port (test harness): how many times faster than real time the race's clock runs, from TNFS_CLOCK_RATE's value `v` (2..8; anything else,
 * or unset, 1). The same steps, more of them a frame, as on a slow machine. A network race is always 1, unless `loopback` (TNFS_NET_LOOPBACK=1:
 * a test's machines on this one alone, no game of the network reachable): the race steps in lockstep, a faster machine waits for the others, and
 * the network's timeouts count wall-clock time, not the race's. */
uint32_t drive_clock_rate_of(const char *v, int network, int loopback);
/* port: the base (the real ms the race's clock counts from) for `now`, at `rate`, when `done` steps are run: `base_ms` while at most `most`
 * steps are due past them, else moved on so that exactly `most` are. A link host's loop held seconds (a send waiting for a full window) would
 * otherwise run the whole hold's steps in a burst, and its rounds would overrun a guest's input queue (INPUT_SLOTS). */
uint32_t drive_clock_catch_up_base(const DriveClock *c, uint32_t base_ms, uint32_t now, uint32_t rate, int32_t done, int32_t most);
/* port: a race loop's pass (drive_run.c's service, link_sim_race.c's): the base for `now`, moved on by drive_clock_catch_up_base when `most` is 0
 * or more (a link host's: INPUT_SLOTS / 2), and the steps due on it (the timer) */
typedef struct {
    uint32_t base_ms;
    int32_t timer;
} DriveClockDue;
DriveClockDue drive_clock_due(const DriveClock *c, uint32_t base_ms, uint32_t now, uint32_t rate, int32_t done, int32_t most);
/* port (issue 417): the real ms a race's frames between steps count from, the clock's count `timer` run at `now`: when that count came due
 * (base_ms + its ms / rate, rounded up as drive_clock_steps reaches it), so a step the loop ran late, waiting for a vblank, is still drawn
 * where it was due; `now` when it came due a whole step or more before (a hold, a network wait) or is not due yet. */
uint32_t drive_clock_anchor_ms(const DriveClock *c, uint32_t base_ms, uint32_t rate, int32_t timer, uint32_t now);
/* port (test harness): how long to sleep the race's loop now, from TNFS_TEST_STALL_MS's value `ms` (1..60000) and TNFS_TEST_STALL_AT's `at`
 * (a race tick, 0 or more): `ms` the first time `tick` is at or past `at` (*stalled then set), else 0. Only on the loopback (`loopback`, as
 * drive_clock_rate_of): a test stalls one machine of a link race the way a dragged window or a slow disk would. */
uint32_t drive_test_stall_ms(const char *ms, const char *at, int loopback, int32_t tick, int *stalled);

#endif

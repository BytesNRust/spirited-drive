/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: when the renderer's vsync can pace the game instead of the software sleep. */
#ifndef TNFS_VSYNC_PLAN_H
#define TNFS_VSYNC_PLAN_H

#include <stdint.h>

/* The swap interval (1..4: present on every Nth vblank) that makes the display's refresh `display_hz` show the game's `target_hz` a second to within 1 %, or 0 when
 * none does (a 144 Hz screen at 60, a 75 Hz one at 60, an unknown refresh: the software pace stays). 59.94 at 60 is 1 (61.8 is not: 3 % fast); 120 at 60 is 2; 60 at 30 is 2. */
int vsync_plan_interval(double display_hz, int target_hz);

/* The sleep a frame needs with the vsync on. `wait_ns` is how far off the software clock's next boundary is, stepped one period for this frame (pace_step): a period
 * when the loop is on that clock, more when it is ahead. What passes a period and a half is slept, so a present that does not wait cannot run the game fast. */
uint64_t vsync_cap_wait(uint64_t wait_ns, uint64_t period_ns);

/* auto: the rate for a display that says it refreshes at `display_hz`: that one, or 60 when it says nothing (0), less than the race's 30 steps a second (29.97 passes) or
 * nothing a screen does. */
double refresh_auto_hz(double display_hz);

/* The software clock beside the vsync runs 0.5 % fast: a vsync a little faster than the rate asked for (60.2 Hz at 60) is then never held. */
uint64_t vsync_clock_period(uint64_t period_ns);

/* The race's frames beside the vsync. After each present the clock's next boundary is vsync_frame_clock's (from now when it is the first or more than a period behind);
 * a frame is due when that boundary is no more than half a period ahead. A present that waits is always due at once; one that does not is held to the rate. */
uint64_t vsync_frame_clock(uint64_t next_ns, uint64_t now_ns, uint64_t period_ns);
int vsync_frame_due(uint64_t next_ns, uint64_t now_ns, uint64_t period_ns);

#endif

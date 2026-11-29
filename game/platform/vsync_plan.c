/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "game/platform/vsync_plan.h"

enum { MOST_VBLANKS = 4 };

int vsync_plan_interval(double display_hz, int target_hz)
{
    if (!(display_hz > 0.0) || target_hz <= 0) return 0;
    for (int n = 1; n <= MOST_VBLANKS; n++) {
        const double shown = display_hz / n, off = shown > target_hz ? shown - target_hz : target_hz - shown;
        if (off <= 0.01 * target_hz) return n;
    }
    return 0;
}

uint64_t vsync_cap_wait(uint64_t wait_ns, uint64_t period_ns)
{
    const uint64_t free_ns = period_ns + period_ns / 2;
    return wait_ns > free_ns ? wait_ns - free_ns : 0;
}

double refresh_auto_hz(double display_hz)
{
    return display_hz >= 29.5 && display_hz <= 1000.0 ? display_hz : 60.0;
}

uint64_t vsync_clock_period(uint64_t period_ns)
{
    return period_ns - period_ns / 200;
}

uint64_t vsync_frame_clock(uint64_t next_ns, uint64_t now_ns, uint64_t period_ns)
{
    if (next_ns == 0 || now_ns > next_ns + period_ns) return now_ns;
    return next_ns + vsync_clock_period(period_ns);
}

int vsync_frame_due(uint64_t next_ns, uint64_t now_ns, uint64_t period_ns)
{
    return next_ns <= now_ns + period_ns / 2;
}

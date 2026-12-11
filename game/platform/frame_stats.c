/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "game/platform/frame_stats.h"

#include <stdio.h>

void frame_stats_reset(FrameStats *s, uint64_t period_ns)
{
    *s = (FrameStats){ .period_ns = period_ns };
}

void frame_stats_add(FrameStats *s, uint64_t interval_ns)
{
    const uint64_t twice = interval_ns * 2, p = s->period_ns;
    s->count++;
    s->sum_ns += interval_ns;
    static const uint64_t EDGES_US[FRAME_STATS_BINS - 1] = { 12000, 15000, 18000, 25000, 35000, 50000 };
    int bin = 0;
    while (bin < FRAME_STATS_BINS - 1 && interval_ns >= EDGES_US[bin] * 1000) bin++;
    s->hist[bin]++;
    if (interval_ns > s->max_ns) s->max_ns = interval_ns;
    if (twice < p) s->early++;
    else if (twice < 3 * p) s->on_time++;
    else if (twice < 5 * p) s->one_late++;
    else s->more++;
}

int frame_stats_format(const FrameStats *s, int vsync_interval, char *out, size_t cap)
{
    const double ms = 1e-6, mean = s->count > 0 ? (double)s->sum_ns / s->count : 0.0;
    return snprintf(out, cap, "frames %u, target %.2f ms, vsync %s: on time %u, early %u, one late %u, more %u; mean %.2f ms, max %.2f ms", s->count,
                    (double)s->period_ns * ms, vsync_interval > 0 ? "on" : "off", s->on_time, s->early, s->one_late, s->more, mean * ms, (double)s->max_ns * ms);
}

void frame_stats_work(FrameStats *s, uint64_t work_ns, uint64_t convert_ns, uint64_t block_ns)
{
    s->work_n++;
    s->work_sum_ns += work_ns, s->convert_sum_ns += convert_ns, s->block_sum_ns += block_ns;
    if (work_ns > s->work_max_ns) s->work_max_ns = work_ns;
    if (convert_ns > s->convert_max_ns) s->convert_max_ns = convert_ns;
    if (block_ns > s->block_max_ns) s->block_max_ns = block_ns;
}

void frame_stats_pose(FrameStats *s, int32_t moved_milli, int32_t even_milli)
{
    if (s->pose_n == 0 || moved_milli < s->pose_min) s->pose_min = moved_milli;
    if (s->pose_n == 0 || moved_milli > s->pose_max) s->pose_max = moved_milli;
    s->pose_n++;
    if (moved_milli * 2 < even_milli) s->pose_slow++;
    else if (moved_milli * 2 > even_milli * 3) s->pose_fast++;
}

int frame_stats_format_detail(const FrameStats *s, char *out, size_t cap)
{
    const double ms = 1e-6, n = s->work_n > 0 ? (double)s->work_n : 1.0;
    return snprintf(out, cap,
                    "gaps ms <12 %u, 12-15 %u, 15-18 %u, 18-25 %u, 25-35 %u, 35-50 %u, 50+ %u; work max %.2f ms mean %.2f, convert max %.2f ms mean %.2f, present max %.2f ms mean %.2f; "
                    "pose per frame: %u, slow %u, fast %u, min %.2f, max %.2f of a step",
                    s->hist[0], s->hist[1], s->hist[2], s->hist[3], s->hist[4], s->hist[5], s->hist[6], (double)s->work_max_ns * ms, (double)s->work_sum_ns * ms / n,
                    (double)s->convert_max_ns * ms, (double)s->convert_sum_ns * ms / n, (double)s->block_max_ns * ms, (double)s->block_sum_ns * ms / n,
                    s->pose_n, s->pose_slow, s->pose_fast, s->pose_n > 0 ? s->pose_min / 1000.0 : 0.0, s->pose_n > 0 ? s->pose_max / 1000.0 : 0.0);
}

int frame_stats_format_slow(uint64_t work_ns, int32_t node, int32_t lap, int32_t view, int32_t tick, char *out, size_t cap)
{
    const uint64_t ms = work_ns / 1000000u;
    if (ms < SLOW_FRAME_MS) return 0;
    return snprintf(out, cap, "slow frame: work %u ms at node %d, lap %d, view %d, tick %d", (unsigned)ms, node, lap, view, tick);
}

void setup_stats_begin(SetupStats *s, int on, uint32_t now_ms)
{
    s->on = on;
    s->last_ms = now_ms;
}

int setup_stats_phase(SetupStats *s, const char *name, uint32_t now_ms, char *out, size_t cap)
{
    if (!s->on) return 0;
    const uint32_t ms = now_ms >= s->last_ms ? now_ms - s->last_ms : 0;
    s->last_ms = now_ms;
    if (ms <= SETUP_PHASE_MS) return 0;
    return snprintf(out, cap, "race setup: %s %u ms", name, (unsigned)ms);
}

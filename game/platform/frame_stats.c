/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "game/platform/frame_stats.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

int frame_stats_format_uneven(const FrameUneven *f, char *out, size_t cap)
{
    const uint64_t twice = f->interval_ns * 2, inside = f->work_ns + f->convert_ns + f->block_ns;
    const int off_beat = twice < f->period_ns || twice >= 3 * f->period_ns;
    const int off_pose = f->moved_milli >= 0 && (f->moved_milli * 2 < f->even_milli || f->moved_milli * 2 > f->even_milli * 3);
    if (!off_beat && !off_pose) return 0;
    const double ms = 1e-6;
    char pose[32] = "no pose";
    if (f->moved_milli >= 0) snprintf(pose, sizeof pose, "pose %.2f of a step", f->moved_milli / 1000.0);
    return snprintf(out, cap, "uneven frame: gap %.2f ms (work %.2f, convert %.2f, present %.2f, rest %.2f), %s; node %d, lap %d, view %d, tick %d", (double)f->interval_ns * ms,
                    (double)f->work_ns * ms, (double)f->convert_ns * ms, (double)f->block_ns * ms, f->interval_ns > inside ? (double)(f->interval_ns - inside) * ms : 0.0,
                    pose, (int)f->node, (int)f->lap, (int)f->view, (int)f->tick);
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
    return frame_stats_format_slow_at(SLOW_FRAME_MS, work_ns, node, lap, view, tick, out, cap);
}

uint64_t frame_stats_slow_limit_ms(void)
{
    static uint64_t limit;
    if (limit == 0) {
        const char *env = getenv("TNFS_SLOW_FRAME_MS");
        const long v = env != NULL ? strtol(env, NULL, 10) : 0;
        limit = v >= 1 && v <= 1000 ? (uint64_t)v : SLOW_FRAME_MS;
    }
    return limit;
}

int frame_stats_format_slow_at(uint64_t limit_ms, uint64_t work_ns, int32_t node, int32_t lap, int32_t view, int32_t tick, char *out, size_t cap)
{
    const uint64_t ms = work_ns / 1000000u;
    if (ms < limit_ms) return 0;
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

static int tables_on = -1;   /* unset: read from TNFS_FRAME_STATS at the first ask (the first frame's builds are the largest) */
static FrameTables tables_now;

void frame_stats_tables_enable(int on) { tables_on = on; }
int frame_stats_tables_enabled(void)
{
    if (tables_on < 0) {
        const char *env = getenv("TNFS_FRAME_STATS");
        tables_on = env != NULL && env[0] == '1';
    }
    return tables_on;
}

uint64_t frame_stats_tables_now_ns(void)
{
    struct timespec ts;
    if (!frame_stats_tables_enabled() || clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

void frame_stats_tables_note(TablesKind kind, uint64_t begin_ns)
{
    if (!frame_stats_tables_enabled() || begin_ns == 0 || (unsigned)kind >= TABLES_KINDS) return;
    const uint64_t end = frame_stats_tables_now_ns();
    if (kind == TABLES_TEXTURES && end - begin_ns < 1000000) return;   /* asked every frame, mostly a cheap pass: only a rebuild is counted */
    tables_now.built[kind]++;
    if (end > begin_ns) tables_now.ns[kind] += end - begin_ns;
}

void frame_stats_tables_reset_note(const char *why)
{
    if (!frame_stats_tables_enabled() || why == NULL) return;
    const size_t have = strlen(tables_now.reset), room = sizeof tables_now.reset - have;
    if (room > 1) snprintf(tables_now.reset + have, room, "%s%s", have > 0 ? "+" : "", why);
}

void frame_stats_tables_take(FrameTables *out)
{
    *out = tables_now;
    memset(&tables_now, 0, sizeof tables_now);
}

int frame_stats_format_tables(const FrameTables *t, char *out, size_t cap)
{
    static const char *const NAME[TABLES_KINDS] = { "base", "tone", "lamp", "tunnel lamp", "textures", "weather", "sky smoothing" };
    uint32_t any = 0;
    for (int k = 0; k < TABLES_KINDS; k++) any += t->built[k];
    if (any == 0) return 0;
    int n = snprintf(out, cap, "tables:");
    for (int k = 0; k < TABLES_KINDS && n > 0 && (size_t)n < cap; k++)
        n += snprintf(out + n, cap - (size_t)n, "%s %s %u (%.1f ms)", k > 0 ? "," : "", NAME[k], t->built[k], (double)t->ns[k] / 1e6);
    if (t->reset[0] != '\0' && n > 0 && (size_t)n < cap) n += snprintf(out + n, cap - (size_t)n, ", reset: %s", t->reset);
    return n;
}

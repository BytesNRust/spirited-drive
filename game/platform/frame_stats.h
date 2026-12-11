/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: how evenly the frames reach the screen: the time between two presents counted against the game's period, so the log of a run with TNFS_VSYNC=0 can be set
 * beside one with TNFS_VSYNC=1 (TNFS_FRAME_STATS=1 prints a line every FRAME_STATS_EVERY presents). */
#ifndef TNFS_FRAME_STATS_H
#define TNFS_FRAME_STATS_H

#include <stddef.h>
#include <stdint.h>

enum { FRAME_STATS_EVERY = 600, FRAME_STATS_BINS = 7 };

typedef struct {
    uint64_t period_ns;      /* the game's frame, the yardstick */
    uint32_t count;          /* intervals counted */
    uint32_t early;          /* under half a period: two presents close together */
    uint32_t on_time;        /* from half to one and a half periods */
    uint32_t one_late;       /* from one and a half to two and a half: a frame shown twice */
    uint32_t more;           /* longer: a stall */
    uint64_t sum_ns, max_ns;
    /* the detail line: the intervals by milliseconds (edges 12 15 18 25 35 50), where a frame's time went, how far the pose moved a frame */
    uint32_t hist[FRAME_STATS_BINS];
    uint32_t work_n;                       /* frames timed */
    uint64_t work_sum_ns, work_max_ns;     /* the game's own work: the frame's step, 3D and overlays, up to the present call */
    uint64_t convert_sum_ns, convert_max_ns;   /* the present's own work: the palette to colour on the pool, the texture, the draw */
    uint64_t block_sum_ns, block_max_ns;   /* the swap: the wait for the display's vblank, and the GPU */
    uint32_t pose_n, pose_slow, pose_fast; /* frames whose pose moved under half or over one and a half of the even share of a step */
    int32_t pose_min, pose_max;            /* the least and the most a frame moved the pose, in thousandths of a step */
} FrameStats;

void frame_stats_reset(FrameStats *s, uint64_t period_ns);
void frame_stats_add(FrameStats *s, uint64_t interval_ns);
/* "frames 600, target 16.67 ms, vsync 1: on time 598, early 0, one late 2, more 0; mean 16.70 ms, max 33.40 ms" into out; returns its length */
int frame_stats_format(const FrameStats *s, int vsync_interval, char *out, size_t cap);

/* the time one frame spent in the game's work, in the present's conversion and upload, and in the swap that waits for the vblank */
void frame_stats_work(FrameStats *s, uint64_t work_ns, uint64_t convert_ns, uint64_t block_ns);
/* how far the pose of a frame moved from the frame before it, in thousandths of a step; even_milli is the share one frame should move (500: 30 steps on 60 frames) */
void frame_stats_pose(FrameStats *s, int32_t moved_milli, int32_t even_milli);
/* "gaps ms <12 1, 12-15 1, ...; work max 5.00 ms, mean ...; convert ...; present ...; pose per frame: ..." into out; returns its length */
int frame_stats_format_detail(const FrameStats *s, char *out, size_t cap);

/* a frame whose own work took SLOW_FRAME_MS or more, with where in the race it was: "slow frame: work 120 ms at node 300, lap 2, view 1, tick 4000" into out and its length;
 * 0 (nothing written) for a shorter one */
enum { SLOW_FRAME_MS = 50 };
int frame_stats_format_slow(uint64_t work_ns, int32_t node, int32_t lap, int32_t view, int32_t tick, char *out, size_t cap);


/* TNFS_FRAME_STATS=1: where the race's setup spends its time (the gap before the first race frame is no render work): a mark after each phase says the time since the
 * mark before; a phase over SETUP_PHASE_MS is one line "race setup: cars 1500 ms". With the stats off nothing is read or written. */
enum { SETUP_PHASE_MS = 5 };
typedef struct {
    int on;
    uint32_t last_ms;
} SetupStats;
void setup_stats_begin(SetupStats *s, int on, uint32_t now_ms);
/* the line into out and its length when the phase that ends now took over SETUP_PHASE_MS; else 0. Either way the next phase starts now. */
int setup_stats_phase(SetupStats *s, const char *name, uint32_t now_ms, char *out, size_t cap);

#endif

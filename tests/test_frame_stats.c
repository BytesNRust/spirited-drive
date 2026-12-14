/* The frame-time histogram: which bin an interval falls in, and the line it prints. */
#include "game/platform/frame_stats.h"
#include "test.h"

#include <string.h>

int main(void)
{
    FrameStats s;
    const uint64_t p = 16666667;
    frame_stats_reset(&s, p);
    frame_stats_add(&s, p);              /* on the beat */
    frame_stats_add(&s, p * 3 / 4);      /* a little short */
    frame_stats_add(&s, p * 14 / 10);    /* a little long, still one frame */
    frame_stats_add(&s, p / 4);          /* two presents together */
    frame_stats_add(&s, p * 2);          /* a frame shown twice */
    frame_stats_add(&s, p * 24 / 10);
    frame_stats_add(&s, p * 3);          /* a stall */
    frame_stats_add(&s, p * 50);
    CHECK_EQ_INT((int)s.count, 8);
    CHECK_EQ_INT((int)s.on_time, 3);
    CHECK_EQ_INT((int)s.early, 1);
    CHECK_EQ_INT((int)s.one_late, 2);
    CHECK_EQ_INT((int)s.more, 2);
    CHECK(s.max_ns == p * 50);
    char line[200];
    frame_stats_format(&s, 1, line, sizeof line);
    CHECK(strstr(line, "frames 8, target 16.67 ms, vsync on: on time 3, early 1, one late 2, more 2") == line);
    frame_stats_format(&s, 0, line, sizeof line);
    CHECK(strstr(line, "vsync off") != NULL);
    frame_stats_reset(&s, 8333333);
    CHECK_EQ_INT((int)s.count, 0);
    CHECK(s.period_ns == 8333333);
    frame_stats_format(&s, 0, line, sizeof line);   /* nothing counted: no division by zero */
    CHECK(strstr(line, "mean 0.00 ms") != NULL);
    frame_stats_add(&s, 8333333);
    CHECK_EQ_INT((int)s.on_time, 1);

    /* the detail line: the histogram of the intervals (ms edges 12 15 18 25 35 50), where a frame's time went, and how far the pose moved a frame */
    FrameStats d;
    frame_stats_reset(&d, p);
    const double ms = 1e6;
    const double gaps[] = { 11.0, 14.0, 16.7, 16.7, 20.0, 30.0, 40.0, 60.0 };
    for (int i = 0; i < 8; i++) frame_stats_add(&d, (uint64_t)(gaps[i] * ms));
    CHECK_EQ_INT((int)d.hist[0], 1);   /* under 12 */
    CHECK_EQ_INT((int)d.hist[1], 1);   /* 12 to 15 */
    CHECK_EQ_INT((int)d.hist[2], 2);   /* 15 to 18 */
    CHECK_EQ_INT((int)d.hist[3], 1);   /* 18 to 25 */
    CHECK_EQ_INT((int)d.hist[4], 1);   /* 25 to 35 */
    CHECK_EQ_INT((int)d.hist[5], 1);   /* 35 to 50 */
    CHECK_EQ_INT((int)d.hist[6], 1);   /* 50 and over */
    frame_stats_work(&d, 3000000, 2000000, 11000000);
    frame_stats_work(&d, 5000000, 2500000, 30000000);
    CHECK_EQ_INT((int)d.work_n, 2);
    CHECK(d.work_max_ns == 5000000 && d.convert_max_ns == 2500000 && d.block_max_ns == 30000000);
    /* a pose that advances half a step a frame (30 steps on 60 frames) is even; 0.1 or 0.9 of a step is a frame that came too soon or too late */
    frame_stats_pose(&d, 500, 500);
    frame_stats_pose(&d, 510, 500);
    frame_stats_pose(&d, 100, 500);
    frame_stats_pose(&d, 900, 500);
    frame_stats_pose(&d, 0, 500);      /* a frame shown twice */
    CHECK_EQ_INT((int)d.pose_n, 5);
    CHECK_EQ_INT((int)d.pose_slow, 2);
    CHECK_EQ_INT((int)d.pose_fast, 1);
    CHECK_EQ_INT((int)d.pose_min, 0);
    CHECK_EQ_INT((int)d.pose_max, 900);
    char more[300];
    frame_stats_format_detail(&d, more, sizeof more);
    CHECK(strstr(more, "gaps ms <12 1, 12-15 1, 15-18 2, 18-25 1, 25-35 1, 35-50 1, 50+ 1") != NULL);
    CHECK(strstr(more, "work max 5.00 ms") != NULL && strstr(more, "convert max 2.50 ms") != NULL && strstr(more, "present max 30.00 ms") != NULL);
    CHECK(strstr(more, "pose per frame: 5, slow 2, fast 1, min 0.00, max 0.90 of a step") != NULL);
    frame_stats_reset(&d, p);
    frame_stats_format_detail(&d, more, sizeof more);   /* nothing counted: no division, no output of garbage */
    CHECK(strstr(more, "work max 0.00 ms") != NULL);
    /* a frame whose work took 50 ms or more is named with its place in the race; a shorter one is not */
    char slow[200];
    CHECK_EQ_INT(frame_stats_format_slow(49999999, 300, 2, 1, 4000, slow, sizeof slow), 0);
    CHECK(frame_stats_format_slow(50000000, 300, 2, 1, 4000, slow, sizeof slow) > 0);
    CHECK(strcmp(slow, "slow frame: work 50 ms at node 300, lap 2, view 1, tick 4000") == 0);
    CHECK(frame_stats_format_slow(222400000, -1, 0, 5, 7, slow, sizeof slow) > 0 && strstr(slow, "work 222 ms at node -1, lap 0, view 5, tick 7") != NULL);
    /* the race's setup phases (TNFS_FRAME_STATS=1): one line for each phase that took over SETUP_PHASE_MS, the time since the last mark; nothing when off */
    SetupStats su;
    char setup_line[120];
    setup_stats_begin(&su, 1, 1000);
    CHECK_EQ_INT(setup_stats_phase(&su, "look", 1005, setup_line, sizeof setup_line), 0);   /* 5 ms: not over */
    CHECK(setup_stats_phase(&su, "track data", 1131, setup_line, sizeof setup_line) > 0);   /* 126 ms since the last mark, not since the begin */
    CHECK(strcmp(setup_line, "race setup: track data 126 ms") == 0);
    CHECK(setup_stats_phase(&su, "cars", 4231, setup_line, sizeof setup_line) > 0 && strcmp(setup_line, "race setup: cars 3100 ms") == 0);
    setup_stats_begin(&su, 0, 0);
    CHECK_EQ_INT(setup_stats_phase(&su, "sound", 9999, setup_line, sizeof setup_line), 0);   /* off: no line, no cost */
    setup_stats_begin(&su, 1, 5000);
    CHECK_EQ_INT(setup_stats_phase(&su, "wrapped clock", 4000, setup_line, sizeof setup_line), 0);   /* a clock that went back is no phase */
    /* the limit can be lowered to see the frames under 50 ms */
    CHECK_EQ_INT(frame_stats_format_slow_at(20, 19999999, 1, 1, 1, 1, slow, sizeof slow), 0);
    CHECK(frame_stats_format_slow_at(20, 23000000, 793, 1, 0, 11594, slow, sizeof slow) > 0 && strstr(slow, "work 23 ms at node 793") != NULL);
    CHECK_EQ_INT((int)frame_stats_slow_limit_ms(), SLOW_FRAME_MS);   /* unset in the test */
    /* the tables a frame built: nothing counted while the count is off; then the sets by kind, the reset's reason, and the count starts again after a take */
    FrameTables ft;
    char tl[200];
    frame_stats_tables_note(TABLES_LAMP, 1);
    frame_stats_tables_take(&ft);
    CHECK_EQ_INT(frame_stats_format_tables(&ft, tl, sizeof tl), 0);
    CHECK_EQ_INT((int)frame_stats_tables_now_ns(), 0);
    frame_stats_tables_enable(1);
    const uint64_t t0 = frame_stats_tables_now_ns();
    CHECK(t0 != 0);
    frame_stats_tables_note(TABLES_LAMP, t0);
    frame_stats_tables_note(TABLES_LAMP, t0);
    frame_stats_tables_note(TABLES_TONE, t0);
    frame_stats_tables_note(TABLES_WEATHER, t0);
    frame_stats_tables_note(TABLES_SKY, t0);
    frame_stats_tables_note(TABLES_SKY, t0);
    frame_stats_tables_reset_note("palette");
    frame_stats_tables_reset_note("tint");
    frame_stats_tables_take(&ft);
    CHECK_EQ_INT((int)ft.built[TABLES_LAMP], 2);
    CHECK_EQ_INT((int)ft.built[TABLES_TONE], 1);
    CHECK_EQ_INT((int)ft.built[TABLES_BASE], 0);
    CHECK_EQ_INT((int)ft.built[TABLES_WEATHER], 1);
    CHECK_EQ_INT((int)ft.built[TABLES_SKY], 2);
    CHECK(frame_stats_format_tables(&ft, tl, sizeof tl) > 0);
    CHECK(strstr(tl, "tables: base 0 (0.0 ms), tone 1 (") == tl);
    CHECK(strstr(tl, "lamp 2 (") != NULL && strstr(tl, "tunnel lamp 0 (0.0 ms), textures 0 (0.0 ms), weather 1 (") != NULL && strstr(tl, ", sky smoothing 2 (") != NULL && strstr(tl, ", reset: palette+tint") != NULL);
    frame_stats_tables_take(&ft);   /* the next frame starts empty */
    CHECK_EQ_INT(frame_stats_format_tables(&ft, tl, sizeof tl), 0);
    CHECK_EQ_INT((int)ft.built[TABLES_LAMP], 0);
    frame_stats_tables_enable(0);

    /* one race frame that came uneven: its own line, saying where the time went */
    char u[240];
    FrameUneven f = { .period_ns = p, .interval_ns = p, .work_ns = 4000000, .convert_ns = 1000000, .block_ns = 2000000,
                      .moved_milli = 500, .even_milli = 500, .node = 300, .lap = 2, .view = 1, .tick = 4000 };
    CHECK_EQ_INT(frame_stats_format_uneven(&f, u, sizeof u), 0);   /* on the beat, the pose moved its share */
    f.interval_ns = 33400000;
    CHECK(frame_stats_format_uneven(&f, u, sizeof u) > 0);
    CHECK(strcmp(u, "uneven frame: gap 33.40 ms (work 4.00, convert 1.00, present 2.00, rest 26.40), pose 0.50 of a step; node 300, lap 2, view 1, tick 4000") == 0);
    f.interval_ns = p / 4;   /* two presents together */
    CHECK(frame_stats_format_uneven(&f, u, sizeof u) > 0);
    CHECK(strstr(u, "rest 0.00)") != NULL);
    f.interval_ns = p;
    f.moved_milli = 0;       /* on time, but the same picture again */
    CHECK(frame_stats_format_uneven(&f, u, sizeof u) > 0);
    CHECK(strstr(u, "pose 0.00 of a step") != NULL);
    f.moved_milli = 1000;    /* on time, but a jump */
    CHECK(frame_stats_format_uneven(&f, u, sizeof u) > 0);
    f.moved_milli = -1;      /* no pose to set against (the first frame, a restart) */
    CHECK_EQ_INT(frame_stats_format_uneven(&f, u, sizeof u), 0);
    return TEST_REPORT();
}

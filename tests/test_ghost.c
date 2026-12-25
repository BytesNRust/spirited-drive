/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The time-trial ghost's laps and file (game/race/ghost.c), on a made-up drive. */
#include "formats/crc32.h"
#include "race/ghost.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { START = 300 };

/* the car of step `i` of a made-up lap */
static GhostSample car_at(int i)
{
    GhostSample s;
    memset(&s, 0, sizeof s);
    s.x = i * 0x10000, s.y = -i, s.z = 1000 + i, s.matrix[0] = 4 * i, s.matrix[4] = -0x10000, s.steer = -i, s.node = i % 50, s.brake = (uint8_t)i;
    return s;
}

/* Drives one lap of `steps` from *tick and crosses the line. The splits as the race writes them (race_splits.c): a lap's first is its own start line
 * (tick 0 for the first lap, which begins past it), then one at each fifth; the line at the end is the next lap's first. */
static void drive_lap(GhostRun *r, int steps, int32_t *tick, int32_t *lap, int32_t *passed_ticks, int32_t *passed)
{
    for (int i = 0; i < steps; i++) {
        const GhostSample s = car_at(i);
        if (i > 0 || *lap == 0) CHECK_EQ_INT(ghost_run_step(r, &s, *tick, *lap, passed_ticks, *passed), 0);   /* a later lap's first is the step that crossed */
        if (i == 0) passed_ticks[(*passed)++] = *lap == 0 ? 0 : *tick + 1;
        *tick += GHOST_STEP_TICKS;
        if ((i + 1) % (steps / 5) == 0 && i + 1 < steps) passed_ticks[(*passed)++] = *tick;
    }
    const GhostSample over = car_at(0);
    ++*lap;
    CHECK_EQ_INT(ghost_run_step(r, &over, *tick, *lap, passed_ticks, *passed), 1);
}

static void the_best_lap_is_played_back_where_it_was_driven(void)
{
    GhostLap none;
    memset(&none, 0, sizeof none);
    GhostRun r;
    ghost_run_begin(&r, &none, START);
    CHECK(ghost_run_at(&r, START, 1) == NULL);
    int32_t tick = START, lap = 0, passed_ticks[85] = { 0 }, passed = 0;
    drive_lap(&r, 100, &tick, &lap, passed_ticks, &passed);
    CHECK_EQ_INT(r.best.time, 200);
    CHECK_EQ_INT(r.best.split[0], 40);
    CHECK_EQ_INT(r.best.split[4], 200);
    CHECK_EQ_INT(r.improved, 1);
    for (int i = 0; i < 100; i++) {
        const GhostSample want = car_at(i), *got = ghost_run_at(&r, tick + i * GHOST_STEP_TICKS, 1);
        CHECK(got != NULL && got->x == want.x && got->y == want.y && got->z == want.z && got->matrix[0] == want.matrix[0] && got->node == want.node);
    }
    CHECK_EQ_INT(ghost_run_at(&r, tick + 203 * GHOST_STEP_TICKS, 1)->x, ghost_run_at(&r, tick + 3 * GHOST_STEP_TICKS, 1)->x);
    CHECK_EQ_INT(ghost_run_at(&r, tick + 203 * GHOST_STEP_TICKS, 0)->x, car_at(99).x);
    ghost_run_free(&r);
}

static void only_a_faster_lap_replaces_it(void)
{
    GhostLap none;
    memset(&none, 0, sizeof none);
    GhostRun r;
    ghost_run_begin(&r, &none, START);
    int32_t tick = START, lap = 0, passed_ticks[85] = { 0 }, passed = 0;
    drive_lap(&r, 100, &tick, &lap, passed_ticks, &passed);
    drive_lap(&r, 120, &tick, &lap, passed_ticks, &passed);
    CHECK_EQ_INT(r.best.time, 200);
    CHECK_EQ_INT(r.improved, 1);
    drive_lap(&r, 80, &tick, &lap, passed_ticks, &passed);
    CHECK_EQ_INT(r.best.time, 160);
    CHECK_EQ_INT(r.best.count, 80);
    CHECK_EQ_INT(r.improved, 2);
    CHECK_EQ_INT(r.best.number, (uint32_t)r.laps_done);   /* the lap the replay shows it in */
    ghost_run_free(&r);
}

static void a_lap_that_missed_its_splits_does_not_count_and_the_line_recrossed_changes_nothing(void)
{
    GhostLap none;
    memset(&none, 0, sizeof none);
    GhostRun r;
    ghost_run_begin(&r, &none, START);
    const int32_t passed_ticks[85] = { 0 };
    const GhostSample s = car_at(1);
    CHECK_EQ_INT(ghost_run_step(&r, &s, START, 0, passed_ticks, 0), 0);
    CHECK_EQ_INT(ghost_run_step(&r, &s, START + 2, 1, passed_ticks, 0), 1);   /* over the line with no split passed */
    CHECK_EQ_INT(r.best.count, 0);
    CHECK_EQ_INT(ghost_run_step(&r, &s, START + 4, 0, passed_ticks, 0), 0);   /* backwards over it */
    CHECK_EQ_INT(ghost_run_step(&r, &s, START + 6, 1, passed_ticks, 0), 0);
    CHECK_EQ_INT(r.start, START + 2);
    ghost_run_free(&r);
}

static void the_rival_is_the_ghost_from_the_lap_it_is_driven_against(void)
{
    GhostLap none;
    memset(&none, 0, sizeof none);
    GhostRun r;
    ghost_run_begin(&r, &none, START);
    int32_t tick = START, lap = 0, passed_ticks[85] = { 0 }, passed = 0, rival[85] = { 0 };
    CHECK_EQ_INT(ghost_run_rival(&r, rival, 85), 0);
    drive_lap(&r, 100, &tick, &lap, passed_ticks, &passed);
    CHECK_EQ_INT(ghost_run_rival(&r, rival, 85), 1);
    CHECK_EQ_INT(rival[6], r.start + 40);     /* 5 is the second lap's start line, its first split the next */
    CHECK_EQ_INT(rival[10], r.start + 200);   /* the line at its end */
    r.laps_done = 17;
    CHECK_EQ_INT(ghost_run_rival(&r, rival, 85), 1);   /* past the array: nothing written */
    ghost_run_free(&r);
}

/* the ghost is not drawn over the player's own car: nearer than five metres it would cover the view from the seat */
static void a_ghost_on_the_car_is_too_near_to_draw(void)
{
    const GhostSample s = car_at(3);
    CHECK_EQ_INT(ghost_near(&s, s.x, s.z), 1);
    CHECK_EQ_INT(ghost_near(&s, s.x + 4 * 0x10000, s.z), 1);
    CHECK_EQ_INT(ghost_near(&s, s.x, s.z - 6 * 0x10000), 0);
    CHECK_EQ_INT(ghost_near(&s, s.x + 4 * 0x10000, s.z + 4 * 0x10000), 0);
    CHECK_EQ_INT(ghost_near(&s, s.x + 2000 * 0x10000, s.z), 0);
}

static void the_file_gives_back_the_lap_and_refuses_anything_else(void)
{
    GhostFile g;
    memset(&g, 0, sizeof g);
    g.track_sum = 0xCAFE;
    snprintf(g.car, sizeof g.car, "RX7");
    snprintf(g.build, sizeof g.build, "1.2.3");
    GhostSample two[2] = { car_at(3), car_at(4) };
    for (int i = 0; i < 9; i++) two[1].matrix[i] = i % 2 != 0 ? -0x10000 : 0x8000;
    g.lap.samples = two, g.lap.count = 2, g.lap.time = 4, g.lap.split[0] = 1, g.lap.split[4] = 4;
    g.lap.number = 2, g.replay_sum = 0xabcd1234u;
    g.paint = 7;
    snprintf(g.look_skin, sizeof g.look_skin, "sixteen-letters-");
    snprintf(g.look_paint, sizeof g.look_paint, "Twenty-four letters long");
    size_t n = 0;
    uint8_t *f = ghost_file_write(&g, &n);
    CHECK(f != NULL);
    GhostFile back;
    CHECK_EQ_INT(ghost_file_read(f, n, 0xCAFE, &back), 1);
    CHECK(strcmp(back.car, "RX7") == 0);
    CHECK(strcmp(back.build, "1.2.3") == 0);
    CHECK_EQ_INT(back.lap.count, 2);
    CHECK_EQ_INT(back.lap.time, 4);
    CHECK_EQ_INT(back.lap.split[4], 4);
    CHECK_EQ_INT(back.lap.number, 2);
    CHECK(back.replay_sum == 0xabcd1234u);
    CHECK_EQ_INT(back.paint, 7);
    CHECK(strcmp(back.look_skin, "sixteen-letters-") == 0);
    CHECK(strcmp(back.look_paint, "Twenty-four letters long") == 0);
    CHECK_EQ_INT(back.lap.samples[0].node, two[0].node);
    CHECK_EQ_INT(back.lap.samples[0].steer, two[0].steer);
    CHECK_EQ_INT(back.lap.samples[0].brake, two[0].brake);
    CHECK_EQ_INT(back.lap.samples[1].matrix[1], -0x10000);
    CHECK_EQ_INT(back.lap.samples[1].matrix[2], 0x8000);
    ghost_lap_free(&back.lap);

    CHECK_EQ_INT(ghost_file_read(f, n, 0xBEEF, &back), 0);
    CHECK_EQ_INT(back.lap.count, 0);
    for (size_t cut = 0; cut < n; cut++) CHECK_EQ_INT(ghost_file_read(f, cut, 0xCAFE, &back), 0);
    for (size_t at = 0; at < n; at++) {
        f[at] ^= 0x40;
        CHECK_EQ_INT(ghost_file_read(f, n, 0xCAFE, &back), 0);
        f[at] ^= 0x40;
    }
    free(f);
}

static void put_le32(uint8_t *p, uint32_t v)
{
    for (int k = 0; k < 4; k++) p[k] = (uint8_t)(v >> (8 * k));
}

/* 0.20.0's file (version 1) ends its head at the samples' count, with no colour after it: it still loads, and says it knows none */
static void a_file_from_before_the_colours_still_loads(void)
{
    enum { OLD_HEAD = 112, SAMPLE = 37 };
    uint8_t f[OLD_HEAD + SAMPLE + 4];
    memset(f, 0, sizeof f);
    memcpy(f, "TGHO", 4);
    put_le32(f + 4, 1), put_le32(f + 8, 0xCAFE);
    memcpy(f + 12, "RX7", 3), memcpy(f + 44, "0.20.0", 6);
    put_le32(f + 80, 2), put_le32(f + 84, 1234);    /* the lap's number and time */
    put_le32(f + 108, 1);                           /* one sample */
    put_le32(f + OLD_HEAD, 0x50000);
    put_le32(f + sizeof f - 4, crc32_update(0, f, sizeof f - 4));
    GhostFile back;
    CHECK_EQ_INT(ghost_file_read(f, sizeof f, 0xCAFE, &back), 1);
    CHECK(strcmp(back.car, "RX7") == 0);
    CHECK_EQ_INT(back.lap.time, 1234);
    CHECK_EQ_INT(back.lap.count, 1);
    if (back.lap.count == 1) CHECK_EQ_INT(back.lap.samples[0].x, 0x50000);
    CHECK_EQ_INT(back.paint, GHOST_PAINT_NONE);
    CHECK(back.look_skin[0] == '\0' && back.look_paint[0] == '\0');
    ghost_lap_free(&back.lap);

    put_le32(f + 4, 3);     /* a later version's: not ours to read */
    put_le32(f + sizeof f - 4, crc32_update(0, f, sizeof f - 4));
    CHECK_EQ_INT(ghost_file_read(f, sizeof f, 0xCAFE, &back), 0);
    CHECK_EQ_INT(back.paint, GHOST_PAINT_NONE);
}

int main(void)
{
    the_best_lap_is_played_back_where_it_was_driven();
    only_a_faster_lap_replaces_it();
    a_lap_that_missed_its_splits_does_not_count_and_the_line_recrossed_changes_nothing();
    the_rival_is_the_ghost_from_the_lap_it_is_driven_against();
    a_ghost_on_the_car_is_too_near_to_draw();
    the_file_gives_back_the_lap_and_refuses_anything_else();
    a_file_from_before_the_colours_still_loads();
    return TEST_REPORT();
}

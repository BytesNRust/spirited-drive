/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port (time-trial ghost): the player's best lap as the car's path, a sample each sim step, recorded and played back by the lap's own clock,
 * and its file. Drawing and the race are the caller's. */
#ifndef TNFS_RACE_GHOST_H
#define TNFS_RACE_GHOST_H

#include <stddef.h>
#include <stdint.h>

enum {
    GHOST_SPLITS = 5,                   /* the race's splits a lap (race_splits.h); the last is the lap's end */
    GHOST_STEP_TICKS = 2,               /* race ticks a sim step, so a sample */
    GHOST_SAMPLES_MOST = 30 * 60 * 16,  /* a lap longer than 16 minutes is not kept */
    GHOST_STEM = 32,
    GHOST_BUILD = 32,
    GHOST_LOOK = 32,
    GHOST_PAINT_NONE = 0xff             /* the file does not say: another version's, or driven with Car Colours off */
};

/* The car as one step left it. */
typedef struct GhostSample {
    int32_t x, y, z;                /* world 16.16 */
    int32_t matrix[9];              /* the body's as drawn (car_race_matrix), 16.16, kept to 1/16384 */
    int32_t steer;
    int32_t node;                   /* the road row the car was drawn with */
    uint8_t brake;
} GhostSample;

typedef struct GhostLap {
    GhostSample *samples;           /* owned */
    uint32_t count, room;
    uint32_t time;                  /* ticks */
    uint32_t number;                /* which lap of its race, from 1: where the replay shows it */
    uint32_t split[GHOST_SPLITS];   /* ticks from the lap's start */
} GhostLap;

typedef struct GhostFile {
    uint32_t track_sum;             /* of the track's own file: another track's ghost is not this one's */
    char car[GHOST_STEM];           /* the car's file stem */
    char build[GHOST_BUILD];        /* the game's version that drove it */
    uint8_t paint;                  /* what the car wore: its paint's number (car_paint.h), GHOST_PAINT_NONE */
    char look_skin[GHOST_LOOK];     /* and an added car's skin and paint by name (car_looks.h), "" as it comes */
    char look_paint[GHOST_LOOK];
    uint32_t replay_sum;            /* of the race's replay kept beside the file, 0 with none */
    GhostLap lap;                   /* count 0: none */
} GhostFile;

/* A race's two laps: the one to run against and the one being driven. */
typedef struct GhostRun {
    GhostLap best, now;
    int32_t laps_done;
    int32_t start;                  /* the tick the lap being driven began */
    uint32_t improved;              /* laps that replaced `best` */
    int dropped;                    /* the lap being driven cannot count (too long, or no memory) */
} GhostRun;

/* Ready for a race whose first lap begins at tick `start`; `best` (may be count 0) is taken over. */
void ghost_run_begin(GhostRun *r, GhostLap *best, int32_t start);
void ghost_run_free(GhostRun *r);
void ghost_lap_free(GhostLap *lap);

/* One sim step of the running race: the car now, the laps it has completed (crossing the line backwards and again changes nothing), and the
 * race's splits (passed_ticks, `passed` of them). Returns 1 when this step ended a lap. */
int ghost_run_step(GhostRun *r, const GhostSample *s, int32_t tick, int32_t laps_done, const int32_t *passed_ticks, int32_t passed);

/* Where the ghost is at `tick`: the best lap's sample at the same time into the lap; a circuit's goes round again, else it stays at the end.
 * NULL with no best lap. */
const GhostSample *ghost_run_at(const GhostRun *r, int32_t tick, int circuit);

/* The rival's ticks for the lap being driven, from the best lap: rival_ticks[laps_done * 5 + k], `size` of them in all. 0 with no best lap. */
/* 1 when the ghost is within five metres of (x, z): it sits on the player's car there, and is not drawn */
int ghost_near(const GhostSample *s, int32_t x, int32_t z);

int ghost_run_rival(const GhostRun *r, int32_t *rival_ticks, int32_t size);

/* The file's bytes (free()), NULL with no lap or no memory. */
uint8_t *ghost_file_write(const GhostFile *g, size_t *size);

/* Reads a file written for the track of `track_sum`; 0, and *out empty, for anything else: damaged, cut, another format or another track.
 * A version 1 file (0.20.0) has no colours: paint GHOST_PAINT_NONE. */
int ghost_file_read(const uint8_t *bytes, size_t size, uint32_t track_sum, GhostFile *out);

#endif

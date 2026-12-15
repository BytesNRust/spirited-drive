/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: what a drive ran with, kept at its end for usage statistics v2 (game/frontend/usage_race.h): the conditions as the race used them (a link's
 * host's, a replay's), the camera last used while racing and how many frames a second reached the screen. */
#ifndef TNFS_DRIVE_TOLD_H
#define TNFS_DRIVE_TOLD_H

#include <stdint.h>

typedef struct {
    int replay;      /* 1: a replay or a demo was watched, no race */
    int laps;
    int difficulty;  /* DIFFICULTY_* (difficulty.h), the race's */
    int weather;     /* WEATHER_* (weather.h) */
    int snow;        /* 1: it fell as snow */
    int light;       /* LIGHT_TIME_* (port_settings.h); day without the baked light */
    int reverse;
    int camera;      /* the chase kind, -1 none seen */
    int fps, hz;     /* 0 unknown */
    int has_progress, progress;   /* per cent of the race distance the player's car reached (drive_told_progress) */
} DriveTold;

/* Per cent (0..100) of the race the player's car got: (lap - 1) * loop_nodes + node + 1 - moved over (loop_nodes - moved) * laps (the finish estimate's own count: `moved` is the
 * road a moved grid leaves behind); 100 when `finished`; 0 when there is nothing to divide by. */
int drive_told_progress(int lap, int node, int loop_nodes, int moved, int laps, int finished);

enum { DRIVE_COUNT_GAP_MS = 500 };   /* two frames further apart (a pause, a menu, a load) count no time */

typedef struct {
    uint32_t last_ms;
    uint32_t frames, ms;
    int running, camera;
} DriveCount;

void drive_count_start(DriveCount *c);
/* a frame shown at `now_ms`; `racing` 0 outside the race itself (countdown, finish, a replay); `camera` -1 when it is on another car */
void drive_count_frame(DriveCount *c, uint32_t now_ms, int racing, int camera);
/* `camera` and `fps` of `out` from what was counted */
void drive_count_end(const DriveCount *c, DriveTold *out);

#endif

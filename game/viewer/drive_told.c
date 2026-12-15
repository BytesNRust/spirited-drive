/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see drive_told.h. */
#include "game/viewer/drive_told.h"

int drive_told_progress(int lap, int node, int loop_nodes, int moved, int laps, int finished)
{
    if (finished) return 100;
    const int64_t total = (int64_t)(loop_nodes - moved) * laps;
    if (total <= 0) return 0;
    const int64_t got = (int64_t)(lap - 1) * loop_nodes + node + 1 - moved;
    return got <= 0 ? 0 : got >= total ? 100 : (int)(got * 100 / total);
}

void drive_count_start(DriveCount *c) { *c = (DriveCount){ .camera = -1 }; }

void drive_count_frame(DriveCount *c, uint32_t now_ms, int racing, int camera)
{
    const uint32_t gap = now_ms - c->last_ms;
    if (racing && c->running && gap < DRIVE_COUNT_GAP_MS) c->frames++, c->ms += gap;
    if (racing && camera >= 0) c->camera = camera;
    c->running = racing;
    c->last_ms = now_ms;
}

void drive_count_end(const DriveCount *c, DriveTold *out)
{
    out->camera = c->camera;
    out->fps = c->ms > 0 ? (int)((c->frames * 1000u + c->ms / 2) / c->ms) : 0;
}

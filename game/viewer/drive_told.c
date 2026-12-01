/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see drive_told.h. */
#include "game/viewer/drive_told.h"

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

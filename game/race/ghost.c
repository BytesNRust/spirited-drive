/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "race/ghost.h"

#include "formats/crc32.h"

#include <stdlib.h>
#include <string.h>

enum {
    VERSION = 2,                        /* 1 (0.20.0) had no COLOURS */
    HEAD = 4 + 4 + 4 + GHOST_STEM + GHOST_BUILD + 4 + 4 * GHOST_SPLITS + 4 + 8,
    COLOURS = 1 + 2 * GHOST_LOOK,       /* after the head: the paint's number, an added car's skin and paint */
    ORIENT = 18,                        /* the matrix in nine halves */
    SAMPLE = 12 + ORIENT + 4 + 2 + 1,
    MATRIX_SHIFT = 4                    /* 16.16 kept as 2.14 */
};

static const char MAGIC[4] = { 'T', 'G', 'H', 'O' };

void ghost_lap_free(GhostLap *lap)
{
    free(lap->samples);
    memset(lap, 0, sizeof *lap);
}

void ghost_run_begin(GhostRun *r, GhostLap *best, int32_t start)
{
    memset(r, 0, sizeof *r);
    r->best = *best;
    memset(best, 0, sizeof *best);
    r->start = start;
}

void ghost_run_free(GhostRun *r)
{
    ghost_lap_free(&r->best);
    ghost_lap_free(&r->now);
}

static void keep(GhostRun *r, const GhostSample *s)
{
    GhostLap *l = &r->now;
    if (r->dropped) return;
    if (l->count == l->room) {
        const uint32_t room = l->room == 0 ? 4096 : l->room * 2;
        GhostSample *more = l->count < GHOST_SAMPLES_MOST ? realloc(l->samples, room * sizeof *more) : NULL;
        if (more == NULL) {
            r->dropped = 1;
            return;
        }
        l->samples = more, l->room = room;
    }
    l->samples[l->count++] = *s;
}

/* The lap just driven becomes the best when it passed its splits and is the faster one. The race's splits of a lap start with its own start line
 * (race_splits.c), so the four between follow it and the lap's end is the next lap's first. */
static void lap_ends(GhostRun *r, int32_t tick, const int32_t *passed_ticks, int32_t passed)
{
    GhostLap *l = &r->now;
    const int32_t first = r->laps_done * GHOST_SPLITS;
    l->time = (uint32_t)(tick - r->start);
    int whole = !r->dropped && l->count > 0 && passed >= first + GHOST_SPLITS;
    for (int k = 0; whole && k < GHOST_SPLITS - 1; k++) {
        whole = passed_ticks[first + 1 + k] > r->start;
        if (whole) l->split[k] = (uint32_t)(passed_ticks[first + 1 + k] - r->start);
    }
    l->split[GHOST_SPLITS - 1] = l->time;
    l->number = (uint32_t)r->laps_done + 1;
    if (whole && (r->best.count == 0 || l->time < r->best.time)) {
        const GhostLap was = r->best;
        r->best = *l, *l = was;
        r->improved++;
    }
    l->count = 0, r->dropped = 0;
}

int ghost_run_step(GhostRun *r, const GhostSample *s, int32_t tick, int32_t laps_done, const int32_t *passed_ticks, int32_t passed)
{
    const int ended = laps_done > r->laps_done;
    if (ended) {
        lap_ends(r, tick, passed_ticks, passed);
        r->laps_done = laps_done;
        r->start = tick;
    }
    keep(r, s);
    return ended;
}

const GhostSample *ghost_run_at(const GhostRun *r, int32_t tick, int circuit)
{
    const GhostLap *l = &r->best;
    if (l->count == 0) return NULL;
    uint32_t i = tick > r->start ? (uint32_t)(tick - r->start) / GHOST_STEP_TICKS : 0;
    if (circuit) i %= l->count;
    else if (i >= l->count) i = l->count - 1;
    return &l->samples[i];
}

int ghost_near(const GhostSample *s, int32_t x, int32_t z)
{
    const int64_t near = 5 * 0x10000, dx = (int64_t)s->x - x, dz = (int64_t)s->z - z;
    return dx > -near && dx < near && dz > -near && dz < near && dx * dx + dz * dz < near * near;
}

int ghost_run_rival(const GhostRun *r, int32_t *rival_ticks, int32_t size)
{
    if (r->best.count == 0) return 0;
    const int32_t first = r->laps_done * GHOST_SPLITS;
    for (int k = 0; k < GHOST_SPLITS; k++)
        if (first >= 0 && first + 1 + k < size) rival_ticks[first + 1 + k] = r->start + (int32_t)r->best.split[k];
    return 1;
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int k = 0; k < 4; k++) p[k] = (uint8_t)(v >> (8 * k));
}

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

static uint32_t get16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }

static void put_sample(uint8_t *p, const GhostSample *s)
{
    put32(p, (uint32_t)s->x), put32(p + 4, (uint32_t)s->y), put32(p + 8, (uint32_t)s->z);
    uint8_t *o = p + 12;
    for (int i = 0; i < 9; i++) put16(o + 2 * i, (uint32_t)(s->matrix[i] / MATRIX_SHIFT));
    put32(o + ORIENT, (uint32_t)s->steer);
    put16(o + ORIENT + 4, (uint32_t)s->node);
    o[ORIENT + 6] = s->brake;
}

static void get_sample(const uint8_t *p, GhostSample *s)
{
    memset(s, 0, sizeof *s);
    s->x = (int32_t)get32(p), s->y = (int32_t)get32(p + 4), s->z = (int32_t)get32(p + 8);
    const uint8_t *o = p + 12;
    for (int i = 0; i < 9; i++) s->matrix[i] = (int16_t)get16(o + 2 * i) * MATRIX_SHIFT;
    s->steer = (int32_t)get32(o + ORIENT);
    s->node = (int32_t)get16(o + ORIENT + 4);
    s->brake = o[ORIENT + 6];
}

uint8_t *ghost_file_write(const GhostFile *g, size_t *size)
{
    *size = 0;
    const uint32_t count = g->lap.count;
    if (count == 0 || count > GHOST_SAMPLES_MOST) return NULL;
    const size_t n = HEAD + COLOURS + (size_t)count * SAMPLE + 4;
    uint8_t *f = calloc(n, 1);
    if (f == NULL) return NULL;
    memcpy(f, MAGIC, 4);
    put32(f + 4, VERSION), put32(f + 8, g->track_sum);
    uint8_t *p = f + 12;
    memcpy(p, g->car, strnlen(g->car, GHOST_STEM - 1)), p += GHOST_STEM;
    memcpy(p, g->build, strnlen(g->build, GHOST_BUILD - 1)), p += GHOST_BUILD;
    put32(p, g->replay_sum), p += 4;
    put32(p, g->lap.number), p += 4;
    put32(p, g->lap.time), p += 4;
    for (int k = 0; k < GHOST_SPLITS; k++) put32(p, g->lap.split[k]), p += 4;
    put32(p, count), p += 4;
    *p++ = g->paint;
    memcpy(p, g->look_skin, strnlen(g->look_skin, GHOST_LOOK - 1)), p += GHOST_LOOK;
    memcpy(p, g->look_paint, strnlen(g->look_paint, GHOST_LOOK - 1)), p += GHOST_LOOK;
    for (uint32_t i = 0; i < count; i++) put_sample(p, &g->lap.samples[i]), p += SAMPLE;
    put32(p, crc32_update(0, f, n - 4));
    *size = n;
    return f;
}

int ghost_file_read(const uint8_t *bytes, size_t size, uint32_t track_sum, GhostFile *out)
{
    memset(out, 0, sizeof *out);
    out->paint = GHOST_PAINT_NONE;
    if (size < HEAD + SAMPLE + 4 || memcmp(bytes, MAGIC, 4) != 0 || get32(bytes + 8) != track_sum) return 0;
    const uint32_t version = get32(bytes + 4);
    if (version != VERSION && version != 1) return 0;
    const size_t head = version == 1 ? HEAD : HEAD + COLOURS;
    const uint32_t count = get32(bytes + HEAD - 4);
    if (count == 0 || count > GHOST_SAMPLES_MOST || size != head + (size_t)count * SAMPLE + 4) return 0;
    if (crc32_update(0, bytes, size - 4) != get32(bytes + size - 4)) return 0;
    const uint8_t *p = bytes + 12;
    if (p[GHOST_STEM - 1] != 0 || p[GHOST_STEM + GHOST_BUILD - 1] != 0) return 0;
    if (version != 1 && (bytes[HEAD + GHOST_LOOK] != 0 || bytes[HEAD + 2 * GHOST_LOOK] != 0)) return 0;
    GhostSample *samples = malloc(count * sizeof *samples);
    if (samples == NULL) return 0;
    out->track_sum = track_sum;
    memcpy(out->car, p, GHOST_STEM), p += GHOST_STEM;
    memcpy(out->build, p, GHOST_BUILD), p += GHOST_BUILD;
    out->replay_sum = get32(p), p += 4;
    out->lap.number = get32(p), p += 4;
    out->lap.time = get32(p), p += 4;
    for (int k = 0; k < GHOST_SPLITS; k++) out->lap.split[k] = get32(p), p += 4;
    p += 4;
    if (version != 1) {
        out->paint = *p++;
        memcpy(out->look_skin, p, GHOST_LOOK), p += GHOST_LOOK;
        memcpy(out->look_paint, p, GHOST_LOOK), p += GHOST_LOOK;
    }
    for (uint32_t i = 0; i < count; i++) get_sample(p, &samples[i]), p += SAMPLE;
    out->lap.samples = samples, out->lap.count = out->lap.room = count;
    return 1;
}

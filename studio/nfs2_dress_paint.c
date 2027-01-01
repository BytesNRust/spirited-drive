/* SPDX-License-Identifier: GPL-3.0-or-later */
/* nfs2_dress.h: what the ground wears: the track's pictures as the road's sides and fences show them, and NFS III's lane lines and High Stakes' kerbs painted on them. */
#include "studio/nfs2_dress_private.h"

#include "formats/fsh.h"
#include "formats/hs_banks.h"
#include "formats/nfs2_place.h"
#include "studio/nfs3.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void mean_of(Picture *p)
{
    long long sum[3] = { 0, 0, 0 }, seen = 0;
    for (size_t i = 0; i < (size_t)p->width * p->height; ++i) {
        if (p->rgba[4 * i + 3] == 0) continue;
        for (int c = 0; c < 3; ++c) sum[c] += p->rgba[4 * i + c];
        ++seen;
    }
    for (int c = 0; c < 3; ++c) p->mean[c] = seen ? (int)(sum[c] / seen) : 0;
}

Picture *nfs2_dress_picture_of(Nfs2Dress *d, unsigned index)
{
    const unsigned count = (unsigned)d->number_count;
    if (index >= 2 * count) return &d->painted[index - 2 * count].picture;
    Picture *p = &d->pictures[index];
    if (p->tried) return p;
    p->tried = 1;
    if (index >= count) {   /* the same picture: its rgba is the first's */
        const Picture *first = nfs2_dress_picture_of(d, index - count);
        p->width = first->width, p->height = first->height, p->rgba = first->rgba;
        memcpy(p->mean, first->mean, sizeof p->mean);
        return p;
    }
    ExchangeError why = {{0}};
    if (!d->load(&d->art, d->numbers[index], &p->width, &p->height, &p->rgba, &why)) return p;
    mean_of(p);
    return p;
}

/* the table index a quad shows; two entries of one picture are one */
static int quad_picture(Nfs2Dress *d, int quad, unsigned *out)
{
    unsigned index = d->quads->quads[quad].texture;
    if (index >= (unsigned)d->number_count) return 0;
    for (unsigned i = 0; i < index; ++i)
        if (d->numbers[i] == d->numbers[index] && (d->turns == NULL || d->turns[i] == d->turns[index])) { index = i; break; }
    if (nfs2_dress_picture_of(d, index)->rgba == NULL) return 0;
    *out = index;
    return 1;
}

int nfs2_dress_ground_picture(void *context, double x, double z, double near_y, double out_x, double out_z, unsigned *out)
{
    Nfs2Dress *d = context;
    int quad;
    double y;
    if (!nfs3_surface_at(d->surface, x + d->start[0], z + d->start[2], near_y + d->start[1], &y, &quad) || !quad_picture(d, quad, out)) return 0;
    const Nfs3Quad *q = &d->quads->quads[quad];
    /* a strip is laid from its inner edge: a picture the quad turns the other way from the road's middle is another, or that side would show it mirrored */
    const int inward = (q->corner[1][0] - q->corner[0][0]) * out_x + (q->corner[1][2] - q->corner[0][2]) * out_z < 0;
    if (!inward) *out += (unsigned)d->number_count;
    Picture *p = nfs2_dress_picture_of(d, *out);
    ++p->worn;
    p->inward = inward;
    p->along += hypot((double)q->corner[2][0] - q->corner[1][0], (double)q->corner[2][2] - q->corner[1][2]);
    if (p->uv == NULL && d->quads->textures != NULL && q->texture < d->quads->texture_count) p->uv = d->quads->textures[q->texture].uv;
    if (p->uv == NULL && d->turns != NULL) p->uv = nfs2_turn_uv(d->turns[q->texture]);
    return 1;
}

int nfs2_dress_wall_picture(void *context, double x, double z, double near_y, unsigned *out, double *height)
{
    Nfs2Dress *d = context;
    int quad;
    if (!nfs3_surface_wall(d->surface, x + d->start[0], z + d->start[2], near_y + d->start[1], WALL_REACH_M, height, &quad)) return 0;
    if (d->rails && hs_board(&d->quads->quads[quad])) return 0;   /* drawn by itself (hs_rails): the ground's wall would cover it */
    if (d->walled != NULL) d->walled[quad] = 1;   /* an NFS II track has walls and no faces to add */
    if (!quad_picture(d, quad, out)) return 0;
    Picture *p = nfs2_dress_picture_of(d, *out);
    if (!p->stands) {
        const Nfs3Quad *q = &d->quads->quads[quad];
        p->stands = 1;
        p->face_uv = d->quads->textures != NULL && q->texture < d->quads->texture_count ? d->quads->textures[q->texture].uv : d->turns != NULL ? nfs2_turn_uv(d->turns[q->texture]) : NULL;
        for (int c = 0; c < 4; ++c) p->face_y[c] = q->corner[c][1];
    }
    return 1;
}

static int line_opaque(const Line *l, uint32_t column, uint32_t row) { return l->bgra[4 * ((size_t)row * l->width + column) + 3] > 128; }

static int painted_line(void *context, double x, double z, double near_y)
{
    Nfs2Dress *d = context;
    int mark;
    double across;
    if (!nfs3_marks_at(d->marks, x + d->start[0], z + d->start[2], near_y + d->start[1], &mark, &across)) return 0;
    const unsigned texture = d->quads->marks[mark].texture;                    /* High Stakes' says the line itself (formats/hs_terrain.h) */
    const unsigned kind = d->quads->textures != NULL ? d->quads->textures[texture].bitmap : texture;
    if (kind >= LINES || d->lines[kind].bgra == NULL) return 0;
    const Line *l = &d->lines[kind];
    const uint32_t column = across < 1 ? (uint32_t)(across * l->width) : l->width - 1;
    for (uint32_t y = 0; y < l->height; ++y)
        if (line_opaque(l, column, y)) return (int)kind + 1;
    return 0;
}

static int kerb_at(Nfs2Dress *d, double x, double z, double near_y)
{
    int quad;
    double y;
    unsigned index;
    if (!nfs3_surface_at(d->surface, x + d->start[0], z + d->start[2], near_y + d->start[1], &y, &quad) || !quad_picture(d, quad, &index)) return 0;
    Picture *p = nfs2_dress_picture_of(d, index);
    if (p->is_kerb == 0) p->is_kerb = nfs2_is_kerb(p->rgba, p->width, p->height) ? 1 : -1;
    if (p->is_kerb < 0) return 0;
    if (d->kerb == NULL) {
        const Nfs3Quad *q = &d->quads->quads[quad];
        const float *uv = d->quads->textures != NULL && q->texture < d->quads->texture_count ? d->quads->textures[q->texture].uv : NULL;
        d->kerb = p, d->kerb_uv_given = uv != NULL;
        if (uv != NULL) memcpy(d->kerb_uv, uv, sizeof d->kerb_uv);
        d->kerb_along_m = hypot((double)q->corner[2][0] - q->corner[1][0], (double)q->corner[2][2] - q->corner[1][2]);
    }
    return 1;
}

/* the lane line at (x, z), else the kerb */
int nfs2_dress_line_mark(void *context, double x, double z, double near_y)
{
    Nfs2Dress *d = context;
    const int line = d->marks != NULL ? painted_line(context, x, z, near_y) : 0;
    return line != 0 || !d->kerbs ? line : kerb_at(d, x, z, near_y) ? KERB_MARK : 0;
}

/* whether the line is painted at all in its row `row`: the gap of a dashed one is not */
static int line_row(const Line *l, uint32_t row)
{
    for (uint32_t x = 0; x < l->width; ++x)
        if (line_opaque(l, x, row)) return 1;
    return 0;
}

/* whether two asphalts are one to the eye */
static int near_colour(const int a[3], const int b[3]) { return abs(a[0] - b[0]) <= SAME_TONE && abs(a[1] - b[1]) <= SAME_TONE && abs(a[2] - b[2]) <= SAME_TONE; }

unsigned nfs2_dress_ground_marked(void *context, unsigned under, const uint8_t paint[TRACK_DRESS_ACROSS])
{
    Nfs2Dress *d = context;
    const int *mean = nfs2_dress_picture_of(d, under)->mean;
    const Picture *bare = nfs2_dress_picture_of(d, under);
    for (int i = 0; i < d->painted_count; ++i) {
        if (!near_colour(d->painted[i].picture.mean, mean) || !track_dress_alike(d->painted[i].paint, paint)) continue;
        const Picture *other = nfs2_dress_picture_of(d, d->painted[i].under);
        if (track_dress_looks_alike(bare->rgba, (int)bare->width, (int)bare->height, other->rgba, (int)other->width, (int)other->height))
            return (unsigned)(2 * d->number_count + i);
    }
    if (d->painted_count >= PAINTED_MOST) return under;
    Painted *made = &d->painted[d->painted_count];
    memcpy(made->picture.mean, nfs2_dress_picture_of(d, under)->mean, sizeof made->picture.mean);
    made->picture.tried = 1;
    made->under = under;
    memcpy(made->paint, paint, TRACK_DRESS_ACROSS);
    return (unsigned)(2 * d->number_count + d->painted_count++);
}

/* whether two of the ground's pictures show the same lane marks: both none, or both alike */
int nfs2_dress_same_marks(void *context, unsigned a, unsigned b)
{
    const Nfs2Dress *d = context;
    const unsigned first = 2 * (unsigned)d->number_count;
    if (a < first || b < first) return a < first && b < first;
    return track_dress_alike(d->painted[a - first].paint, d->painted[b - first].paint);
}

static int times(double length, double each)
{
    const long n = each > 0 ? lround(length / each) : 1;
    return n < 1 ? 1 : n > REPEATS_MOST ? REPEATS_MOST : (int)n;
}

/* the lane marks over a laid picture: across it each place's kind, along it as many of the line's lengths as a segment holds */
static void paint_lines(const Nfs2Dress *d, const uint8_t paint[TRACK_DRESS_ACROSS], uint8_t *rgba)
{
    const int lengths = times(d->segment_m, d->mark_m);
    uint8_t kerb[LAID_WIDTH * LAID_HEIGHT * 4];
    if (d->kerb != NULL)
        track_dress_lay(d->kerb->rgba, (int)d->kerb->width, (int)d->kerb->height, d->kerb_uv_given ? d->kerb_uv : NULL, times(d->segment_m, d->kerb_along_m), 0, kerb, LAID_WIDTH, LAID_HEIGHT);
    for (int y = 0; y < LAID_HEIGHT; ++y)
        for (int x = 0; x < LAID_WIDTH; ++x) {
            const unsigned kind = paint[(LAID_HEIGHT - 1 - y) * TRACK_DRESS_ACROSS / LAID_HEIGHT];   /* the inner edge is at the bottom */
            if (kind == 0) continue;
            if (kind == KERB_MARK) {
                memcpy(rgba + 4 * ((size_t)y * LAID_WIDTH + x), kerb + 4 * ((size_t)y * LAID_WIDTH + x), 4);
                continue;
            }
            const Line *l = &d->lines[kind - 1];
            if (!line_row(l, (uint32_t)((uint64_t)x * (unsigned)lengths * l->height / LAID_WIDTH) % l->height)) continue;
            uint8_t *px = rgba + 4 * ((size_t)y * LAID_WIDTH + x);
            for (int c = 0; c < 3; ++c) px[c] = (uint8_t)l->rgb[c];
            px[3] = 255;
        }
}

/* the FAM's picture of the table's `index` (malloc'd): the disc's laid as the game wants it, its lines over it; a face's, which no ground wears, as it is */
uint8_t *nfs2_dress_laid_of(Nfs2Dress *d, unsigned index, FamPicture *out)
{
    const uint8_t *paint = NULL;
    if (index >= 2 * (unsigned)d->number_count) {
        const Painted *made = &d->painted[index - 2 * (unsigned)d->number_count];
        paint = made->paint, index = made->under;
    }
    const Picture *p = nfs2_dress_picture_of(d, index);
    const int worn = p->worn > 0;
    const uint32_t width = worn ? LAID_WIDTH : p->width, height = worn ? LAID_HEIGHT : p->height;
    uint8_t *rgba = malloc((size_t)4 * width * height);
    if (rgba == NULL) return NULL;
    if (worn) track_dress_lay(p->rgba, (int)p->width, (int)p->height, p->uv, times(d->segment_m, p->along / p->worn), p->inward > 0, rgba, LAID_WIDTH, LAID_HEIGHT);
    else memcpy(rgba, p->rgba, (size_t)4 * width * height);
    if (paint != NULL) paint_lines(d, paint, rgba);
    *out = (FamPicture){ width, height, rgba };
    return rgba;
}

/* the lane marks of the disc, when it has their pictures: without them the road goes without lines */
void nfs2_dress_read_lines(Nfs2Dress *d, const char *disc, const char *effects)
{
    size_t size = 0;
    ExchangeError missing = {{0}};
    uint8_t *file = nfs3_disc_read(disc, effects, &size, &missing);
    const int open = file != NULL && nfs2_pictures_open(&d->line_art, file, size, &missing);
    free(file);
    for (int i = 0; open && i < LINES; ++i) {
        const char name[4] = { 'l', 'i', 'n', (char)('0' + i) };
        uint32_t at;
        FshEntry e;
        if (fsh_find(&d->line_art.fsh, name, &at) != FSH_OK || fsh_entry(&d->line_art.fsh, at, &e) != FSH_OK || e.type != LINE_PICTURE || e.width == 0
            || e.height == 0 || e.payload_size / e.width / 4 < e.height)
            continue;
        Line *l = &d->lines[i];
        *l = (Line){ e.width, e.height, e.payload, { 0 } };
        long long sum[3] = { 0 }, seen = 0;
        for (size_t p = 0; p < (size_t)e.width * e.height; ++p) {
            if (e.payload[4 * p + 3] <= 128) continue;
            for (int c = 0; c < 3; ++c) sum[c] += e.payload[4 * p + 2 - c];
            ++seen;
        }
        for (int c = 0; c < 3; ++c) l->rgb[c] = seen ? (int)(sum[c] / seen) : 0;
    }
}

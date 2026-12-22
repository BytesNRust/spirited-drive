/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/nfs2_dress.h"

#include "formats/chunk.h"
#include "formats/fam_build.h"
#include "formats/fam_spec.h"
#include "formats/fsh.h"
#include "formats/track_dress.h"
#include "studio/nfs3.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BANKS_MOST = 8, SLOTS_MOST = BANKS_MOST * FAM_LETTERS };   /* 8 banks of 3 pictures at every size: what FAM.FILE_SIZE holds beside a horizon */

typedef struct {
    uint32_t width, height;
    uint8_t *rgba;   /* NULL: not read yet, or the .QFS lacks it (tried) */
    int tried, mean[3];
} Picture;

struct Nfs2Dress {
    const Nfs3Frd *quads;
    const Nfs3Surface *surface;
    const double *start;
    uint16_t *numbers;   /* the .COL's texture table */
    int number_count;
    Nfs2Pictures art;
    Picture *pictures;   /* by the table's index */
    unsigned slots[SLOTS_MOST];   /* table indices */
    int slot_count;
};

static Picture *picture_of(Nfs2Dress *d, unsigned index)
{
    Picture *p = &d->pictures[index];
    if (p->tried) return p;
    p->tried = 1;
    ExchangeError why = {{0}};
    if (!nfs2_picture(&d->art, d->numbers[index], &p->width, &p->height, &p->rgba, &why)) return p;
    long long sum[3] = { 0, 0, 0 }, seen = 0;
    for (size_t i = 0; i < (size_t)p->width * p->height; ++i) {
        if (p->rgba[4 * i + 3] == 0) continue;
        for (int c = 0; c < 3; ++c) sum[c] += p->rgba[4 * i + c];
        ++seen;
    }
    for (int c = 0; c < 3; ++c) p->mean[c] = seen ? (int)(sum[c] / seen) : 0;
    return p;
}

/* the table index the ground shows; two entries of one picture are one */
static int ground_picture(void *context, double x, double z, double near_y, unsigned *out)
{
    Nfs2Dress *d = context;
    int quad;
    double y;
    if (!nfs3_surface_at(d->surface, x + d->start[0], z + d->start[2], near_y + d->start[1], &y, &quad)) return 0;
    unsigned index = d->quads->quads[quad].texture;
    if (index >= (unsigned)d->number_count) return 0;
    for (unsigned i = 0; i < index; ++i)
        if (d->numbers[i] == d->numbers[index]) { index = i; break; }
    if (picture_of(d, index)->rgba == NULL) return 0;
    *out = index;
    return 1;
}

static void ground_colour(void *context, unsigned index, int rgb[3])
{
    memcpy(rgb, picture_of(context, index)->mean, 3 * sizeof *rgb);
}

static int dress_tri(void *context, uint8_t *tri, size_t size, ExchangeError *err)
{
    Nfs2Dress *d = context;
    const TrackDressGround ground = { ground_picture, ground_colour, d };
    return track_dress(tri, size, &ground, SLOTS_MOST, d->slots, &d->slot_count, err);
}

/* the donor's sky ("horz" under its "!pal") as RGBA (malloc'd) */
static int donor_horizon(const uint8_t *fam, size_t size, FamPicture *out, int16_t place[4], uint8_t **rgba)
{
    Chunk root, child;
    Fsh fsh;
    FshEntry pal, pic;
    uint32_t i;
    uint8_t rgb[768];
    *rgba = NULL;
    if (chunk_open(&root, fam, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_HORIZON, &child) != CHUNK_OK || chunk_bitmaps(&child, &fsh) != FSH_OK
        || fsh_find(&fsh, "!pal", &i) != FSH_OK || fsh_entry(&fsh, i, &pal) != FSH_OK || fsh_palette_rgb(&pal, rgb) != FSH_OK
        || fsh_find(&fsh, "horz", &i) != FSH_OK || fsh_entry(&fsh, i, &pic) != FSH_OK || pic.width == 0 || pic.height == 0
        || pic.payload_size / pic.width < pic.height)
        return 0;
    const size_t n = (size_t)pic.width * pic.height;
    if ((*rgba = malloc(4 * n)) == NULL) return 0;
    for (size_t p = 0; p < n; ++p) {
        memcpy(*rgba + 4 * p, rgb + 3 * pic.payload[p], 3);
        (*rgba)[4 * p + 3] = pic.payload[p] == FAM_TRANSPARENT ? 0 : 255;
    }
    *out = (FamPicture){ pic.width, pic.height, *rgba };
    memcpy(place, pic.misc, 4 * sizeof *place);
    return 1;
}

static int dress_fam(void *context, const uint8_t *donor, size_t donor_size, uint8_t **out, size_t *out_size, ExchangeError *err)
{
    Nfs2Dress *d = context;
    FamPicture terrain[SLOTS_MOST], horizon;
    uint8_t *sky = NULL;
    int16_t place[4];
    if (!donor_horizon(donor, donor_size, &horizon, place, &sky)) return exchange_fail(err, "the donor's FAM has no horizon to keep"), 0;
    for (int i = 0; i < d->slot_count; ++i) {
        const Picture *p = picture_of(d, d->slots[i]);
        terrain[i] = (FamPicture){ p->width, p->height, p->rgba };
    }
    FamSource src = { .terrain = terrain, .terrain_count = (size_t)d->slot_count / FAM_LETTERS, .horizon = &horizon, .per_letter = 1 };
    memcpy(src.horizon_place, place, sizeof src.horizon_place);
    const int ok = fam_build(&src, out, out_size, err);
    free(sky);
    return ok;
}

TrackNewDress nfs2_dress_callbacks(Nfs2Dress *d) { return (TrackNewDress){ dress_tri, dress_fam, d }; }

void nfs2_dress_free(Nfs2Dress *d)
{
    if (d == NULL) return;
    for (int i = 0; d->pictures != NULL && i < d->number_count; ++i) free(d->pictures[i].rgba);
    free(d->pictures);
    free(d->numbers);
    nfs2_pictures_free(&d->art);
    free(d);
}

Nfs2Dress *nfs2_dress_new(const char *disc, int number, const Nfs3Frd *quads, const Nfs3Surface *surface, const double *start, int *absent, ExchangeError *err)
{
    *absent = 0;
    char col_rel[64], qfs_rel[64];
    snprintf(col_rel, sizeof col_rel, "GAMEDATA/TRACKS/SE/TR%02d.COL", number);
    snprintf(qfs_rel, sizeof qfs_rel, "GAMEDATA/TRACKS/PC/TR%02d0.QFS", number);
    size_t col_size = 0, qfs_size = 0;
    ExchangeError missing = {{0}};
    uint8_t *qfs = nfs3_disc_read(disc, qfs_rel, &qfs_size, &missing);
    if (qfs == NULL) return *absent = 1, NULL;
    uint8_t *col = nfs3_disc_read(disc, col_rel, &col_size, err);
    Nfs2Dress *d = col != NULL ? calloc(1, sizeof *d) : NULL;
    int ok = d != NULL;
    if (col != NULL && !ok) exchange_fail(err, "out of memory");
    if (ok) {
        d->quads = quads, d->surface = surface, d->start = start;
        ok = nfs2_col_textures(col, col_size, &d->numbers, &d->number_count, err) && nfs2_pictures_open(&d->art, qfs, qfs_size, err);
    }
    if (ok && (d->pictures = calloc((size_t)d->number_count, sizeof *d->pictures)) == NULL) ok = 0, exchange_fail(err, "out of memory");
    free(col);
    free(qfs);
    if (!ok) nfs2_dress_free(d), d = NULL;
    return d;
}

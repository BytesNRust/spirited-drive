/* What a circuit piece imported from a made-up NFS II or III disc must show: its ground raised to the disc's and in the disc's picture. */
#ifndef TNFS_TEST_DISC_TRACK_CHECKS_H
#define TNFS_TEST_DISC_TRACK_CHECKS_H

#include "formats/chunk.h"
#include "formats/fam_spec.h"
#include "formats/fsh.h"
#include "formats/tri.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* the made-up disc's one ground picture is of this colour, with a stripe of STRIPE_RGB running up it from column STRIPE_FROM to before STRIPE_TO of its 64:
 * along the road, as the disc's quads lie */
static const uint8_t GROUND_RGB[3] = { 252, 0, 252 };
static const uint8_t STRIPE_RGB[3] = { 252, 0, 0 };
enum { STRIPE_FROM = 8, STRIPE_TO = 24 };

static int near_rgb(const uint8_t *got, const uint8_t want[3])
{
    for (int c = 0; c < 3; ++c)
        if (abs(got[c] - want[c]) > 8) return 0;
    return 1;
}

/* whether the stripe runs along the picture's rows, as the game lays a picture's width along the road */
static int check_turned(const FshEntry *pic, const uint8_t rgb[768])
{
    int striped = 0;
    for (int y = 0; y < pic->height; ++y) {
        const uint8_t *row = pic->payload + (size_t)y * pic->width;
        const int stripe = near_rgb(rgb + 3 * row[0], STRIPE_RGB);
        for (int x = 1; x < pic->width; ++x)
            if (near_rgb(rgb + 3 * row[x], STRIPE_RGB) != stripe) return fprintf(stderr, "row %d of the ground's picture is not one colour\n", y), 0;
        striped += stripe;
    }
    if (striped * 5 < pic->height || striped * 3 > pic->height) fprintf(stderr, "the stripe takes %d rows of %d\n", striped, pic->height);
    return striped * 5 >= pic->height && striped * 3 <= pic->height;
}

/* whether the first row's points beyond the road's edges stand 5 m up, on that ground */
static int check_raised(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    static uint8_t file[1 << 22];
    const size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    Tri tri;
    TriSegment s;
    if (tri_open(&tri, file, size) != TRI_OK || tri_segment(&tri, 0, &s) != TRI_OK) return 0;
    int raised = 1;
    for (int side = 0; side < 2; ++side) {
        const TriPoint *p = side ? s.rows[0].left : s.rows[0].right;
        double y = s.rows[0].middle.y / 128.0;
        for (int k = 0; k < 5; ++k) {
            y += p[k].y / 128.0;
            if (k > 0 && fabs(y - 5) > 0.1) fprintf(stderr, "side %d point %d stands at %.2f\n", side, k, y), raised = 0;
        }
    }
    return raised;
}

/* whether the FAM's first terrain picture is the ground's */
static int check_dressed(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    static uint8_t file[1 << 22];
    const size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    Chunk root, terrain, bank;
    Fsh fsh;
    FshEntry pal, pic;
    uint32_t i;
    uint8_t rgb[768];
    if (chunk_open(&root, file, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_TERRAIN, &terrain) != CHUNK_OK || chunk_child(&terrain, 0, &bank) != CHUNK_OK
        || chunk_bitmaps(&bank, &fsh) != FSH_OK || fsh_find(&fsh, "!pal", &i) != FSH_OK || fsh_entry(&fsh, i, &pal) != FSH_OK
        || fsh_palette_rgb(&pal, rgb) != FSH_OK || fsh_find(&fsh, "A000", &i) != FSH_OK || fsh_entry(&fsh, i, &pic) != FSH_OK)
        return 0;
    if (!near_rgb(rgb + 3 * pic.payload[0], GROUND_RGB) || !check_turned(&pic, rgb)) return 0;
    Chunk horizon;
    if (chunk_child(&root, FAM_CHILD_HORIZON, &horizon) != CHUNK_OK || chunk_bitmaps(&horizon, &fsh) != FSH_OK || fsh_find(&fsh, "horz", &i) != FSH_OK
        || fsh_entry(&fsh, i, &pic) != FSH_OK)
        return 0;
    return pic.misc[1] > 0;   /* the donor's sky stays above the horizon line */
}

#endif

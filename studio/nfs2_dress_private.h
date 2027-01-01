/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What nfs2_dress.c (the dresser), nfs2_dress_paint.c (the ground's pictures and lane lines) and nfs2_dress_sky.c (the tracks' horizons) share. */
#ifndef TNFS_NFS2_DRESS_PRIVATE_H
#define TNFS_NFS2_DRESS_PRIVATE_H

#include "studio/nfs2_dress.h"

#include "formats/fam_build.h"
#include "formats/fam_image.h"
#include "formats/fam_spec.h"
#include "formats/nfs2_objects.h"
#include "formats/nfs2_pick.h"
#include "formats/nfs3_marks.h"
#include "formats/nfs3_sky.h"
#include "formats/track_dress.h"

enum {
    BANKS_MOST = 46, SLOTS_MOST = BANKS_MOST * FAM_LETTERS,   /* banks of 3 ground pictures: with the fences two, the 48 the game reads (TRACK_TEXTURE_IDS) */
    MODELS_MOST = 2048,  /* PIECE.OBJECTS */
    FENCE_BANK = 10, BANKS_FENCED = BANKS_MOST + 2,   /* the fence byte's slots 0..3 are bank 10's C and bank 11's A, B, C */
    BILLBOARDS_MOST = 24, BILLBOARD_SIDE = 64, TREE_SIDE = 128,
    LINES = 10, KERB_MARK = LINES + 1, PAINTED_MOST = 512, LAID_WIDTH = 128, LAID_HEIGHT = 256, REPEATS_MOST = 8, SAME_TONE = 24,   /* NFS III's lane marks "lin0".."lin9"; the ground's pictures made with them */
    LINE_PICTURE = 0x7d,   /* 32 bits a pixel: blue, green, red, alpha */
    /* the track's own horizon, half a turn from left to right */
    SKY_WIDTH = NFS3_SKY_WIDTH, SKY_HEIGHT = NFS3_SKY_HEIGHT,
};

#define PI 3.14159265358979323846
#define HS_KERB_M 2.0      /* High Stakes' posts, signs and bushes stand this far inside the verges as ours are: its own edge line is 4.6 m out */
#define WALL_REACH_M 2.5   /* how near the fence's place a face of the disc stands to be it */

typedef struct {
    uint8_t *pair;
    size_t len;
} Model;

typedef struct {
    FamPicture picture;
    uint8_t *owned;
    int width_px, height_px;   /* the size it stands in the world, track_scenery's */
} Billboard;

typedef struct {
    uint32_t width, height;
    uint8_t *rgba;   /* NULL: not read yet, or the .QFS lacks it (tried) */
    int tried, mean[3];
    int is_kerb;   /* 0: not asked; 1, -1 */
    /* how the ground's polygons wear it */
    int worn, inward;          /* asked for this many times; whether corner 0 to 1 runs towards the road */
    double along;              /* their lengths along the road, summed */
    const float *uv;           /* their corners' places in it; NULL: the whole picture */
    /* how a fence's face wears it (formats/track_dress.h, track_dress_stand) */
    int stands;                /* seen on a face */
    const float *face_uv;
    double face_y[4];
} Picture;

/* a ground's picture with lane marks laid over it */
typedef struct {
    unsigned under;
    uint8_t paint[TRACK_DRESS_ACROSS];
    Picture picture;
} Painted;

typedef struct {
    uint32_t width, height;
    const uint8_t *bgra;   /* NULL: the disc lacks it */
    int rgb[3];            /* its opaque pixels' mean */
} Line;

struct Nfs2Dress {
    int lit;   /* the land has baked light (NFS III) */
    const Nfs3Frd *quads;
    const Nfs3Surface *surface;
    const double *start;
    uint16_t *numbers;   /* the .COL's texture table */
    uint8_t *turns;      /* how each of its pictures lies (NFS II; NULL in NFS III, whose records say it in u, v) */
    int number_count;
    Nfs2Pictures art;
    double segment_m, mark_m;   /* the game's segment and the disc's lane mark, along the road */
    double kerb_m;      /* an object may stand this far inside the verges */
    double under_m;     /* what stands lower than this over the road is left out; 0: NFS2_UNDER_M */
    double median_m;    /* and this near the road's middle, on a median; 0: none does */
    int solid_median;   /* High Stakes: the median's pillars stop the car */
    uint16_t *median;   /* one a road node, the solid strip (nfs2_median_strip); NULL: none */
    int median_nodes;
    uint8_t *sky;   /* the track's own horizon, SKY_WIDTH x SKY_HEIGHT RGBA; NULL: the donor's sky stays */
    int (*load)(const Nfs2Pictures *, unsigned, uint32_t *, uint32_t *, uint8_t **, ExchangeError *);   /* a table number's picture */
    Picture *pictures;   /* by the table's index, then each again as the outward side wears it (ground_picture) */
    Painted *painted;    /* their numbers follow the pictures' */
    int painted_count;
    Nfs3Marks *marks;    /* NULL: none to paint */
    Nfs2Pictures line_art;
    Line lines[LINES];
    int kerbs;   /* High Stakes: a kerb narrower than its strip is painted on it, as a lane mark is */
    const Picture *kerb;   /* the first kerb found, and the length of its quad along the road */
    float kerb_uv[8];
    int kerb_uv_given;
    double kerb_along_m;
    unsigned slots[SLOTS_MOST];   /* table indices */
    int slot_count;
    TrackDressFences fences;
    Nfs2Objects objects;
    uint8_t *walled;   /* NFS III and High Stakes: one a quad, those the ground's walls and fences show */
    int rails;   /* High Stakes: the fences the ground does not show are objects, made once the ground is dressed */
    int ceilings;      /* High Stakes: the faces seen from below are dressed too */
    Nfs2Pick pick;
    Model models[MODELS_MOST];
    Billboard billboards[BILLBOARDS_MOST];
    int model_count, billboard_count, models_fit;
    int *kind_picture;   /* a kind's place: a billboard's n, a model's -1 - n; INT16_MIN: not built */
};

Picture *nfs2_dress_picture_of(Nfs2Dress *d, unsigned index);
int nfs2_dress_ground_picture(void *context, double x, double z, double near_y, double out_x, double out_z, unsigned *out);
int nfs2_dress_wall_picture(void *context, double x, double z, double near_y, unsigned *out, double *height);
int nfs2_dress_line_mark(void *context, double x, double z, double near_y);
unsigned nfs2_dress_ground_marked(void *context, unsigned under, const uint8_t paint[TRACK_DRESS_ACROSS]);
int nfs2_dress_same_marks(void *context, unsigned a, unsigned b);
uint8_t *nfs2_dress_laid_of(Nfs2Dress *d, unsigned index, FamPicture *out);
void nfs2_dress_read_lines(Nfs2Dress *d, const char *disc, const char *effects);

/* the track's own horizon (malloc'd, SKY_WIDTH x SKY_HEIGHT RGBA): NFS II's, NFS III's and High Stakes'; NULL when the disc lacks it */
uint8_t *nfs2_dress_own_sky(const Nfs2Pictures *art, const char *disc, int number);
uint8_t *nfs2_dress_nfs3_sky(const Nfs2Pictures *art, const char *disc, int number);
uint8_t *nfs2_dress_hs_sky(const char *disc, const char *track);

#endif

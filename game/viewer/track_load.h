/* A track read for the viewers (`--track`, `--drive`): its TRI and FAM, the art, the sky's INFO, the scenery's objects
 * and models, loaded from the data root (track_load.c). */
#ifndef TNFS_TRACK_LOAD_H
#define TNFS_TRACK_LOAD_H

#include "game/platform/overlay.h"
#include "game/race/race_palette.h"
#include "game/race/track_art.h"
#include "game/race/track_fam.h"
#include "game/race/track_info.h"
#include "game/race/track_objects.h"
#include "viewer/model_view.h"


enum {
    SCREEN_W = 640,
    SCREEN_H = 480,
    DRAW_SEGMENTS = 40,   /* segments ahead of the camera */
    STRIPS = 10,          /* 5 on each side of the centre */
    SKY_COLOUR = 0,
    TRACK_MODELS = 1024    /* 005150f0, 0x138 bytes each; the CD's tracks use 30 */
};

enum { CAR_AHEAD = 2 };

typedef struct {
    uint8_t *tri_file;
    /* port (portal_both): the list of the scenery the cars and the police read is the file's own; `tri` (the picture's) has the portals' second faces added. tri_plain is the file as it came (NULL when
     * nothing was added: then `tri` is both), scenery_map the plain index of each record of `tri` (portal_faces.h) */
    uint8_t *tri_plain_file;
    Tri tri_plain;
    uint16_t scenery_map[TRI_SCENERY_MAX];
    uint8_t *fam_file;
    Tri tri;
    Chunk fam;
    TrackArt art;
    TrackObject *objects;   /* one per scenery record */
    uint32_t object_count;
    TrackInfo info;
    RacePaletteTint tint;   /* 0050b774: 0043a370's 004471ac for the time of day */
    ViewModel models[TRACK_MODELS];
    int model_ok[TRACK_MODELS];
    uint8_t *car_file;      /* TNFS_CAR=NAME: CARFAMS/NAME.CFM parked ahead */
    ViewModel car[2];       /* high and low detail */
    int car_ok;
    int reversed;           /* port: the circuit runs the other way round (tri_reverse.h) */
} Track;

/* the TRI the race (the cars, the police, the knocked-over bytes) is started on: the picture's, or the file as it came where portals were added */
const Tri *track_cars_tri(const Track *t);

/* The track `name` with 004510e8's art and 0043a370's sky for `look`; 0 and a message when a file is missing. */
int track_viewer_load(Track *t, const char *data_root, const char *name, const TrackFamInputs *look);

/* port: a CFM parked ahead on the track (TNFS_CAR=NAME). */
void track_viewer_load_car(Track *t, const char *data_root, const char *name);

/* port (the light effects' alternative sky): the PC's morning / evening sky of `name` (its _T01 FAM's 'horz', in `horizon`, pointing into *file, which the
 * caller frees; `palette` the colours its texels have as the race shows that art, `info` the INFO of the time of day 0, whose ring the sky is
 * drawn with). 0 and no file when the CD holds none. */
int track_viewer_pc_sky(const char *data_root, const char *name, TrackInfo *info, FshEntry *horizon, uint8_t palette[768], uint8_t **file);

void track_viewer_free(Track *t);

/* port: --drive without the menus has no setup to give 004fa0ec: whether the CD holds no FAM for `look`. */
int track_viewer_fam_missing(const char *data_root, const char *name, const TrackFamInputs *look);

/* SIMDATA/`dir`/`name` with the first of `suffixes` the CD holds (NULL ends them); NULL and a message without. */
uint8_t *track_viewer_read_any(const char *data_root, const char *dir, const char *name, const char *const *suffixes,
                               size_t *size);

/* A PPM of `pixels` (w x h) through the palette `rgb`. */
/* a composed frame: each pixel through the palette its mask picks (mask NULL: rgb alone) */
typedef struct {
    const uint8_t *pixels, *mask, *rgb, *world, *half, *lit, *colours;
    int width, height, colour_count;
    const PlatformOverlay *overlay;   /* port (#417): blended over the palette's pixels; NULL: none */
} ViewerImage;
/* `run` pixels from `at` as RGB24 */
void track_viewer_image_rgb(const ViewerImage *im, int at, int run, uint8_t *out);
/* `im` as a PPM file */
int track_viewer_write_ppm_image(const char *path, const ViewerImage *im);
int track_viewer_write_ppm(const char *path, const uint8_t *pixels, int w, int h, const uint8_t *rgb);
/* The same where the pixels `world` marks go through `world_rgb` (768 bytes) and the others through `rgb`. */
int track_viewer_write_ppm_split(const char *path, const uint8_t *pixels, int w, int h, const uint8_t *rgb, const uint8_t *world_rgb,
                                 const uint8_t *half_rgb, const uint8_t *lit_rgb, const uint8_t *mask,   /* mask 3: `lit_rgb` (NULL: `rgb`) */
                                 const uint8_t *colour_rgb, int colours);   /* mask 4 + k: the k-th of `colours` palettes of 768 bytes in `colour_rgb` (past them: mask 3's) */

#endif

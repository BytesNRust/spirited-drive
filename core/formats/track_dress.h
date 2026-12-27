/* A generated track's ground dressed with the pictures of the ground it was made over: each of a segment's ten terrain strips (formats/tri.h, texture[]) takes
 * the picture that most of its rows stand on, or, with no ground under it, that of the strip inward of it on its side. The TRI's texture bytes then number the
 * slots of the list given back (formats/fam_build.h per_letter: slot n * 3 + letter), and the donor's fences are taken away (they would show pictures the new
 * FAM does not have); where the ground has a face standing by the road's side, a fence with its picture takes its place,
 * or, past a fence's height and along enough of the road, the ground itself stands up as a wall. */
#ifndef TNFS_TRACK_DRESS_H
#define TNFS_TRACK_DRESS_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { TRACK_DRESS_ACROSS = 128 };   /* the places across a strip a lane mark can take, from its inner edge */

enum { TRACK_DRESS_LEAST = 6 };   /* two banks of three: the game takes a stage with fewer for a circuit */

typedef struct {
    /* 1 and the picture the ground at (x, z), the height nearest near_y, shows; 0 when there is no ground there. (out_x, out_z) points from the
     * road outwards along the strip asked for */
    int (*picture)(void *context, double x, double z, double near_y, double out_x, double out_z, unsigned *picture);
    /* the picture's mean colour, for the ones that are left out */
    void (*colour)(void *context, unsigned picture, int rgb[3]);
    void *context;
    /* 1 when a face stands at (x, z) about near_y: its picture and height in metres; NULL: no fences */
    int (*wall)(void *context, double x, double z, double near_y, unsigned *picture, double *height_m);
    /* the kind (1..255) of the lane mark painted at (x, z) about near_y, 0 with none; NULL: none */
    int (*mark)(void *context, double x, double z, double near_y);
    /* the picture `picture` with the marks of `paint` (a kind or 0 at each place across) laid over it: the same number for the same two */
    unsigned (*marked)(void *context, unsigned picture, const uint8_t paint[TRACK_DRESS_ACROSS]);
    /* 1 when the two pictures show the same lane marks: a picture left out takes one of those first; NULL: colour alone */
    int (*same_marks)(void *context, unsigned a, unsigned b);
} TrackDressGround;

/* whether two paints are near enough to share a picture: each painted place of one has the other's same line within two places */
int track_dress_alike(const uint8_t a[TRACK_DRESS_ACROSS], const uint8_t b[TRACK_DRESS_ACROSS]);

/* whether two ground pictures (RGBA) have the same pattern, their tone aside: two asphalts yes, an asphalt and a start line's checker no */
int track_dress_looks_alike(const uint8_t *a, int aw, int ah, const uint8_t *b, int bw, int bh);

/* `src` (sw x sh RGBA), a disc's ground picture, as the game wants it in `out` (w x h): the disc's lies on its quad with u from corner 0 to 1, across the
 * road, and v from corner 1 to 2; the game's with its width along the road and the strip's inner edge at the bottom. It comes `repeats` times along.
 * uv: the quad's corners' places in the picture, NULL for the whole picture; `inward`: corner 0 to 1 runs towards the road */
void track_dress_lay(const uint8_t *src, int sw, int sh, const float uv[8], int repeats, int inward, uint8_t *out, int w, int h);

/* `src` (sw x sh RGBA), a face's picture, turned by quarters so that the face's top is the picture's: `y` the heights of its quad's corners, `uv` their places in the picture (NULL: the whole
 * picture). `out` holds sw x sh; `w` and `h` its sides (swapped by a quarter turn) */
void track_dress_stand(const uint8_t *src, uint32_t sw, uint32_t sh, const float uv[8], const double y[4], uint8_t *out, uint32_t *w, uint32_t *h);

enum { TRACK_DRESS_FENCES = 4 };   /* the fence byte's slots 0..3: FAM banks 10 (letter C) and 11 (A, B, C) */

typedef struct {
    unsigned picture[TRACK_DRESS_FENCES];   /* the pictures of the fences, by the fence byte's slot */
    int count;
} TrackDressFences;

/* Dresses `tri` in place with at most `max` pictures (a multiple of 3, at least TRACK_DRESS_LEAST), the most used (the road's counting for more than the land's);
 * a strip of another takes the nearest in colour, of those with its lane marks when some are; a side with no ground at all, the most used. pictures[] (room for `max`) gets the slots, *count of them (a multiple of 3, at least TRACK_DRESS_LEAST: the last
 * ones repeat when the ground has fewer). `fences` (may be NULL: none are made) gets the pictures of the
 * fences set. 0 with err when the TRI cannot be read or there is no ground anywhere. */
int track_dress(uint8_t *tri, size_t size, const TrackDressGround *ground, int max, unsigned *pictures, int *count, TrackDressFences *fences,
                ExchangeError *err);

/* for a track with fences and more ground than 30 slots: the ground's slots 30 on move past the fences' (30..35) */
void track_dress_leave_fences(uint8_t *tri, size_t size);

/* The light file of a made track (game/race/track_light_track.h) from a disc's baked light: for each node a `paint` line darkening each point of its row by what
 * `light` says there (0..255, 255 as the picture is; -1 no ground), for dawn, day and dusk (the night keeps ours). `stem`: the track's. Malloc'd text, NULL when
 * the TRI cannot be read, memory runs out or nothing is shaded. */
char *track_dress_light(const uint8_t *tri, size_t size, const char *stem, int (*light)(void *context, double x, double z, double near_y), void *context);

#endif

/* The band's selection (light_band.h): a stretch of nodes by a run of the band's rows, and what Copy, Paste and Delete do with it in the track's light file. Copy takes the values the cells show without
 * the tunnels' looks (rows, brightness and paint lines applied), Paste writes `paint` offsets that leave the same values, Delete takes the paint and the `rows` lines out of the cells, so they show the
 * game's made light under its brightness lines. Pure C, no window. */
#ifndef TNFS_EDITOR_LIGHT_CLIP_H
#define TNFS_EDITOR_LIGHT_CLIP_H

#include "light_track.h"

typedef struct {
    unsigned from, to;   /* nodes, both in */
    int r0, r1;          /* the band's rows from the top, both in */
} LightSel;

typedef struct {
    unsigned nodes;          /* 0: nothing copied */
    int r0, r1;              /* the rows they were copied from, and are pasted to */
    unsigned char *value;    /* nodes * LT_POINTS, by point */
} LightClip;

/* `made` is nodes * LT_POINTS bytes, as light_band_cells takes it. `c` is empty ({ 0 }) or holds an earlier copy. 1, or 0 when out of memory or the stretch is not on the road; `c` is then empty. */
int light_clip_copy(LightClip *c, const LightTrack *f, int time, const unsigned char *made, unsigned nodes, const LightSel *s);
void light_clip_free(LightClip *c);
/* how many of the copy's nodes land from node `at`: all of them on a circuit (it goes on across node 0), on a stage those before its end */
unsigned light_clip_lands(const LightClip *c, unsigned at, unsigned nodes, int circuit);
/* both: 1, or 0 with `why`, the file as it was */
int light_clip_paste(LightTrack *f, int time, const unsigned char *made, unsigned nodes, const LightClip *c, unsigned at, int circuit, char *why, size_t cap);
int light_clip_delete(LightTrack *f, int time, const unsigned char *made, unsigned nodes, const LightSel *s, char *why, size_t cap);

#endif

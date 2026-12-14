/* The brush of the light band (light_band.h): a stroke over its cells, and the offsets it leaves for the track file's `paint` lines. A stroke starts at the file as it is, gives each cell it passes over its
 * strength once however long it stays there, and is read back node by node. Pure C, no window. */
#ifndef TNFS_EDITOR_LIGHT_BRUSH_H
#define TNFS_EDITOR_LIGHT_BRUSH_H

#include "light_track.h"

enum { LIGHT_BRUSH_LIGHTEN, LIGHT_BRUSH_DARKEN, LIGHT_BRUSH_FLATTEN, LIGHT_BRUSH_ERASE };

typedef struct {
    int tool;       /* LIGHT_BRUSH_* */
    int strength;   /* lighten and darken: the levels a stroke gives at its centre */
    int value;      /* flatten: the light the cells are taken to, 0..255 */
    int nodes;      /* the radius along the road: 0 the node under the mouse alone */
    int points;     /* the radius across the road, in rows of the band */
    int soft;       /* the strength falls towards the edge; else the same over the whole brush */
} LightBrush;

typedef struct {
    LightBrush brush;
    unsigned nodes;
    unsigned char *base;    /* the cells without their paint: nodes * LT_POINTS, as the other arrays */
    int *before;            /* the offsets the file had when the stroke began */
    float *weight;          /* how much of the brush's strength reached each cell, 0..1 */
    long last_node;         /* of the last dab; -1 before the first */
    int last_row;
} LightStroke;

/* `made` as light_band_cells takes it; 0 out of memory. */
int light_stroke_begin(LightStroke *s, const LightBrush *b, const LightTrack *f, int time, const unsigned char *made, unsigned nodes);
/* the brush moved to `node` and `row` (0..LT_POINTS-1, the band's rows from the top), dabbing all the way from where it was; 1 when a node's offsets may have changed, lo..hi those */
int light_stroke_to(LightStroke *s, unsigned node, int row, unsigned *lo, unsigned *hi);
/* the offsets of a node's 11 points, by point */
void light_stroke_offsets(const LightStroke *s, unsigned node, int out[LT_POINTS]);
void light_stroke_end(LightStroke *s);

#endif

/* The brush of the light band (light_band.h): a stroke over its cells, and the offsets it leaves for the track file's `paint` lines. A stroke starts at the file as it is, gives each cell it passes over its
 * strength once however long it stays there, and is read back node by node. Pure C, no window. */
#ifndef TNFS_EDITOR_LIGHT_BRUSH_H
#define TNFS_EDITOR_LIGHT_BRUSH_H

#include "light_track.h"

enum { LIGHT_BRUSH_LIGHTEN, LIGHT_BRUSH_DARKEN, LIGHT_BRUSH_FLATTEN, LIGHT_BRUSH_ERASE, LIGHT_BRUSH_SMOOTH };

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
/* the nodes and the band's rows a dab at `node` and `row` reaches, inside the road: n0..n1, r0..r1 */
void light_brush_footprint(const LightBrush *b, unsigned node, int row, unsigned nodes, unsigned *n0, unsigned *n1, int *r0, int *r1);

/* A change's gesture: 0 stands alone; changes with the same one (the keys typed in one field, a slider's drag) are one entry; LIGHT_UNDO_JOIN joins the entry before, whatever it is. */
#define LIGHT_UNDO_JOIN 0xffffffffu

/* The changes that can be undone (the brush's strokes and the lists' edits), newest last; past LIGHT_UNDO_MAX the oldest goes. */
enum { LIGHT_UNDO_MAX = 32 };
typedef struct {
    int time, n;              /* the moment painted and its nodes the stroke changed */
    LightTrackPaint *was;     /* their offsets before it */
    char *before, *after;     /* the file as text either side of the stroke */
    size_t before_size;
    unsigned gesture;         /* a list's edit (no `was`): the gesture that made it, while it may still grow */
} LightUndoStroke;
typedef struct {
    LightUndoStroke stroke[LIGHT_UNDO_MAX];
    int count;
    int redo;                 /* the entries undone, kept after the `count` done ones until the next change */
} LightUndo;

/* Keeps the stroke `s` over `time`, whose lines are already in `file`; `before` is the file as light_track_format gave it when the stroke began, and is the history's from here (freed when the stroke
 * changed nothing). */
void light_undo_push(LightUndo *u, const LightStroke *s, int time, char *before, size_t before_size, const LightTrack *file);
/* Keeps a change of the lists already in `file`; `before` (the file as light_track_format gave it before the change) is the history's from here. */
void light_undo_keep(LightUndo *u, char *before, size_t before_size, const LightTrack *file, unsigned gesture);
/* The gesture is over: the newest entry takes no more. */
void light_undo_seal(LightUndo *u);
/* Takes the newest entry out of `file`: the text it had before the stroke, byte for byte, when nothing else changed since, else the stroke's nodes back to their offsets. 1, or 0 with `why`
 * (nothing to undo). */
int light_undo_pop(LightUndo *u, LightTrack *file, char *why, size_t cap);
/* Makes the entry last taken out again: the text the file had with it, byte for byte. 1, or 0 with `why` (nothing to redo). A new change drops what was undone. */
int light_undo_redo(LightUndo *u, LightTrack *file, char *why, size_t cap);
void light_undo_clear(LightUndo *u);

#endif

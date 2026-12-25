/* The app's control points and road keys: sides, fences, bank and lanes. app.h includes this at its end. */
#ifndef TNFS_TRACK_EDITOR_APP_ROAD_H
#define TNFS_TRACK_EDITOR_APP_ROAD_H

#include "app.h"

/* Points: a new point after the last one, along the last segment; one after the selected point, midway to the next (or after the last);
 * the selected point removed (a trace keeps TRACE_POINTS_MIN points). Each sets the status when it refuses. */
void app_add_point(App *a);
void app_insert_point(App *a);
/* a point put in at fraction `frac` (APP_INSERT_MARGIN .. 1 - APP_INSERT_MARGIN) of the way from point `seg` to the next, on the curve (its height there), and selected; 1 when it was, 0
 * with the reason in the status (off the road, too near a point, or no room) */
#define APP_INSERT_MARGIN 0.02
int app_insert_point_at(App *a, int seg, double frac);
/* the strip's click on the profile remembers its place; Insert point here puts a point there (app_insert_point_at) and forgets it */
void app_profile_place(App *a, int seg, double frac);
int app_insert_here(App *a);
void app_remove_point(App *a);
/* A control point's height in metres above the start (the Points table's "h"; dep95): kept to a tenth of a metre and inside +-TRACE_HEIGHT_MAX_M. An unsaved change when it
 * changes anything; a project with a height is written as trace.json version 5. */
void app_set_point_height(App *a, int point, double metres);
/* The road width key of a control point (the Points table's "width (m)"): set it (clamped to the road's range and to a quarter of a metre), or clear it so
 * the point inherits again. Either is an unsaved change when it changes anything. */
void app_set_point_width(App *a, int point, double metres);
void app_clear_point_width(App *a, int point);
/* The shoulder surface of a side (TRACK_GEN_LEFT / _RIGHT) of a control point's road key (the Road key block): verge or tarmac sets it, TRACE_SURFACE_INHERIT
 * lets that side inherit again. An unsaved change when it changes anything. */
void app_set_point_surface(App *a, int point, int side, TraceSurface surface);
/* 1, with the line for Problems in `text`, when a road key makes a shoulder tarmac and the project's art is not Studio's current generic: its asphalt bank is
 * Studio's own (TRACK_GENERIC_SLOT_TARMAC), an art of the author's may show anything there. Nothing is changed in the art */
int app_tarmac_art_note(const App *a, char *text, size_t cap);
/* The road's sides (step 3; app_sides.c): a side value of point `point` (TRACE_SIDE_*, TRACK_GEN_LEFT / _RIGHT): widths kept to a quarter of a metre in
 * 0..TRACE_SIDE_MAX_M, a wall to hard or soft, a fence to on or off. A change makes the project modified; the same value again, or clearing a value the point
 * does not set, does not. A key with nothing left goes. */
/* dep87 part 2: the set_point calls (width, bank, surface, side, lanes, fence) change only what is selected. When `point` is one of several selected points the value is set on all of
 * them (a run: on its first point, ramped values on its last too) and the value that held before comes back right after each run (key_ops.h
 * keys_set_scoped); on a point that is not in a multi-selection it is that one point alone. `value`'s `has` says which values, its fields what. 0 with the
 * status set when memory is out; an unsaved change when it changes any key. */
int app_set_scoped(App *a, int point, const TraceKey *value);
/* «Extend to next change» (`to_end` 0) and «Extend to the end» (1) for the values of `mask` (TRACE_KEY_ bits) set on `point`, or on the run of selected points it
 * is in (from the run's last): key_ops.h keys_extend. An unsaved change when it removes a key. */
void app_extend_point(App *a, int point, unsigned mask, int to_end);
/* Copy profile / Paste profile: the road values (width, bank, shoulders, walls, fences, lanes, surfaces) of the selected point, put on the selected point or points
 * as a scoped edit (app_set_scoped: the value that held comes back after them), one undo step. 1 when it did it; 0 with the reason in the status. */
int app_copy_profile(App *a);
int app_paste_profile(App *a);
void app_set_point_side(App *a, int point, int field, int side, double value);
void app_clear_point_side(App *a, int point, int field, int side);
/* The fence step (app_sides.c): on point `point`'s road key, `bit` TRACE_KEY_FENCE_HEIGHT (0 low, 1 tall), TRACE_KEY_FENCE_ART (a TRACE_FENCE_ picture) or
 * TRACE_KEY_BARRIER_CUSTOM(side) (1: the barrier is that side's Barrier from edge, 0: it follows the fence). A value out of range changes nothing; clearing
 * lets the point inherit again. An unsaved change when it changes anything. */
void app_set_point_fence(App *a, int point, unsigned bit, int value);
void app_clear_point_fence(App *a, int point, unsigned bit);
/* what point `point` has of them as the keys make it; 0 for no such point or out of memory */
int app_point_fence(const App *a, int point, TraceFencePoint *out);
/* 1, with the amber line for Problems in `text`, when a key turns a side's Custom on: the barrier is not where the fence is drawn */
int app_barrier_custom_note(const App *a, char *text, size_t cap);
/* the bank's key on a point: clamped to +-TRACE_BANK_INPUT_MAX_DEG and to a tenth of a degree; clearing it inherits again */
void app_set_point_bank(App *a, int point, double degrees);
void app_clear_point_bank(App *a, int point);
/* The lanes of point `point`'s road key (step 4; app_sides.c): TRACK_GEN_LANES_1_1, _1_2 or _2_1 (anything else changes nothing), or cleared so the point
 * takes the lanes before it again. An unsaved change when it changes anything. */
void app_set_point_lanes(App *a, int point, int lanes);
void app_clear_point_lanes(App *a, int point);
/* the road's picture from `point` on, in a from-scratch track: a terrain bank of its art, 0 the generic road */
void app_set_point_road_picture(App *a, int point, int picture);
void app_clear_point_road_picture(App *a, int point);
int app_point_road_picture(const App *a, int point);
/* the road textures added to the track (Pictures > Add road texture), which a point's road picture may name: how many, and the first one's number in
 * `first`. Cached until the pictures change, so a row may ask at each frame */
int app_road_pictures(App *a, int *first);
/* the lanes point `point` has as the keys make them (1+1 before any lanes key; 0 for no such point) */
int app_point_lanes(const App *a, int point);
/* 1, with the amber line for Problems in `text`, when a width key sits inside a 1+2 or 2+1 stretch: the lanes set the road's width there, the key is ignored */
int app_lane_width_note(const App *a, char *text, size_t cap);

#include "app_light.h"

#include "app_original.h"

#include "app_kit.h"

#include "app_car.h"

#endif

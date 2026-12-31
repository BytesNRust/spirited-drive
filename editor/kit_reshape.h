/* A whole track's road reshaped from the plan: a pinned stretch dragged (formats/road_reshape.h), kept in stage<n>/reshape.tsv and applied by the
 * build. Each drag is one step of the road's history (kit_road.h), so Undo takes it back. Pure C. */
#ifndef TNFS_EDITOR_KIT_RESHAPE_H
#define TNFS_EDITOR_KIT_RESHAPE_H

#include "kit_road.h"
#include "formats/road_redraw.h"
#include "formats/road_reshape.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* a stretch drawn anew (stage<n>/redraw.tsv), in the tables' nodes, and the nodes it adds (negative: takes) */
typedef struct {
    int first, last, added;
} KitRedrawn;

/* what numbers the road the game builds otherwise than the tables': the cuts and repeats, and the stretches drawn anew */
typedef struct {
    RoadReshapeList list;
    int redraws;
    KitRedrawn redraw[ROAD_REDRAWS_MAX];
} KitNumbering;

/* The stretch first..last of stage `stage` with its node `at` moved by (dx, dz) metres; an edit of the same nodes takes the move too. 1 done, 0 with
 * `why` and the file as it was: the road would be too tight or uneven, or the list is full. */
int kit_reshape_drag(const char *kit, int stage, int first, int at, int last, double dx, double dz, KitRoadHistory *history, char *why, size_t cap);

/* The nodes first..last `metres` wide (formats/road_reshape.h): a set of the same stretch is replaced, and the widenings of the edits inside it are
 * taken away. One step for Undo, refused like the rest. */
int kit_reshape_width(const char *kit, int stage, int first, int last, double metres, KitRoadHistory *history, char *why, size_t cap);
/* The same stretch with node `by->at` moved, raised, banked and widened by so much (road_reshape.h). As above. */
int kit_reshape_edit(const char *kit, int stage, const RoadReshape *by, KitRoadHistory *history, char *why, size_t cap);
/* The whole segments first..last touches, repeated (`repeat` > 0: a second copy of them follows) or cut (< 0). 1 done, 0 with `why`. */
int kit_reshape_splice(const char *kit, int stage, int first, int last, int repeat, KitRoadHistory *history, char *why, size_t cap);
/* The cuts and repeats that touch nodes first..last taken off the list. 1 done, 0 with `why` when there is none. */
int kit_reshape_unsplice(const char *kit, int stage, int first, int last, KitRoadHistory *history, char *why, size_t cap);
/* 1 when the splice's nodes (a cut's, or those a repeat copies) touch first..last */
int kit_reshape_touches(const RoadSplice *splice, int first, int last);

/* The stage's numbering: nothing changed when the stage has neither list or one does not read (the build says why). */
void kit_numbering(const char *kit, int stage, KitNumbering *numbering);
/* Node `node` of the tables' road (`nodes` of them) on the road the game builds, `*built` nodes long: moved by the cuts, repeats and redrawn stretches, a cut
 * one at the join. */
unsigned kit_reshape_built_node(const KitNumbering *numbering, unsigned node, unsigned nodes, unsigned *built);

/* The stage's list laid over `tri` (the road as its tables build it); the nodes keep their numbers: cut and inserted segments are not applied.
 * 1 done (`*reshaped` 1 when a node moved), 0 with `why`. */
int kit_reshape_apply(const char *kit, int stage, uint8_t *tri, size_t size, RoadReshapeList *list, int *reshaped, char *why, size_t cap);

/* The whole segments first..last touches drawn anew through `count` points (x z, metres, on the plan), in place of a redraw of the same stretch. One step
 * of the road's history. 1 done, 0 with `why` and the file as it was: the road would not build, or the stretch overlaps another. */
int kit_redraw_set(const char *kit, int stage, int first, int last, const double (*through)[2], int count, KitRoadHistory *history, char *why, size_t cap);
/* The same stretch mirrored (ROAD_MIRROR_*): asked again the way is undone, the other way adds to it; a stretch drawn anew is refused. */
int kit_redraw_mirror(const char *kit, int stage, int first, int last, int how, KitRoadHistory *history, char *why, size_t cap);
/* The ways the stretch of first..last is mirrored, 0 none */
int kit_redraw_mirrored(const char *kit, int stage, int first, int last);
/* The redrawn stretches that touch nodes first..last taken off the list. 1 done, 0 with `why` when there is none. */
int kit_redraw_remove(const char *kit, int stage, int first, int last, KitRoadHistory *history, char *why, size_t cap);

/* The stage's redraw.tsv drawn over `*tri` (the road with the reshape list's moves), which it replaces; `splices`' cuts and repeats move to the
 * redrawn road's numbers and `numbering` takes the stretches. 1 done (also with no list), 0 with `why`. */
int kit_redraw_apply(const char *kit, int stage, uint8_t **tri, size_t *size, RoadReshapeList *splices, KitNumbering *numbering, char *why, size_t cap);

#ifdef __cplusplus
}
#endif

/* A light file's text numbered as the built road: the panel holds the tables' node numbers, the game reads the road's (road_reshape_remap, road_reshape_renumber). Takes `text` (malloc'd) and gives the one to send, `*size` with it;
 * a NULL numbering or one with nothing to number gives `text` back, NULL out of memory. */
char *kit_reshape_built_text(const KitNumbering *numbering, char *text, size_t *size);

#endif

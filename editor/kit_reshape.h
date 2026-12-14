/* A whole track's road reshaped from the plan: a pinned stretch dragged (formats/road_reshape.h), kept in stage<n>/reshape.tsv and applied by the
 * build. Each drag is one step of the road's history (kit_road.h), so Undo takes it back. Pure C. */
#ifndef TNFS_EDITOR_KIT_RESHAPE_H
#define TNFS_EDITOR_KIT_RESHAPE_H

#include "kit_road.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The stretch first..last of stage `stage` with its node `at` moved by (dx, dz) metres; an edit of the same nodes takes the move too. 1 done, 0 with
 * `why` and the file as it was: the road would be too tight or uneven, or the list is full. */
int kit_reshape_drag(const char *kit, int stage, int first, int at, int last, double dx, double dz, KitRoadHistory *history, char *why, size_t cap);

/* The stage's list laid over `tri` (the road as its tables build it); the nodes keep their numbers: cut and inserted segments are not applied.
 * 1 done (`*reshaped` 1 when a node moved), 0 with `why`. */
int kit_reshape_apply(const char *kit, int stage, uint8_t *tri, size_t size, int *reshaped, char *why, size_t cap);

#ifdef __cplusplus
}
#endif

#endif

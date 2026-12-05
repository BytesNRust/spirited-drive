/* port (spray v4): the rear-view mirror's spray. The mirror is a second target of the frame (its picture, its camera), drawn before the main view; its spray is the same particles, the same colours, composed on the mirror's own rows
 * (viewer/spray_v4_draw.h with its own budget). Restomod's, with spray v4 on: begin says whether it is, and the rows are then drawn from the mirror's cars callback. */
#ifndef TNFS_VIEW_SPRAY_MIRROR_H
#define TNFS_VIEW_SPRAY_MIRROR_H

#include <stdint.h>

#include "game/gfx/quad.h"
#include "game/race/model_draw.h"
#include "game/race/race_state.h"

int view_spray_mirror_begin(const QuadTarget *target, const uint8_t *palette, const ModelView *view, const RaceState *race,
                            int (*world_screen)(const int32_t place[3], int32_t camera[3], int32_t screen[2]));
void view_spray_mirror_row(int32_t node, int far_side);   /* far_side 1: before the row's cars; 0: after them */

#endif

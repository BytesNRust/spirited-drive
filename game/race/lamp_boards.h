/* port (lamp marks on boards): the lamps of a track's scenery boards. The lens is what is painted YELLOW in the board's mask (track_mask.h: scenery_<NN>.png), one lamp for
 * each separate patch. The glow round it comes from data/track_masks/<TRACK>/lamps.txt, one line a lamp: `<scenery> <halo x> <halo y> <core> <rim> [around] [day]`
 * (`around`: the halo goes all round, not only under the lens; `day`: lit by day too). A patch with no line takes a glow of the usual size under it; a line on a board
 * with no patch is a glow alone (a fire). '#' starts a comment. The marks and lines hold no pixel of the game. */
#ifndef TNFS_LAMP_BOARDS_H
#define TNFS_LAMP_BOARDS_H

#include "game/race/street_lamp.h"

#include <stdint.h>

typedef struct {
    int scenery, width, height;
    const uint8_t *plane;   /* width x height, 1 yellow; NULL when the board's mask has none */
} LampPlane;

/* The lamps of `boards` (the track's scenery textures) with `text` (lamps.txt, may be NULL): at most `max` in `out`, in the boards' order, a board's from left to right.
 * Their `lens` points into the boards' planes. Returns how many. */
int lamp_boards_build(const char *text, const LampPlane *boards, int board_count, StreetLamp *out, int max);

#endif

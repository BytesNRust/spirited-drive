/* The time trial's ghost in the running race (game/race/ghost.h): the player's best lap of this track and variant, recorded, kept in
 * ghosts/ and drawn as a car that is not in the race. Restomod's time trial alone, not a replay nor a link game. */
#ifndef TNFS_DRIVE_GHOST_H
#define TNFS_DRIVE_GHOST_H

#include "game/race/car_struct.h"
#include "viewer/drive_session.h"

#include <stdint.h>

/* The ghost's slot: the last, which a time trial leaves free. */
enum { GHOST_SLOT = 8 };

typedef struct DriveGhostStart {
    const char *data_root, *track;
    int mirrored, rally, reversed, lunar;   /* the variant: one ghost each */
    int no_record;                          /* cheats or the snow's grip: run against it, never replace it */
} DriveGhostStart;

/* After the race's cars are loaded and before its palette is built: reads the track's ghost and loads its car. */
void drive_ghost_start(const DriveGhostStart *s);
/* The ghost's car beside the race's while the palette is built (1) and after (0). */
void drive_ghost_palette(int building);
/* After race_sim_tick. */
void drive_ghost_step(void);
/* The car at the step before's place (0) .. the newest's (DRIVE_INTERP_ONE). */
void drive_ghost_pose(int32_t alpha);
/* G: the ghost's car shown or hidden, kept for the next races (port.cfg's ghost). The rival's times stay the ghost's. */
void drive_ghost_toggle(void);
/* The car to draw and its road row, or NULL (none, or hidden). */
Car *drive_ghost_car(int32_t *row);
/* The rear view mirror drew it: a line in the log, once a race (for the tests). */
void drive_ghost_mirrored(void);
/* The race is over or left: a faster lap goes to disk, with a copy of the race's replay (`replay`, its file's name; NULL none) beside it. */
void drive_ghost_save(const char *replay);
void drive_ghost_free(void);

#endif

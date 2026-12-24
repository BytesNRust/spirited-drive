#ifndef TNFS_GAME_DRIVE_TV_H
#define TNFS_GAME_DRIVE_TV_H

/* port (tv_cameras): the television cameras over a Restomod replay (tv_camera.h). Only the picture is theirs: the race's
 * own camera and director run on as they would, and nothing here is written into the race. */

#include <stdint.h>

#include "game/race/race_state.h"
#include "game/viewer/ported_view.h"

/* 1 in a replay watched in Restomod (a replay plays in the mode it was recorded in) */
int drive_tv_active(const RaceState *race);
/* a replay begins: back to the automatic choice */
void drive_tv_reset(void);
/* the camera button: 1 when the press was the television's own, 0 when the original's camera is to take it */
int drive_tv_press(const RaceState *race);
/* the frame's camera over `cam` and its lens in degrees; 0 and `cam` as it was when the original's cameras are watched */
/* the camera button's word while the television's choice stands; NULL for the original's camera, which has its own */
const char *drive_tv_label(const RaceState *race);
int drive_tv_camera(const RaceState *race, PortedCamera *cam);
/* the smoke's own draws in such a replay: what is seen then draws nothing of the race's generator. drive_tv_frame
 * starts a frame's draws from its tick, so the frames of one tick (a paused replay's) are alike */
void drive_tv_frame(int32_t tick);
int32_t drive_tv_rand(int32_t n);

#endif

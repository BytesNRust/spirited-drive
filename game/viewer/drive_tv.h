#ifndef TNFS_GAME_DRIVE_TV_H
#define TNFS_GAME_DRIVE_TV_H

/* port (tv_cameras): the television cameras over a Restomod replay (tv_camera.h). The picture and the listener are theirs
 * (race_listener.h): the race's own camera and director run on as they would, and nothing else is written into the race. */

#include <stdint.h>

#include "game/race/race_chase.h"
#include "game/race/race_state.h"
#include "game/viewer/ported_view.h"

/* 1 in a replay watched in Restomod (a replay plays in the mode it was recorded in) */
int drive_tv_active(const RaceState *race);
/* a replay begins: back to the automatic choice */
void drive_tv_reset(void);
/* the camera button: 1 when the press was the television's own, 0 when the original's camera is to take it */
int drive_tv_press(const RaceState *race);
/* the camera button's word while the television's choice stands; NULL for the original's camera, which has its own */
const char *drive_tv_label(const RaceState *race);

typedef struct {
    int lens;                 /* degrees; 0 the screen's own, as the original's views take it */
    const RaceChase *view;    /* one of the original's views, its chase settled; NULL for the television's own shots */
} DriveTvFrame;

/* 1 and the frame when this one is the television's (`cam` set for its own shots); 0 when the original's cameras are watched */
int drive_tv_camera(const RaceState *race, PortedCamera *cam, DriveTvFrame *frame);
/* a frame between two steps (drive_interp.h): the camera is placed at that moment, `alpha` as drive_interp_apply has it; DRIVE_INTERP_ONE at a step */
void drive_tv_between(int32_t alpha);
/* before each tick: the race is heard from the camera drive_tv_camera shows, or from the race's own when that one is watched */
void drive_tv_listen(RaceState *race);
/* the smoke's own draws in such a replay: what is seen then draws nothing of the race's generator. drive_tv_frame
 * starts a frame's draws from its tick, so the frames of one tick (a paused replay's) are alike */
void drive_tv_frame(int32_t tick);
int32_t drive_tv_rand(int32_t n);

#endif

#ifndef TNFS_GAME_TV_CAMERA_H
#define TNFS_GAME_TV_CAMERA_H

/* port (tv_cameras): the television cameras of a Restomod replay. A camera is a function of the road, the watched car's
 * place and the replay's clock: it keeps no state, draws no random number and writes nothing of the race, so what is
 * watched never changes what happens. Posts stand by the road and turn and zoom to follow the car; the helicopter is
 * tied to it, close on the car and far off by turns on the clock. */

#include <stdint.h>

#include "core/formats/tri.h"
#include "game/race/car_struct.h"
#include "game/race/race_state.h"
#include "game/race/tv_sight.h"

typedef enum {
    TV_SHOT_PAN,          /* a post by the road that turns and zooms after the car */
    TV_SHOT_FIXED,        /* a post that holds its frame and lets the car drive through it */
    TV_SHOT_HELI_SIDE,
    TV_SHOT_HELI_FRONT,
    TV_SHOTS,             /* the television's own; after them the original's five views, which only auto takes: race_chase_settled */
    TV_SHOT_BUMPER = TV_SHOTS,
    TV_SHOT_TAIL,
    TV_SHOT_HELI,
    TV_SHOT_SKY,
    TV_SHOT_CHASE,
    TV_SHOTS_ALL,
} TvShot;

/* what the replay's camera button chooses, in the order it goes round */
typedef enum {
    TV_CHOICE_AUTO,
    TV_CHOICE_PAN,
    TV_CHOICE_FIXED,
    TV_CHOICE_HELI_SIDE,
    TV_CHOICE_HELI_FRONT,
    TV_CHOICE_CLASSIC,    /* the original's cameras, until they come round */
} TvChoice;

typedef TriNode (*TvNodeAt)(const void *road, int32_t node);   /* node: any value, wrapped by the road */

typedef struct {
    int32_t x, y, z;      /* 16.16 */
    int32_t node;         /* the road node it is drawn at */
    int32_t company;      /* 16.16 metres to the nearest other car; 0 none */
    int32_t patrol;       /* and to the nearest patrol in a chase; 0 none */
} TvTarget;

/* TvTarget.company: over the ground to the nearest of `cars` (NULLs and `self` passed over); 0 none */
int32_t tv_company_of(const Car *const *cars, int count, const Car *self);
/* the distance from `self` to the nearest police car with its lights on, near enough for AUTO to tell the chase (150 m); 0 none */
int32_t tv_patrol_of(const RaceState *race, const Car *self);

typedef struct {
    int32_t position[3];  /* 16.16 */
    int32_t yaw, pitch;   /* 24-bit angles, as PortedCamera's */
    int32_t node;         /* the road node the track is drawn from; not wrapped */
    int32_t fov;          /* degrees */
    int walls;            /* a tunnel's low camera, inside the walls, whatever the shot asked for */
} TvCamera;

/* one of the television's own shots (shot < TV_SHOTS). Over `ground` each stretch's camera stands where it sees the car:
 * a post on the other side, nearer or higher when the usual place does not, the helicopter as far out as it may be and on
 * the side that sees; the eye never under the ground. NULL ground: nothing hides anything. The place chosen for a stretch
 * is remembered (it is a function of the road, not of the car): tv_camera_forget when the road changes. `tick`: the race's, with its fraction for a
 * frame drawn between two steps. */
TvCamera tv_camera_at(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, TvTarget car, double tick);
void tv_camera_forget(void);
/* works out a little of what tv_camera_at will need a few nodes and moments on from `car` and `tick`, so that no frame
 * has all of it to do; the same pictures with or without. Once a frame, for the shot then and the one coming. */
void tv_camera_prepare(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, TvTarget car, double tick);
enum { TV_PREPARE_NODES = 12 };   /* how far on the shot to come is asked about */
/* the automatic director: the shot for a car at `node`, the same for the whole stretch of one post */
TvShot tv_camera_auto(int circuit, int32_t node);
/* that shot over the ground: one of the television's own that would not see the car over most of its stretch gives way
 * (tv_camera_instead). The original's views follow the road: kept. `chased`: a patrol is after the watched car, and some stretches show it. */
TvShot tv_camera_director(TvNodeAt at, const void *road, const TvGround *ground, int circuit, int32_t node, int chased);
/* `shot` when it sees the car at `seen` of the stretch's TV_SAMPLES places; else the helicopter ahead (which sees it at
 * `heli_seen`) or the chase view; `before` and `after` are the stretches around */
enum { TV_SAMPLES = 10 };
TvShot tv_camera_instead(TvShot shot, int seen, int heli_seen, TvShot before, TvShot after);
/* the lens of a shot the director chose */
int tv_camera_auto_lens(TvShot shot, const TvCamera *camera);

/* the replay's camera button: auto, the four shots, then the original's cameras and auto again */
typedef struct {
    TvChoice choice;
    int32_t classic;      /* the classic views shown since the choice became TV_CHOICE_CLASSIC */
} TvButton;

enum { TV_CLASSIC_VIEWS = 5 };   /* the replay panel's five camera views */

/* the button's word for a choice; NULL for the original's cameras, which have their own */
const char *tv_choice_label(TvChoice choice);

/* 1 when the press was the television's own; 0 when the original's button is to do its work (the next classic camera) */
int tv_button_press(TvButton *b);

#endif

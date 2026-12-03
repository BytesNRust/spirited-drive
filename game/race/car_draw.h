/* A car in the scene (004591d4 -> 00458d4c): culled, given its body matrix
 * and drawn with the 3D engine, near cars section by section ("inside",
 * "surface", "outside", "convex"), far cars as their low detail model.
 *
 * Car models are in world 16.16 >> 9 units (0045a3e8), not the >> 12 of
 * scenery. The rest of 00458d4c / 004591d4 lives beside it: the lights
 * (car_lights.c), the wheels (car_wheels.c), the tyre smoke (through
 * car_draw_smoking), the crash smoke (crash_trail.c) and the other racers'
 * marks (car_tag.c), wired in the viewer's row_draw. */
#ifndef TNFS_CAR_DRAW_H
#define TNFS_CAR_DRAW_H

#include "game/gfx/object3d.h"
#include "game/race/model_draw.h"

#include <stdint.h>

enum {
    CAR_SECTIONS = 4,
    CAR_MIN_Z = 0x20,
    CAR_MAX_Z = 0x5a00,
    CAR_FAR_Z = 0x1900,          /* past this, the low detail model */
    CAR_MIRROR_MAX_Z = 0x2100,   /* the rear view mirror pass */
    CAR_MIRROR_FAR_Z = 0xa00,
    CAR_ROAD_DEPTH_PER_SEGMENT = 857,   /* the road's depth a segment drawn, about (modern_look.c's fog end is 780 of it): 28 segments are the exe's cut, 56 Ultra's */
    CAR_ALWAYS_NEAR_SLOT = 2     /* the slot (the police car's) that never drops to the low model in the view */
};

/* port (automatic at a render scale of 2 or 3): a car is drawn `scale` times as far at a render scale of `scale` (1..3): the 3D world is drawn at that many
 * times the frame's size, so a car at a given distance covers that many times the pixels, and the exe's cut and low detail distances are too short
 * for it. Automatic (no port.cfg key): TNFS_CAR_DRAW_DISTANCE=0 is a dev override that keeps the exe's distances, and a render scale of 1 is the exe's anyway. The distances for `scale`: the cut (CAR_MAX_Z) and the low detail model's (CAR_FAR_Z). */
void car_draw_set_distance_scale(int32_t scale);
int32_t car_draw_max_z(int32_t scale);
/* port (Restomod '26, set each frame): the segments the road is drawn to, 8..56; the cut then follows them (one segment past the road's end, in the fog) instead of the render scale, so a car comes into
 * view where the road does. 0 (Stock, Restored, no race): the exe's cut, by the render scale. The mirror's own cut (CAR_MIRROR_MAX_Z) stays. */
void car_draw_set_road_reach(int32_t segments);

/* port: only Restomod's cars (`profile` PROFILE_RESTOMOD, game/sys/port_profile.h) are always the high model and cut by the road (`draw_segments`); Stock and Restored, and a guest
 * forced into either, keep the exe's switch and the render scale's cut */
void car_draw_follow_profile(int profile, int32_t draw_segments);

/* The far tail lamps (Restomod's cars are always the high model; car_lamp_halo.c): wanted for a far traffic car whose high model was drawn (`low_drawn` 0: the low one has its own
 * red) with a lit tail entry (the brake, or the position lamp in low light) and its halo allowed; drawn when it is seen from behind (not `behind` the eye, not facing the camera) by a
 * rectangle of some area */
int car_draw_far_tail_wanted(int far_traffic, int low_drawn, int tail_entry, int no_halo);
int car_draw_far_tail_drawn(int wanted, int behind, int facing_camera, int rect_has_area);
int32_t car_draw_far_z(int32_t scale);
/* the scale set (1 when none): the race's own car draw (car_render.c) takes its cut and low detail distances from it too */
int32_t car_draw_distance_scale(void);

/* port (Restomod '26, set per race): the cars are always drawn with the high detail model, in the view and in the mirror, so none changes shape on its way near. The cut (CAR_MAX_Z, CAR_MIRROR_MAX_Z) stays.
 * Stock and Restored keep the exe's switch (CAR_FAR_Z, CAR_MIRROR_FAR_Z: the render scale's) */
void car_draw_set_all_high(int on);
/* the exe's switch: a car at camera depth `z` is past the distance the low model starts at (the mirror's own, or the view's by the render scale), but for slot 2 (`always_near`). The far lamp halos go by this, whatever model is drawn */
int car_draw_beyond_far(int mirror, int32_t z, int always_near);
/* the low detail model is drawn for it: that switch, unless the cars are all high */
int car_draw_low_model(int mirror, int32_t z, int always_near);

typedef struct {
    Object3D *body;   /* car +0x52e */
    Object3D *far;    /* car +0x666 */
    /* 0x5be, 0x5d6, 0x5ca, 0x5e2: drawn in this order; count 0 when the
     * mesh has no such section (or its index is 8 or more) */
    Object3DList sections[CAR_SECTIONS];
} CarModel;

typedef struct {
    int32_t position[3];    /* world 16.16 (car +0) */
    /* 24-bit angles, suspension included: about x (+0xc, +0x369, 0042ecd0),
     * about z (+0x14, +0x365, 0042ecd0) and the heading (+0x351). */
    int32_t angle_x, angle_z, heading;
    const int32_t *matrix;  /* car +0x24 when +0x20 is set; NULL uses the angles */
    int always_near;        /* car +0x516 == 2 */
} CarPose;

/* Finds the sections of body (0045817b..004582b0). */
int car_model_init(CarModel *car, Object3D *body, Object3D *far);
void car_model_free(CarModel *car);

/* 004591d4 from the car's camera-space position (car +0x391, 0045a3e8). */
int car_draw_at(CarModel *car, const CarPose *pose, const int32_t cam[3], const ModelView *mv, int mirror,
                const Object3DSink *sink);

/* 00458d4c's 00458988 calls for cars[004fbb08]: in_car 1 once the near body
 * is placed, in_car 0 after its sections (none for the far model). */
typedef struct {
    void *ctx;
    void (*draw)(void *ctx, int in_car);
} CarSmokeHook;

/* car_draw with the smoke drawn about the body; smoke NULL draws none. */
int car_draw_smoking(CarModel *car, const CarPose *pose, const ModelView *mv, int mirror, const Object3DSink *sink,
                     const CarSmokeHook *smoke);

/* mirror: the second pass of 004591d4 (param_2). Returns 1 when drawn. */
int car_draw(CarModel *car, const CarPose *pose, const ModelView *mv, int mirror, const Object3DSink *sink);

/* 0042ecd0: a suspension wobble: `amplitude` x 004bad44[step] / 16 (the
 * steps 0..33 the table holds; a car's +0x427 / +0x428 count down from
 * 0x1e at most). */
int32_t car_suspension_wobble(int32_t amplitude, int32_t step);

#endif

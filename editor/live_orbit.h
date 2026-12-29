// The Live view's free camera: it looks at a point of the road from a distance, turned, moved and brought closer with the mouse. It gives the numbers live_client_cam takes.
#ifndef TNFS_EDITOR_LIVE_ORBIT_H
#define TNFS_EDITOR_LIVE_ORBIT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double yaw;                /* radians, from +z toward +x: the way the camera looks */
    double pitch;              /* radians down from level */
    double dist;               /* metres from the point looked at */
    double shift_x, shift_z;   /* metres that point is moved along the ground by a pan */
    double shift_y;            /* metres it is raised by a lift */
} LiveOrbit;

/* behind the point and above it, looking along `yaw` */
void live_orbit_start(LiveOrbit *o, double yaw);
/* dragged (dx, dy) pixels, right and down positive */
void live_orbit_turn(LiveOrbit *o, double dx, double dy);
void live_orbit_pan(LiveOrbit *o, double dx, double dy);
/* the point looked at raised (dy, the drag down, positive) at the pan's speed, from 50 m under the road to 300 m over it */
void live_orbit_lift(LiveOrbit *o, double dy);
/* `notches` of the wheel, up (closer) positive */
void live_orbit_zoom(LiveOrbit *o, double notches);
/* cam = x, y, z (16.16 metres), yaw, pitch (0x1000000 a turn) looking at `target` (16.16 metres) */
void live_orbit_camera(const LiveOrbit *o, const int32_t target[3], int32_t cam[5]);

#ifdef __cplusplus
}
#endif
#endif

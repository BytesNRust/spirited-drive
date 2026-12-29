#include "live_orbit.h"

#include <math.h>

#define TURN_PER_PIXEL 0.008    /* radians a dragged pixel turns */
#define PAN_PER_PIXEL 0.002     /* of the distance, a dragged pixel moves */
#define LIFT_MIN (-50.0)        /* metres the point looked at goes under and over the road */
#define LIFT_MAX 300.0
#define ZOOM_PER_NOTCH 0.85
#define PITCH_MIN 0.05
#define PITCH_MAX 1.45
#define DIST_MIN 4.0
#define DIST_MAX 300.0
#define ANGLE_UNITS (16777216.0 / 6.28318530717958647692)   /* 0x1000000 a turn */

static double within(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

void live_orbit_start(LiveOrbit *o, double yaw)
{
    *o = (LiveOrbit){ .yaw = yaw, .pitch = 0.3, .dist = 25.0 };
}

void live_orbit_turn(LiveOrbit *o, double dx, double dy)
{
    o->yaw += dx * TURN_PER_PIXEL;
    o->pitch = within(o->pitch + dy * TURN_PER_PIXEL, PITCH_MIN, PITCH_MAX);
}

void live_orbit_lift(LiveOrbit *o, double dy)
{
    o->shift_y = fmin(fmax(o->shift_y + o->dist * PAN_PER_PIXEL * dy, LIFT_MIN), LIFT_MAX);
}

void live_orbit_pan(LiveOrbit *o, double dx, double dy)
{
    const double k = o->dist * PAN_PER_PIXEL, s = sin(o->yaw), c = cos(o->yaw);
    /* right is (cos, -sin), ahead (sin, cos): the point goes against a drag to the side and ahead with a drag down */
    o->shift_x += k * (-dx * c + dy * s);
    o->shift_z += k * (dx * s + dy * c);
}

void live_orbit_zoom(LiveOrbit *o, double notches)
{
    o->dist = within(o->dist * pow(ZOOM_PER_NOTCH, notches), DIST_MIN, DIST_MAX);
}

void live_orbit_camera(const LiveOrbit *o, const int32_t target[3], int32_t cam[5])
{
    const double flat = o->dist * cos(o->pitch);
    cam[0] = target[0] + (int32_t)lround((o->shift_x - sin(o->yaw) * flat) * 65536.0);
    cam[1] = target[1] + (int32_t)lround((o->shift_y + o->dist * sin(o->pitch)) * 65536.0);
    cam[2] = target[2] + (int32_t)lround((o->shift_z - cos(o->yaw) * flat) * 65536.0);
    cam[3] = (int32_t)(llround(o->yaw * ANGLE_UNITS) & 0xffffff);
    cam[4] = (int32_t)(llround(o->pitch * ANGLE_UNITS) & 0xffffff);
}

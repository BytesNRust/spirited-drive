// The Live view's free camera: around the selected node, turned and moved by the mouse (editor/live_orbit.c).
#include "live_orbit.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>

#define M(v) ((int32_t)((v) * 65536))
#define NEAR(a, b) CHECK(labs((long)(a) - (long)(b)) <= 64)
#define HALF_PI 1.57079632679489661923

int main(void)
{
    const int32_t at[3] = { M(100), M(5), M(-20) };
    int32_t cam[5];
    LiveOrbit o;

    /* behind the node, above it, looking down the road */
    live_orbit_start(&o, 0);
    live_orbit_camera(&o, at, cam);
    NEAR(cam[0], at[0]);
    CHECK(cam[1] > at[1]);
    CHECK(cam[2] < at[2]);
    CHECK_EQ_INT(cam[3], 0);

    /* a road heading to the right (+x): behind is -x, a quarter turn of yaw */
    live_orbit_start(&o, HALF_PI);
    live_orbit_camera(&o, at, cam);
    CHECK(cam[0] < at[0]);
    NEAR(cam[2], at[2]);
    NEAR(cam[3], 0x400000);

    /* the camera looks at the node from its distance, at any turn */
    live_orbit_turn(&o, 137, -12);
    live_orbit_camera(&o, at, cam);
    const double dx = (at[0] - cam[0]) / 65536.0, dy = (at[1] - cam[1]) / 65536.0, dz = (at[2] - cam[2]) / 65536.0;
    CHECK(fabs(sqrt(dx * dx + dy * dy + dz * dz) - o.dist) < 0.01);

    /* a drag down raises the eye; never past straight down, never under the road */
    const double pitch = o.pitch;
    live_orbit_turn(&o, 0, 20);
    CHECK(o.pitch > pitch);
    live_orbit_turn(&o, 0, 100000);
    CHECK(o.pitch < HALF_PI);
    live_orbit_turn(&o, 0, -100000);
    CHECK(o.pitch > 0);

    /* the wheel up comes closer, within bounds */
    const double dist = o.dist;
    live_orbit_zoom(&o, 2);
    CHECK(o.dist < dist);
    live_orbit_zoom(&o, 1000);
    CHECK(o.dist >= 3);
    live_orbit_zoom(&o, -1000);
    CHECK(o.dist <= 400);

    /* a pan carries the ground with the pointer: dragged right, the eye goes left; dragged down, ahead */
    live_orbit_start(&o, 0);
    int32_t from[5];
    live_orbit_camera(&o, at, from);
    live_orbit_pan(&o, 100, 0);
    live_orbit_camera(&o, at, cam);
    CHECK(cam[0] < from[0]);
    NEAR(cam[2], from[2]);
    live_orbit_pan(&o, -100, 100);
    live_orbit_camera(&o, at, cam);
    NEAR(cam[0], from[0]);
    CHECK(cam[2] > from[2]);
    CHECK_EQ_INT(cam[1], from[1]);

    /* a lift raises the eye with a drag down, at the pan's speed; the angles and the place on the ground stay */
    live_orbit_start(&o, 0.7);
    live_orbit_camera(&o, at, from);
    live_orbit_lift(&o, 100);
    live_orbit_camera(&o, at, cam);
    CHECK(fabs((cam[1] - from[1]) / 65536.0 - 100 * o.dist * 0.002) < 0.01);
    CHECK_EQ_INT(cam[0], from[0]);
    CHECK_EQ_INT(cam[2], from[2]);
    CHECK_EQ_INT(cam[3], from[3]);
    CHECK_EQ_INT(cam[4], from[4]);
    live_orbit_lift(&o, -100);
    live_orbit_camera(&o, at, cam);
    NEAR(cam[1], from[1]);
    /* within 50 m under the road and 300 m over it; a new start is on it again */
    live_orbit_lift(&o, 1e7);
    live_orbit_camera(&o, at, cam);
    CHECK(fabs((cam[1] - from[1]) / 65536.0 - 300) < 0.01);
    live_orbit_lift(&o, -1e7);
    live_orbit_camera(&o, at, cam);
    CHECK(fabs((cam[1] - from[1]) / 65536.0 + 50) < 0.01);
    live_orbit_start(&o, 0.7);
    live_orbit_camera(&o, at, cam);
    CHECK_EQ_INT(cam[1], from[1]);

    return TEST_REPORT();
}

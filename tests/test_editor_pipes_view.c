// The exhaust pipes on Studio's Model view (editor/pipes_view.c): where a pipe's metres are in the car's model, on the picture, and how a drag of its marker moves it.
#include "pipes_view.h"
#include "raster/car_scene.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>

enum { W = 640, H = 480 };

static void project(const Orbit *o, const float at[3], int32_t screen[2])
{
    int32_t model[3];
    pipes_view_model(at, model);
    CHECK(car_scene_project(o, W, H, model, screen));
}

/* the car's mesh is 128 units to the metre, its origin on the ground in the middle of the car (a Supra's box is 242 units wide and 582 long: 1.89 x 4.55 m) */
static void check_place(void)
{
    const float at[3] = { 0.5f, 0.25f, 0.6f };
    int32_t model[3];
    pipes_view_model(at, model);
    CHECK_EQ_INT(model[0], 64);     /* half a metre right of the centre line */
    CHECK_EQ_INT(model[1], 32);     /* a quarter of a metre above the ground */
    CHECK_EQ_INT(model[2], -256);   /* 0.6 m behind the rear axle, itself 1.4 m behind the middle */
}

static void check_project(void)
{
    Orbit o;
    orbit_init(&o, 322);
    orbit_view(&o, ORBIT_REAR);
    const int32_t centre[3] = { 0, 0, 0 }, right[3] = { 128, 0, 0 }, up[3] = { 0, 128, 0 };
    int32_t c[2], r[2], u[2];
    CHECK(car_scene_project(&o, W, H, centre, c) && car_scene_project(&o, W, H, right, r) && car_scene_project(&o, W, H, up, u));
    CHECK(abs(c[0] - W / 2) <= 1 && abs(c[1] - H / 2) <= 1);
    CHECK(r[0] > c[0] + 20 && abs(r[1] - c[1]) <= 1);   /* from behind, the car's right is the picture's */
    CHECK(u[1] < c[1] - 20 && abs(u[0] - c[0]) <= 1);
}

/* a drag from `start` by dx, dy pixels in view `v`: the marker follows the pointer and the axis the view looks along stays */
static void drag(OrbitView v, int dx, int dy, int kept_axis)
{
    Orbit o;
    orbit_init(&o, 322);
    orbit_view(&o, v);
    const float start[3] = { 0.45f, 0.20f, 0.30f };
    float out[3];
    pipes_view_drag(&o, W, H, start, (float)dx, (float)dy, out);
    int32_t was[2], now[2];
    project(&o, start, was);
    project(&o, out, now);
    CHECK(abs(now[0] - was[0] - dx) <= 4 && abs(now[1] - was[1] - dy) <= 4);
    CHECK(fabsf(out[kept_axis] - start[kept_axis]) < 0.02f);
}

static void check_drag(void)
{
    drag(ORBIT_REAR, 30, -20, 2);
    drag(ORBIT_SIDE, 30, -20, 0);
    drag(ORBIT_TOP, 30, 20, 1);
    /* never outside the value's limits */
    Orbit o;
    orbit_init(&o, 322);
    orbit_view(&o, ORBIT_REAR);
    const float start[3] = { 0.45f, 0.20f, 0.30f };
    float out[3];
    pipes_view_drag(&o, W, H, start, 5000.0f, 5000.0f, out);
    CHECK(out[0] <= CAR_PIPES_SIDE_MAX && out[1] >= 0.0f);
}

int main(void)
{
    check_place();
    check_project();
    check_drag();
    return TEST_REPORT();
}

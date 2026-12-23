/* See pipes_view.h. */
#include "pipes_view.h"

#include "raster/car_scene.h"

#include <math.h>

/* the car's mesh: 128 units to the metre, the origin on the ground under the car's middle. The rear axle is 1.4 m behind it (race/rain_spray.c's rear wheel points) */
#define UNITS 128.0f
#define AXLE_BACK 1.4f

void pipes_view_model(const float at[3], int32_t model[3])
{
    model[0] = (int32_t)lroundf(at[0] * UNITS);
    model[1] = (int32_t)lroundf(at[1] * UNITS);
    model[2] = (int32_t)lroundf(-(AXLE_BACK + at[2]) * UNITS);
}

static int place(const Orbit *o, int w, int h, const float at[3], int32_t screen[2])
{
    int32_t model[3];
    pipes_view_model(at, model);
    return car_scene_project(o, w, h, model, screen);
}

int pipes_view_project(const Orbit *o, int w, int h, const int32_t model[3], int32_t screen[2])
{
    return car_scene_project(o, w, h, model, screen);
}

void pipes_view_drag(const Orbit *o, int w, int h, const float start[3], float dx, float dy, float out[3])
{
    static const float LOW[3] = { -CAR_PIPES_SIDE_MAX, 0.0f, CAR_PIPES_BACK_MIN }, HIGH[3] = { CAR_PIPES_SIDE_MAX, CAR_PIPES_UP_MAX, CAR_PIPES_BACK_MAX };
    float per[3][2], size[3];   /* the pixels a metre along each axis moves the marker */
    int32_t from[2], to[2];
    for (int k = 0; k < 3; k++) out[k] = start[k];
    if (!place(o, w, h, start, from)) return;
    for (int k = 0; k < 3; k++) {
        float at[3] = { start[0], start[1], start[2] };
        at[k] += 0.5f;
        if (!place(o, w, h, at, to)) return;
        per[k][0] = (float)(to[0] - from[0]) / 0.5f, per[k][1] = (float)(to[1] - from[1]) / 0.5f;
        size[k] = per[k][0] * per[k][0] + per[k][1] * per[k][1];
    }
    int a = 0;
    for (int k = 1; k < 3; k++)
        if (size[k] > size[a]) a = k;
    int b = a == 0 ? 1 : 0;
    for (int k = 0; k < 3; k++)
        if (k != a && size[k] > size[b]) b = k;
    const float det = per[a][0] * per[b][1] - per[b][0] * per[a][1];
    float move[3] = { 0.0f, 0.0f, 0.0f };
    if (fabsf(det) > 0.05f * sqrtf(size[a] * size[b])  && size[b] > 0.04f * size[a]) {
        move[a] = (dx * per[b][1] - dy * per[b][0]) / det;
        move[b] = (dy * per[a][0] - dx * per[a][1]) / det;
    } else if (size[a] > 0.0f) {
        move[a] = (dx * per[a][0] + dy * per[a][1]) / size[a];
    }
    for (int k = 0; k < 3; k++) {
        const float v = start[k] + move[k];
        out[k] = v < LOW[k] ? LOW[k] : v > HIGH[k] ? HIGH[k] : v;
    }
}

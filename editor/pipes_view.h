/* The exhaust pipes' markers on the Model view (car editor): a pipe's metres (formats/car_pipes.h) as a point of the car's model, and how a drag of its marker on the
 * picture moves it. No window. */
#ifndef TNFS_TRACK_EDITOR_PIPES_VIEW_H
#define TNFS_TRACK_EDITOR_PIPES_VIEW_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "formats/car_pipes.h"
#include "raster/orbit.h"

/* the model's point (its mesh's units, 128 to the metre: x right, y up from the ground, z forward) of a pipe at `at` */
void pipes_view_model(const float at[3], int32_t model[3]);

/* where the model's point falls on the w x h picture of `o` (raster/car_scene.h car_scene_project, not included by C++ windows: its View clashes with the editor's); 0 when it is behind the camera */
int pipes_view_project(const Orbit *o, int w, int h, const int32_t model[3], int32_t screen[2]);

/* `start` moved so that its place on the w x h picture as `o` has it follows a drag of dx, dy pixels: along the two of the three axes the view shows best, the third one
 * kept, within the value's limits. `out` is `start` when there is nothing to follow. */
void pipes_view_drag(const Orbit *o, int w, int h, const float start[3], float dx, float dy, float out[3]);

#ifdef __cplusplus
}
#endif

#endif

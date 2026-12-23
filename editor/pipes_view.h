/* The exhaust pipes' markers on the Model view (car editor): a pipe's metres (formats/car_pipes.h) as a point of the car's model, and how a drag of its marker on the
 * picture moves it. No window. */
#ifndef TNFS_TRACK_EDITOR_PIPES_VIEW_H
#define TNFS_TRACK_EDITOR_PIPES_VIEW_H

#include "formats/car_pipes.h"
#include "raster/orbit.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the model's point (16.16 metres: x right, y up, z forward) of a pipe at `at` */
void pipes_view_model(const float at[3], int32_t model[3]);

/* `start` moved so that its place on the w x h picture as `o` has it follows a drag of dx, dy pixels: along the two of the three axes the view shows best, the third one
 * kept, within the value's limits. `out` is `start` when there is nothing to follow. */
void pipes_view_drag(const Orbit *o, int w, int h, const float start[3], float dx, float dy, float out[3]);

#ifdef __cplusplus
}
#endif

#endif

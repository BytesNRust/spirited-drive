/* how a car is drawn in the view (view_cars.c); ported_view.c calls these */
#ifndef TNFS_VIEW_CARS_H
#define TNFS_VIEW_CARS_H

#include "game/race/car_struct.h"

#include <stdint.h>

void row_prepare(void *ctx, Car *car, int pass);   /* a row's car, before it is drawn */
void row_draw(void *ctx, Car *car, int pass);
void by_eye_cars_begin(const int32_t eye[3]);   /* port (tv_cameras, port_follow_camera): until by_eye_cars_end, draw_cars paints by distance from `eye` (row_cars.h, RowCarsByEye) */
void by_eye_cars_end(void);   /* what waited for a row never called, and the watched car if none drew it */
void draw_cars_beside_eye(void);   /* port: the cars on the rows just behind the camera's node, after the pass ahead (a wide field still sees them) */
void draw_cars(void *user, int32_t node);   /* the cars on a node, the parked car's way */
void player_lamps_update(void);   /* the player's car's lamps as the light at it is, each frame, drawn or not */
void render_point(void *ctx, Car *car, int32_t camera[3], int32_t screen[2]);

#endif

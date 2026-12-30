/* The cars by road row (00459d70 before the track, 0045a848 between the
 * rows): which rows ahead of the camera hold a car, and the cars of a row. */
#ifndef TNFS_ROW_CARS_H
#define TNFS_ROW_CARS_H

#include "game/race/car_struct.h"
#include "game/race/mirror_scene.h"

#include <stdint.h>

enum { ROW_CARS_AHEAD = 0x23 };

/* 00459d70 (watcall (camera node), from 0044ce3f): `ahead` (0051c7ac,
 * ROW_CARS_AHEAD) cleared; each of the `count` cars (00509e1c, 004fb7e8) not
 * physics 6 moves its draw_node (+0x341) back by one when its lateral
 * (+0x39d) is below 0x29999, on by the ring (0050420c x 4) when that is
 * negative; the row it is ahead of the camera, under 0x23, is set. Then
 * 00459cc4 (mirror_car_rows) into `behind`. */
void car_rows_ahead(Car *const *cars, int32_t count, int32_t segments, int32_t camera_node,
                    uint8_t ahead[ROW_CARS_AHEAD], uint8_t behind[MIRROR_CAR_ROWS]);

typedef struct {
    void *ctx;
    void (*prepare)(void *ctx, Car *car, int pass);  /* 0045a724 */
    void (*draw)(void *ctx, Car *car, int pass);     /* 004591d4 */
    void (*unseen)(void *ctx, Car *car);             /* 0045a768 */
} RowCarsOps;

typedef struct {
    int32_t camera_node;        /* chase +0x38 */
    int32_t segments;           /* 0050420c */
    const uint8_t *ahead;       /* 0051c7ac: ROW_CARS_AHEAD flags (car_rows_ahead) */
    Car *const *list;           /* 00509e8c: the cars to draw */
    int32_t count;              /* 00509e14 */
    const Car *followed;        /* cars[004fbb08] */
    int32_t chase_kind;         /* 004f801c */
    uint8_t alternate;          /* 004fb787 */
} RowCarsInputs;

/* 0045a848 (watcall (row), between the track's rows): nothing unless the row
 * is 0..0x22 ahead of the camera (round the ring) with its flag set; then the
 * listed cars, last first, not physics 6 and with draw_node (+0x341) the
 * row: the followed car while the chase kind is 0 (in the car) only lays
 * its skid marks (0045a768, not when alternate), the others 0045a724 and
 * 004591d4, pass 0. */
void cars_on_row(const RowCarsOps *ops, const RowCarsInputs *in, int32_t row);

/* port (port_follow_camera): the cars on the rows BEHIND the camera's node, which the exe's pass draws none on (cars_on_row reads a row behind as the end of the
 * ring): the arm of the road behind the camera (follow_behind.h) draws them as it draws the rows. `behind` is by nodes behind the camera's, 1 up to
 * ROW_CARS_BEHIND - 1 (the camera's own is the pass's). */
enum { ROW_CARS_BEHIND = 0x80 };

/* port (tv_cameras): car_rows_ahead's flags for another camera's node, from the draw_node it has moved on this frame: no car moves */
void car_rows_seen(Car *const *cars, int32_t count, int32_t segments, int32_t camera_node, uint8_t ahead[ROW_CARS_AHEAD]);

/* the flags of the rows behind holding a car (not physics 6), from the draw_node car_rows_ahead has moved on this frame; `behind` cleared first */
void car_rows_behind(Car *const *cars, int32_t count, int32_t segments, int32_t camera_node, uint8_t behind[ROW_CARS_BEHIND]);

typedef struct {
    int32_t camera_node;
    int32_t segments;           /* 0050420c */
    const uint8_t *behind;      /* ROW_CARS_BEHIND flags (car_rows_behind) */
    Car *const *list;
    int32_t count;
    const Car *followed;        /* never drawn here: the port draws the player's own car after the track (draw_followed_car) */
} RowCarsBehindInputs;

/* the listed cars, last first, not physics 6 nor the followed car, whose draw_node is `row`, when `row` is 1..ROW_CARS_BEHIND - 1 nodes behind the camera's
 * and flagged: 0045a724 and 004591d4 as cars_on_row, pass 0. */
void cars_on_row_behind(const RowCarsOps *ops, const RowCarsBehindInputs *in, int32_t row);

/* port (wide field): how many rows behind the camera's node a wide view (21:9, a raised FOV) can still see a car on, beside the eye */
enum { ROW_CARS_BESIDE = 8 };

/* the cars on the rows 1..ROW_CARS_BESIDE - 1 behind the camera's node, in every mode (cars_on_row_behind per row; `in->behind` from car_rows_behind): the pass
 * ahead reads a row behind as the end of the ring, so a car beside the eye in a wide view would vanish with half of it still in frame */
void cars_beside_eye(const RowCarsOps *ops, const RowCarsBehindInputs *in);

/* port (tv_cameras, and port_follow_camera with the car seen from outside): the pass the two ways (follow_behind.h) calls a row at a time, the far ones first. The
 * watched car is painted in its row with the others; cars on the same row or on adjoining ones are painted together, the
 * farthest from the eye first, when the last of their rows has been called. */
enum { ROW_CARS_BY_EYE = 32 };

typedef struct {
    Car *const *list;
    int32_t count;
    int32_t ring;                        /* the road's nodes */
    int32_t eye[3];                      /* 16.16, as the cars' x, y, z */
    const Car *watched;
    uint8_t reached[ROW_CARS_BY_EYE];
    uint8_t drawn[ROW_CARS_BY_EYE];
} RowCarsByEye;

void cars_by_eye_begin(RowCarsByEye *by, Car *const *list, int32_t count, int32_t segments, const int32_t eye[3], const Car *watched);
/* the cars whose draw_node is `row`: 0045a724 and 004591d4 as cars_on_row, pass 0, each car once */
void cars_by_eye_row(const RowCarsOps *ops, RowCarsByEye *by, int32_t row);
/* what waited for a row that was never called, and the watched car if no row of its own was */
void cars_by_eye_end(const RowCarsOps *ops, RowCarsByEye *by);

/* whether the watched car is to be painted after the track, where no row painted it: with Follow camera or in a television
 * frame, only after the pass ahead: the two ways have painted it in its row (cars_by_eye_pass) */
int cars_after_track(int follow_camera, int tv, int ahead);
/* whether a pass the two ways (follow_behind.h) paints its cars by their distance to the eye */
int cars_by_eye_pass(int follow_camera, int tv, int chase_kind);

/* The row a car on road node `node` is drawn with, on a road of `ring` nodes. */
int32_t car_row(const Car *car, int32_t node, int32_t ring);

#endif

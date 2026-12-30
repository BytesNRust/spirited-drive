/* The cars by road row (00459d70, 0045a848). */
#include "game/race/row_cars.h"

#include "game/gfx/x86_int.h"

#include <string.h>

enum { PHYSICS_SKIPPED = 6, LANE_EDGE = 0x29999 };

void cars_on_row(const RowCarsOps *ops, const RowCarsInputs *in, int32_t row)
{
    const int32_t d = x_sub(row >= in->camera_node ? row : x_add(x_shl(in->segments, 2), row), in->camera_node);
    if (d >= ROW_CARS_AHEAD || d < 0 || in->ahead[d] == 0) return;
    for (int32_t i = x_sub(in->count, 1); i >= 0; i--) {
        Car *car = in->list[i];
        if (car->physics == PHYSICS_SKIPPED || row != car->draw_node) continue;
        if (car == in->followed && in->chase_kind == 0) {
            if (in->alternate == 0) ops->unseen(ops->ctx, car);
            continue;
        }
        ops->prepare(ops->ctx, car, 0);
        ops->draw(ops->ctx, car, 0);
    }
}

int32_t car_row(const Car *car, int32_t node, int32_t ring)
{
    if (x_sub(car->lateral, LANE_EDGE) < 0) node = x_sub(node, 1);
    return node < 0 ? x_add(node, ring) : node;
}

void car_rows_ahead(Car *const *cars, int32_t count, int32_t segments, int32_t camera_node,
                    uint8_t ahead[ROW_CARS_AHEAD], uint8_t behind[MIRROR_CAR_ROWS])
{
    memset(ahead, 0, ROW_CARS_AHEAD);
    const int32_t ring = x_shl(segments, 2);
    for (int32_t i = 0; i < count; i++) {
        Car *car = cars[i];
        if (car->physics == PHYSICS_SKIPPED) continue;
        const int32_t node = car_row(car, car->draw_node, ring);
        car->draw_node = node;
        const int32_t d = node >= camera_node ? x_sub(node, camera_node) : x_sub(x_add(node, ring), camera_node);
        if (d < ROW_CARS_AHEAD) ahead[d] = 1;
    }
    mirror_car_rows(cars, count, segments, camera_node, behind);
}

/* the nodes a row is behind the camera's, going round the ring */
static int32_t nodes_behind(int32_t camera_node, int32_t row, int32_t ring)
{
    return row <= camera_node ? x_sub(camera_node, row) : x_add(x_sub(ring, row), camera_node);
}

/* how far behind a row can be told from one ahead: a short ring has the rows ahead (under ROW_CARS_AHEAD) at its far end */
static int32_t behind_reach(int32_t ring)
{
    const int32_t room = x_sub(ring, ROW_CARS_AHEAD);
    return room < ROW_CARS_BEHIND ? room : ROW_CARS_BEHIND;
}

void car_rows_seen(Car *const *cars, int32_t count, int32_t segments, int32_t camera_node, uint8_t ahead[ROW_CARS_AHEAD])
{
    memset(ahead, 0, ROW_CARS_AHEAD);
    const int32_t ring = x_shl(segments, 2);
    for (int32_t i = 0; i < count; i++) {
        const Car *car = cars[i];
        if (car->physics == PHYSICS_SKIPPED) continue;
        const int32_t node = car->draw_node;
        const int32_t d = node >= camera_node ? x_sub(node, camera_node) : x_sub(x_add(node, ring), camera_node);
        if (d < ROW_CARS_AHEAD) ahead[d] = 1;
    }
}

void car_rows_behind(Car *const *cars, int32_t count, int32_t segments, int32_t camera_node, uint8_t behind[ROW_CARS_BEHIND])
{
    memset(behind, 0, ROW_CARS_BEHIND);
    const int32_t ring = x_shl(segments, 2);
    for (int32_t i = 0; i < count; i++) {
        const Car *car = cars[i];
        if (car->physics == PHYSICS_SKIPPED) continue;
        const int32_t d = nodes_behind(camera_node, car->draw_node, ring);
        if (d >= 1 && d < behind_reach(ring)) behind[d] = 1;
    }
}

void cars_on_row_behind(const RowCarsOps *ops, const RowCarsBehindInputs *in, int32_t row)
{
    const int32_t ring = x_shl(in->segments, 2);
    const int32_t d = nodes_behind(in->camera_node, row, ring);
    if (d < 1 || d >= behind_reach(ring) || in->behind[d] == 0) return;
    for (int32_t i = x_sub(in->count, 1); i >= 0; i--) {
        Car *car = in->list[i];
        if (car->physics == PHYSICS_SKIPPED || row != car->draw_node || car == in->followed) continue;
        ops->prepare(ops->ctx, car, 0);
        ops->draw(ops->ctx, car, 0);
    }
}

void cars_beside_eye(const RowCarsOps *ops, const RowCarsBehindInputs *in)
{
    const int32_t ring = x_shl(in->segments, 2);
    for (int32_t d = ROW_CARS_BESIDE - 1; d >= 1; d--) {   /* the farther rows first */
        int32_t row = x_sub(in->camera_node, d);
        if (row < 0) row = x_add(row, ring);
        cars_on_row_behind(ops, in, row);
    }
}

void cars_by_eye_begin(RowCarsByEye *by, Car *const *list, int32_t count, int32_t segments, const int32_t eye[3], const Car *watched)
{
    memset(by, 0, sizeof *by);
    by->list = list;
    by->count = count < ROW_CARS_BY_EYE ? count : ROW_CARS_BY_EYE;
    by->ring = x_shl(segments, 2);
    memcpy(by->eye, eye, sizeof by->eye);
    by->watched = watched;
}

static int adjoining(const Car *a, const Car *b, int32_t ring)
{
    const int32_t d = x_sub(a->draw_node, b->draw_node);
    return (d >= -1 && d <= 1) || d == ring - 1 || d == 1 - ring;
}

static double from_eye(const RowCarsByEye *by, const Car *car)
{
    const double x = (double)car->x - by->eye[0], y = (double)car->y - by->eye[1], z = (double)car->z - by->eye[2];
    return x * x + y * y + z * z;
}

/* the cars painted with car i: it, and every car on its row or an adjoining one, or adjoining one of those */
static uint32_t together(const RowCarsByEye *by, int32_t i)
{
    uint32_t group = 1u << i, seen = 0;
    while (group != seen) {
        seen = group;
        for (int32_t a = 0; a < by->count; a++)
            for (int32_t b = 0; b < by->count; b++)
                if ((group >> a & 1) && by->list[b]->physics != PHYSICS_SKIPPED && adjoining(by->list[a], by->list[b], by->ring)) group |= 1u << b;
    }
    return group;
}

/* the cars of `which` not drawn yet, the farthest first */
static void paint_by_eye(const RowCarsOps *ops, RowCarsByEye *by, uint32_t which)
{
    for (;;) {
        int32_t next = -1;
        for (int32_t i = 0; i < by->count; i++)
            if ((which >> i & 1) && !by->drawn[i] && (next < 0 || from_eye(by, by->list[i]) > from_eye(by, by->list[next]))) next = i;
        if (next < 0) return;
        by->drawn[next] = 1;
        ops->prepare(ops->ctx, by->list[next], 0);
        ops->draw(ops->ctx, by->list[next], 0);
    }
}

void cars_by_eye_row(const RowCarsOps *ops, RowCarsByEye *by, int32_t row)
{
    for (int32_t i = 0; i < by->count; i++)
        if (by->list[i]->physics != PHYSICS_SKIPPED && by->list[i]->draw_node == row) by->reached[i] = 1;
    for (int32_t i = 0; i < by->count; i++) {
        if (by->drawn[i] || by->list[i]->physics == PHYSICS_SKIPPED || by->list[i]->draw_node != row) continue;
        const uint32_t group = together(by, i);
        int all = 1;
        for (int32_t k = 0; k < by->count; k++)
            if ((group >> k & 1) && !by->reached[k]) all = 0;
        if (all) paint_by_eye(ops, by, group);
    }
}

void cars_by_eye_end(const RowCarsOps *ops, RowCarsByEye *by)
{
    uint32_t left = 0;
    for (int32_t i = 0; i < by->count; i++)
        if (by->list[i]->physics != PHYSICS_SKIPPED && (by->reached[i] || by->list[i] == by->watched)) left |= 1u << i;
    paint_by_eye(ops, by, left);
}

int cars_after_track(int follow_camera, int tv, int ahead) { return (tv || follow_camera) && ahead; }

int cars_by_eye_pass(int follow_camera, int tv, int chase_kind)
{
    return tv || (follow_camera && chase_kind != 0);
}

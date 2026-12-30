/* port (port_follow_camera): the cars on the rows behind the camera's node (row_cars.h), which the exe's pass draws none on */
#include "game/race/row_cars.h"
#include "test.h"

#include <string.h>

enum { CARS = 5, PHYSICS_SKIPPED = 6 };

static Car cars[CARS];
static Car *list[CARS];
static int drawn[CARS], prepared[CARS];

static void prepare(void *ctx, Car *car, int pass)
{
    (void)ctx, (void)pass;
    prepared[car - cars]++;
}

static void draw(void *ctx, Car *car, int pass)
{
    (void)ctx, (void)pass;
    drawn[car - cars]++;
}

static void unseen(void *ctx, Car *car) { (void)ctx, (void)car; }

static void setup(int32_t n0, int32_t n1, int32_t n2, int32_t n3, int32_t n4)
{
    memset(cars, 0, sizeof cars), memset(drawn, 0, sizeof drawn), memset(prepared, 0, sizeof prepared);
    const int32_t nodes[CARS] = { n0, n1, n2, n3, n4 };
    for (int i = 0; i < CARS; i++) cars[i].draw_node = nodes[i], list[i] = &cars[i];
}

/* the flags by nodes behind the camera: the row's own and those ahead are the exe's, past the flags' reach none */
static void test_flags(void)
{
    uint8_t flags[ROW_CARS_BEHIND];
    setup(95, 100, 105, 3, 39);   /* camera node 100, a ring of 256 nodes */
    car_rows_behind(list, CARS, 64, 100, flags);   /* a ring of 256 nodes */
    CHECK_EQ_INT(flags[5], 1);    /* node 95 */
    CHECK_EQ_INT(flags[0], 0);    /* the camera's own row is the pass's */
    CHECK_EQ_INT(flags[1], 0);
    int set = 0;
    for (int i = 0; i < ROW_CARS_BEHIND; i++) set += flags[i];
    CHECK_EQ_INT(set, 3);         /* nodes 95, 3 (97 behind round the ring) and 39 (61); 105 is ahead of the camera, 251 round the ring */
    CHECK_EQ_INT(flags[97], 1);
    CHECK_EQ_INT(flags[61], 1);
}

/* a row behind draws its cars, prepared then drawn; the followed car, a physics 6 car and another row's are not */
static void test_a_row_behind(void)
{
    RowCarsOps ops = { NULL, prepare, draw, unseen };
    uint8_t flags[ROW_CARS_BEHIND];
    setup(95, 95, 94, 95, 90);
    cars[2].physics = PHYSICS_SKIPPED;
    cars[1].physics = PHYSICS_SKIPPED;
    car_rows_behind(list, CARS, 64, 100, flags);   /* 64 segments: a ring of 256 */
    const RowCarsBehindInputs in = { 100, 64, flags, list, CARS, &cars[3] };
    cars_on_row_behind(&ops, &in, 95);
    CHECK_EQ_INT(drawn[0], 1);
    CHECK_EQ_INT(prepared[0], 1);
    CHECK_EQ_INT(drawn[1], 0);   /* physics 6 */
    CHECK_EQ_INT(drawn[3], 0);   /* the followed car: draw_followed_car's */
    CHECK_EQ_INT(drawn[4], 0);   /* another row */
    cars_on_row_behind(&ops, &in, 94);
    CHECK_EQ_INT(drawn[2], 0);   /* physics 6 */
    cars_on_row_behind(&ops, &in, 90);
    CHECK_EQ_INT(drawn[4], 1);
    cars_on_row_behind(&ops, &in, 100);   /* the camera's row, and ahead of it: not this one's */
    cars_on_row_behind(&ops, &in, 101);
    CHECK_EQ_INT(drawn[0], 1);
}

/* round the ring: the camera's node 3, a car on node 250 of a ring of 256 is 9 behind */
static void test_the_ring(void)
{
    RowCarsOps ops = { NULL, prepare, draw, unseen };
    uint8_t flags[ROW_CARS_BEHIND];
    setup(250, 0, 0, 0, 0);
    for (int i = 1; i < CARS; i++) cars[i].physics = PHYSICS_SKIPPED;
    car_rows_behind(list, CARS, 64, 3, flags);
    CHECK_EQ_INT(flags[9], 1);
    const RowCarsBehindInputs in = { 3, 64, flags, list, CARS, NULL };
    cars_on_row_behind(&ops, &in, 250);
    CHECK_EQ_INT(drawn[0], 1);
}

/* a short ring (20 segments, 80 nodes): the rows ahead of the camera are not taken for rows behind it */
static void test_a_short_ring(void)
{
    uint8_t flags[ROW_CARS_BEHIND];
    setup(50, 0, 0, 0, 0);   /* camera node 40: ten ahead, 70 round the ring behind */
    for (int i = 1; i < CARS; i++) cars[i].physics = PHYSICS_SKIPPED;
    car_rows_behind(list, CARS, 20, 40, flags);
    int set = 0;
    for (int i = 0; i < ROW_CARS_BEHIND; i++) set += flags[i];
    CHECK_EQ_INT(set, 0);
}

/* port (wide field): a car on a row just behind the camera's node is still in a wide view (21:9, FOV up): cars_beside_eye draws the rows 1..ROW_CARS_BESIDE - 1 behind, wrapped round the ring, and no farther */
static void test_beside_the_eye(void)
{
    RowCarsOps ops = { NULL, prepare, draw, unseen };
    uint8_t flags[ROW_CARS_BEHIND];
    setup(99, 100 - (ROW_CARS_BESIDE - 1), 100 - ROW_CARS_BESIDE, 100, 105);   /* camera node 100: one behind, the last row, one past it, its own row, ahead */
    car_rows_behind(list, CARS, 64, 100, flags);
    const RowCarsBehindInputs in = { 100, 64, flags, list, CARS, NULL };
    cars_beside_eye(&ops, &in);
    CHECK_EQ_INT(drawn[0], 1);
    CHECK_EQ_INT(drawn[1], 1);
    CHECK_EQ_INT(drawn[2], 0);   /* too far behind to be in a wide view */
    CHECK_EQ_INT(drawn[3], 0);   /* the camera's row is the pass's */
    CHECK_EQ_INT(drawn[4], 0);   /* ahead: the pass's */
    /* round the ring: camera node 2, a car on node 255 of 256 is 3 behind */
    setup(255, 0, 0, 0, 0);
    for (int i = 1; i < CARS; i++) cars[i].physics = PHYSICS_SKIPPED;
    car_rows_behind(list, CARS, 64, 2, flags);
    const RowCarsBehindInputs ring = { 2, 64, flags, list, CARS, NULL };
    cars_beside_eye(&ops, &ring);
    CHECK_EQ_INT(drawn[0], 1);
    /* the followed car is the port's, drawn after the track */
    setup(99, 0, 0, 0, 0);
    for (int i = 1; i < CARS; i++) cars[i].physics = PHYSICS_SKIPPED;
    car_rows_behind(list, CARS, 64, 100, flags);
    const RowCarsBehindInputs own = { 100, 64, flags, list, CARS, &cars[0] };
    cars_beside_eye(&ops, &own);
    CHECK_EQ_INT(drawn[0], 0);
}

/* port (tv_cameras): the rows ahead of a camera that is not the race's: a car there is flagged, and no car is moved to another row */
static void test_seen_from_another_node(void)
{
    uint8_t ahead[ROW_CARS_AHEAD];
    setup(95, 100, 3, 39, 90);   /* a television camera at node 90, the race's own past all of them */
    cars[4].physics = PHYSICS_SKIPPED;
    car_rows_seen(list, CARS, 64, 90, ahead);
    CHECK_EQ_INT(ahead[5], 1);    /* node 95 */
    CHECK_EQ_INT(ahead[10], 1);   /* node 100 */
    CHECK_EQ_INT(ahead[0], 0);    /* the skipped car */
    CHECK_EQ_INT(cars[0].draw_node, 95);   /* car_rows_ahead would have moved it a lane back */
}

/* port (tv_cameras): the television's pass the two ways paints the watched car in its row with the others, and the nearer
 * of two cars on the same or on adjoining rows last. */
static int order[16], painted;

static void note(void *ctx, Car *car, int pass)
{
    (void)ctx, (void)pass;
    if (painted < 16) order[painted++] = (int)(car - cars);
}

static const RowCarsOps SEEN = { NULL, prepare, note, unseen };
enum { M = 0x10000 };

/* the cars 0 (watched) and 1 on their nodes, x the metres across; the others out of the race */
static void pair(int32_t n0, int32_t n1, int32_t x0, int32_t x1)
{
    setup(n0, n1, 0, 0, 0);
    painted = 0;
    for (int i = 2; i < CARS; i++) cars[i].physics = PHYSICS_SKIPPED;
    cars[0].x = x0 * M, cars[0].z = n0 * 6 * M;
    cars[1].x = x1 * M, cars[1].z = n1 * 6 * M;
}

/* the rows as the pass calls them, then its end */
static void paint(int32_t eye_x, int32_t eye_z, const int32_t *rows, int count)
{
    const int32_t eye[3] = { eye_x * M, 3 * M, eye_z * M };
    RowCarsByEye by;
    cars_by_eye_begin(&by, list, CARS, 64, eye, &cars[0]);
    for (int i = 0; i < count; i++) cars_by_eye_row(&SEEN, &by, rows[i]);
    cars_by_eye_end(&SEEN, &by);
}

#define CHECK_ORDER(a, b)          \
    do {                           \
        CHECK_EQ_INT(painted, 2);  \
        CHECK_EQ_INT(order[0], a); \
        CHECK_EQ_INT(order[1], b); \
    } while (0)

static void test_the_watched_car_in_its_row(void)
{
    /* a camera ahead looking back: the far rows first */
    pair(100, 102, 0, 0);
    paint(0, 130 * 6, (const int32_t[]){ 100, 101, 102 }, 3);
    CHECK_ORDER(0, 1);
    pair(100, 98, 0, 0);
    paint(0, 130 * 6, (const int32_t[]){ 98, 99, 100 }, 3);
    CHECK_ORDER(1, 0);
}

static void test_one_row(void)
{
    pair(100, 100, 0, 0);
    cars[1].z += 4 * M;   /* the rival a length up the road */
    paint(0, 130 * 6, (const int32_t[]){ 100 }, 1);
    CHECK_ORDER(0, 1);
    pair(100, 100, 0, 0);
    cars[1].z += 4 * M;
    paint(0, 70 * 6, (const int32_t[]){ 100 }, 1);
    CHECK_ORDER(1, 0);
}

static void test_side_by_side_on_adjoining_rows(void)
{
    for (int upward = 0; upward < 2; upward++) {   /* whichever of the two rows the pass calls last */
        const int32_t rows[] = { upward ? 100 : 101, upward ? 101 : 100 };
        pair(100, 101, -3, 3);
        paint(20, 100 * 6 + 3, rows, 2);
        CHECK_ORDER(0, 1);   /* the rival on the camera's side */
        pair(100, 101, -3, 3);
        paint(-20, 100 * 6 + 3, rows, 2);
        CHECK_ORDER(1, 0);
    }
}

static void test_round_the_ring(void)
{
    pair(255, 0, -3, 3);
    cars[1].z = cars[0].z;
    paint(20, 255 * 6, (const int32_t[]){ 255, 0 }, 2);
    CHECK_ORDER(0, 1);
}

/* the watched car is painted after the track only where no row painted it: with Follow camera, the pass ahead; never after
 * a pass the two ways, the television's or Follow camera's */
static void test_when_the_watched_car_goes_after_the_track(void)
{
    for (int follow = 0; follow <= 1; follow++) {
        CHECK_EQ_INT(cars_after_track(follow, 1, 0), 0);
        CHECK_EQ_INT(cars_after_track(follow, 1, 1), 1);
    }
    CHECK_EQ_INT(cars_after_track(1, 0, 0), 0);
    CHECK_EQ_INT(cars_after_track(1, 0, 1), 1);
    CHECK_EQ_INT(cars_after_track(0, 0, 1), 0);
}

/* which passes the two ways paint the cars by their distance to the eye: the television's, and Follow camera's when the
 * car is seen from outside (spun, sideways, looking back). From inside the car it is not painted at all */
static void test_which_passes_paint_by_eye(void)
{
    CHECK_EQ_INT(cars_by_eye_pass(0, 1, 0), 1);   /* television */
    CHECK_EQ_INT(cars_by_eye_pass(1, 0, 1), 1);   /* Follow camera, a chase view */
    CHECK_EQ_INT(cars_by_eye_pass(1, 0, 0), 0);   /* Follow camera, inside the car */
    CHECK_EQ_INT(cars_by_eye_pass(0, 0, 1), 0);   /* the original's views */
}

static void test_each_car_once_whatever_is_called(void)
{
    /* no row of the watched car's called (the window short of it): at the end */
    pair(100, 120, 0, 0);
    paint(0, 130 * 6, (const int32_t[]){ 120 }, 1);
    CHECK_ORDER(1, 0);
    /* a rival whose row is never called is not drawn; the watched car beside it still is */
    pair(100, 101, 0, 0);
    paint(0, 130 * 6, (const int32_t[]){ 100 }, 1);
    CHECK_EQ_INT(painted, 1);
    CHECK_EQ_INT(order[0], 0);
    /* a row called twice */
    pair(100, 120, 0, 0);
    paint(0, 130 * 6, (const int32_t[]){ 100, 100, 120, 120, 100 }, 5);
    CHECK_ORDER(0, 1);
}

int main(void)
{
    test_the_watched_car_in_its_row();
    test_one_row();
    test_side_by_side_on_adjoining_rows();
    test_round_the_ring();
    test_each_car_once_whatever_is_called();
    test_when_the_watched_car_goes_after_the_track();
    test_which_passes_paint_by_eye();
    test_seen_from_another_node();
    test_flags();
    test_a_row_behind();
    test_the_ring();
    test_a_short_ring();
    test_beside_the_eye();
    return TEST_REPORT();
}

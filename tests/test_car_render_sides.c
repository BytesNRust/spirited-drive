/* port: a car beside a wide field's eye (car_render.h's port_reach): the exe's 004591d4 drops a car whose centre is
 * under 0x20 deep or more than twice its depth to the side, while half of it is still on a field wider than its
 * cone; with port_reach the car is drawn while any of it can be in front of the eye, its mark only in front. */
#include "game/race/car_draw.h"
#include "game/race/car_render.h"
#include "game/sys/port_profile.h"
#include "test.h"

#include <string.h>

static int bodies, tags;

static void body(void *ctx, Car *car, const int32_t matrix[9], const int32_t position[3])
{
    (void)ctx, (void)car, (void)matrix, (void)position;
    bodies++;
}
static void near_bit(void *ctx, uint32_t object, int on) { (void)ctx, (void)object, (void)on; }
static void vertex(void *ctx, uint32_t object, int32_t index, int32_t out[2])
{
    (void)ctx, (void)object, (void)index;
    out[0] = out[1] = 0;
}
static void point(void *ctx, Car *car, int32_t camera[3], int32_t screen[2])
{
    (void)ctx;
    memcpy(camera, car->camera_position, 3 * sizeof *camera);
    screen[0] = screen[1] = 0;
}
static void trail(void *ctx, const int32_t offset[2]) { (void)ctx, (void)offset; }
static void tag(void *ctx, int32_t x, int32_t y, int32_t slot, int32_t z)
{
    (void)ctx, (void)x, (void)y, (void)slot, (void)z;
    tags++;
}

static const int32_t IDENTITY[9] = { 0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x10000 };

/* drawn (1) or not, and whether its mark was */
static int drawn_slot(int32_t slot, int32_t x, int32_t z, int32_t reach, int *tagged)
{
    static Car car;
    memset(&car, 0, sizeof car);
    car.index = slot;
    car.camera_position[0] = x, car.camera_position[2] = z;
    const CarRenderOps ops = { NULL, body, near_bit, vertex, point, trail, tag };
    const CarRenderInputs in = { IDENTITY, 0, 0, 1, 8, 0, reach };
    int32_t world[9];
    bodies = tags = 0;
    car_render(&ops, &in, &car, 0, world);
    *tagged = tags;
    return bodies;
}

static int drawn(int32_t x, int32_t z, int32_t reach, int *tagged)
{
    return drawn_slot(1, x, z, reach, tagged);
}

enum { REACH = 300 };

static void test_exe_culls(void)
{
    int t;
    CHECK_EQ_INT(drawn(0, 0x100, 0, &t), 1);
    CHECK_EQ_INT(t, 1);
    CHECK_EQ_INT(drawn(0x300, 0x100, 0, &t), 0);   /* more than 2z to the side */
    CHECK_EQ_INT(drawn(0x80, 0x10, 0, &t), 0);     /* under 0x20 deep */
}

static void test_reach_keeps_a_car_beside(void)
{
    int t;
    CHECK_EQ_INT(drawn(0x300, 0x100, REACH, &t), 1);   /* to the side: drawn, marked */
    CHECK_EQ_INT(t, 1);
    CHECK_EQ_INT(drawn(0x200, -REACH + 1, REACH, &t), 1);   /* its centre just behind the eye, its nose ahead */
    CHECK_EQ_INT(t, 0);                                     /* no mark: its centre is not on the screen */
    CHECK_EQ_INT(drawn(0x200, -REACH - 1, REACH, &t), 0);   /* wholly behind */
    CHECK_EQ_INT(drawn(0, 0x5a01, REACH, &t), 0);           /* the far limit as it was */
    /* the followed car (slot 0): the bumper view's eye inside it, culled as the exe */
    CHECK_EQ_INT(drawn_slot(0, 0, -0x40, REACH, &t), 0);
    CHECK_EQ_INT(drawn_slot(0, 0x300, 0x100, REACH, &t), 0);
}

/* the race's own car draw takes the render scale's distance too (car_draw.h): the cut moves out, a car past the exe's cut shows at a scale of 2 */
static void test_scale_moves_the_cut(void)
{
    int t;
    car_draw_set_distance_scale(1);
    CHECK_EQ_INT(drawn(0, 0x5a01, 0, &t), 0);
    CHECK_EQ_INT(drawn(0, 0x5a01, REACH, &t), 0);
    car_draw_set_distance_scale(2);
    CHECK_EQ_INT(drawn(0, 0x5a01, 0, &t), 1);
    CHECK_EQ_INT(drawn(0, 0x5a01, REACH, &t), 1);
    CHECK_EQ_INT(drawn(0, 2 * 0x5a00 + 1, 0, &t), 0);
    car_draw_set_distance_scale(1);
}

/* the model a car is drawn with (car->far, the low detail one): the exe's switch by distance, and in Restomod (car_draw_set_all_high) never, in the view and in the mirror, so a car does not
 * change shape on its way near; the cut (a car too far is not drawn) is the same either way, and the lamps' far path still knows a car is past the exe's distance (car_draw_beyond_far) */
static int far_of(int mirror, int32_t slot, int32_t z)
{
    static Car car;
    memset(&car, 0, sizeof car);
    car.index = slot;
    car.camera_position[2] = z;
    const CarRenderOps ops = { NULL, body, near_bit, vertex, point, trail, tag };
    const CarRenderInputs in = { IDENTITY, 0, 0, 1, 8, 0, 0 };
    int32_t world[9];
    bodies = tags = 0;
    car.far = 0x55;   /* not set by a car that is not drawn */
    car_render(&ops, &in, &car, mirror, world);
    return bodies == 0 ? -1 : car.far;
}

static void test_the_low_model_by_distance_and_never_in_restomod(void)
{
    car_draw_set_distance_scale(1);
    car_draw_set_all_high(0);
    CHECK_EQ_INT(far_of(0, 1, CAR_FAR_Z), 0);
    CHECK_EQ_INT(far_of(0, 1, CAR_FAR_Z + 1), 1);       /* the exe's: low past 0x1900 */
    CHECK_EQ_INT(far_of(0, 2, CAR_FAR_Z + 1), 0);       /* slot 2 is always near */
    CHECK_EQ_INT(far_of(1, 1, CAR_MIRROR_FAR_Z), 0);
    CHECK_EQ_INT(far_of(1, 1, CAR_MIRROR_FAR_Z + 1), 1);   /* the mirror's, much nearer */
    car_draw_set_all_high(1);
    CHECK_EQ_INT(far_of(0, 1, CAR_FAR_Z + 1), 0);
    CHECK_EQ_INT(far_of(0, 1, CAR_MAX_Z), 0);
    CHECK_EQ_INT(far_of(1, 1, CAR_MIRROR_FAR_Z + 1), 0);
    CHECK_EQ_INT(far_of(1, 1, CAR_MIRROR_MAX_Z), 0);
    CHECK_EQ_INT(far_of(0, 1, CAR_MAX_Z + 1), -1);       /* the cut stays */
    CHECK_EQ_INT(far_of(1, 1, CAR_MIRROR_MAX_Z + 1), -1);
    car_draw_set_distance_scale(2);
    CHECK_EQ_INT(far_of(0, 1, 2 * CAR_FAR_Z + 1), 0);
    car_draw_set_all_high(0);
    CHECK_EQ_INT(far_of(0, 1, 2 * CAR_FAR_Z + 1), 1);
    CHECK_EQ_INT(far_of(0, 1, 2 * CAR_FAR_Z), 0);
    car_draw_set_distance_scale(1);
}

static void test_the_lamps_still_know_a_car_is_far(void)
{
    for (int high = 0; high <= 1; high++) {
        car_draw_set_all_high(high);
        CHECK_EQ_INT(car_draw_beyond_far(0, CAR_FAR_Z, 0), 0);
        CHECK_EQ_INT(car_draw_beyond_far(0, CAR_FAR_Z + 1, 0), 1);   /* (the last argument: slot 2, always near) the model does not change it: far traffic's pair of lights and the far police's flash go by this */
        CHECK_EQ_INT(car_draw_beyond_far(0, CAR_FAR_Z + 1, 1), 0);
        CHECK_EQ_INT(car_draw_beyond_far(1, CAR_MIRROR_FAR_Z + 1, 0), 1);
        CHECK_EQ_INT(car_draw_low_model(0, CAR_FAR_Z + 1, 0), !high);
        CHECK_EQ_INT(car_draw_low_model(1, CAR_MIRROR_FAR_Z + 1, 0), !high);
    }
    car_draw_set_all_high(0);
}

/* port (Restomod '26): the cut follows the view distance: a car is drawn as far as the road is (the segments drawn, CAR_ROAD_DEPTH_PER_SEGMENT deep each, and one more to the fog), not as far as the render
 * scale says; 0 segments (Stock, Restored, no race) keeps the exe's and the scale's. The mirror's own cut stays */
static void test_the_cut_follows_the_view_distance(void)
{
    int t;
    car_draw_set_distance_scale(1);
    car_draw_set_road_reach(0);
    CHECK_EQ_INT(car_draw_max_z(1), CAR_MAX_Z);
    CHECK_EQ_INT(drawn(0, 40000, 0, &t), 0);                              /* the exe's cut at a scale of 1: half way along Ultra's road */
    car_draw_set_road_reach(56);
    CHECK_EQ_INT(car_draw_max_z(1), 57 * CAR_ROAD_DEPTH_PER_SEGMENT);
    CHECK_EQ_INT(drawn(0, 40000, 0, &t), 1);                              /* Ultra's 56 segments: drawn out to the road's end */
    CHECK_EQ_INT(drawn(0, car_draw_max_z(1) + 1, 0, &t), 0);
    CHECK_EQ_INT(drawn(0, car_draw_max_z(1), 0, &t), 1);
    CHECK_EQ_INT(drawn(0, 40000, REACH, &t), 1);                          /* a wide field's too */
    car_draw_set_distance_scale(3);
    CHECK_EQ_INT(car_draw_max_z(3), 57 * CAR_ROAD_DEPTH_PER_SEGMENT);     /* not the scale's 3 x CAR_MAX_Z: it follows the road */
    car_draw_set_distance_scale(1);
    car_draw_set_road_reach(8);
    CHECK_EQ_INT(drawn(0, 9 * CAR_ROAD_DEPTH_PER_SEGMENT + 1, 0, &t), 0);   /* a short view: the cars go with the road */
    CHECK_EQ_INT(drawn(0, 9 * CAR_ROAD_DEPTH_PER_SEGMENT, 0, &t), 1);
    car_draw_set_road_reach(0);
    CHECK_EQ_INT(drawn(0, CAR_MAX_Z + 1, 0, &t), 0);
}

/* port: Restomod's far traffic seen from behind gets its pair of tail lamps; the low model (its own red), a car facing the camera, a car behind the eye, a lamp not lit, a halo
 * not allowed or a rectangle without area do not */
static void test_the_far_tail_lamps(void)
{
    CHECK_EQ_INT(car_draw_far_tail_wanted(1, 0, 5, 0), 1);
    CHECK_EQ_INT(car_draw_far_tail_wanted(0, 0, 5, 0), 0);   /* not far traffic */
    CHECK_EQ_INT(car_draw_far_tail_wanted(1, 1, 5, 0), 0);   /* the low model was drawn */
    CHECK_EQ_INT(car_draw_far_tail_wanted(1, 0, 0, 0), 0);   /* no lit tail entry */
    CHECK_EQ_INT(car_draw_far_tail_wanted(1, 0, 5, 1), 0);   /* lit only by the rain by day */
    CHECK_EQ_INT(car_draw_far_tail_drawn(1, 0, 0, 1), 1);
    CHECK_EQ_INT(car_draw_far_tail_drawn(0, 0, 0, 1), 0);
    CHECK_EQ_INT(car_draw_far_tail_drawn(1, 1, 0, 1), 0);    /* behind the eye */
    CHECK_EQ_INT(car_draw_far_tail_drawn(1, 0, 1, 1), 0);    /* facing the camera: its headlights' pair instead */
    CHECK_EQ_INT(car_draw_far_tail_drawn(1, 0, 0, 0), 0);
}

/* port: only Restomod's cars are the high model and cut by the road; Stock and Restored (and a guest forced into either) keep the exe's switch and the render scale's cut */
static void test_stock_and_restored_keep_the_exes_cars(void)
{
    for (int mode = PROFILE_STOCK; mode <= PROFILE_RESTOMOD; mode++) {
        car_draw_set_distance_scale(1);
        car_draw_follow_profile(mode, 56);
        const int restomod = mode == PROFILE_RESTOMOD;
        CHECK_EQ_INT(car_draw_low_model(0, CAR_FAR_Z + 1, 0), !restomod);
        CHECK_EQ_INT(car_draw_max_z(1), restomod ? 57 * CAR_ROAD_DEPTH_PER_SEGMENT : CAR_MAX_Z);
    }
    car_draw_follow_profile(PROFILE_STOCK, 0);
}

int main(void)
{
    test_the_far_tail_lamps();
    test_stock_and_restored_keep_the_exes_cars();
    test_the_cut_follows_the_view_distance();
    test_the_low_model_by_distance_and_never_in_restomod();
    test_the_lamps_still_know_a_car_is_far();
    test_exe_culls();
    test_reach_keeps_a_car_beside();
    test_scale_moves_the_cut();
    return TEST_REPORT();
}

/* The Modern preset's steering (steer_curve.h): the stick through a linearity curve onto the car's own 33 analog steps (analog_steer.h), each reached by the least push of the stick.
 * The pushes are checked through the game's own reading of the stick (joy_pad_read) and the race's reading of its word (car_control.c's centred), not through the table that made them.
 *   test_steer_curve */
#include "game/sys/analog_steer.h"
#include "game/sys/joy_calibrate.h"
#include "game/sys/joy_pad.h"
#include "game/sys/steer_curve.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { MIDDLE = 0x8000, TOP = 0xffff, STICK_MAX = 32767, STICK_MIN = -32768, KEY_WORD_RIGHT = 0x3c };

static int failures;
#define CHECK_EQ(got, want)                                                                                       \
    do {                                                                                                          \
        const long g_ = (long)(got), w_ = (long)(want);                                                           \
        if (g_ != w_) {                                                                                           \
            fprintf(stderr, "%s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #got, g_, w_);                     \
            failures++;                                                                                           \
        }                                                                                                         \
    } while (0)
#define CHECK(cond) CHECK_EQ(!!(cond), 1)

static int32_t the_axis[JOY_AXES];

static int32_t read_pad(void *ctx, int32_t device, uint32_t *buttons, int32_t axis[JOY_AXES])
{
    (void)ctx, (void)device;
    *buttons = 0;
    memcpy(axis, the_axis, sizeof the_axis);
    return 1;
}

/* the steering position the race gets from a stick offset: the pad as the port calibrates it (drive_joy.c), the word input_read.c makes of x
 * (x + 0x20, 6 bits) and car_control.c's centred (no zero step on the high side) */
static int position_of(int offset)
{
    JoyState j;
    memset(&j, 0, sizeof j);
    j.x_min = j.y_min = j.z_min = j.r_min = 0;
    j.x_max = j.y_max = j.z_max = j.r_max = TOP;
    j.x_mid = j.y_mid = j.z_mid = MIDDLE;
    j.raw_axes = j.upright = 1;
    joy_calibrate(&j, 0);
    JoyStart start;
    memset(&start, 0, sizeof start);
    start.present = 1;
    const JoyOps ops = { NULL, read_pad, NULL };
    the_axis[0] = MIDDLE + offset;
    the_axis[1] = the_axis[2] = the_axis[3] = MIDDLE;
    joy_pad_read(&j, &start, &ops);
    const int word = (j.pad_x + 0x20) & 0x3f;
    const int v = word - 0x20;
    return v > 0 ? v + 1 : v;
}

/* the positions the Modern steering uses: the dead centre, then 2..32 either way but the one whose word (0x3c) the race reads as the right key */
static int allowed(int p)
{
    const int a = p < 0 ? -p : p;
    return a == 0 || (a >= 2 && a <= 32 && a != 29);
}

static void test_the_steps_are_the_cars_own(void)
{
    CHECK_EQ(analog_steer_target(0), 0x3333);   /* the exe's step 0, which the centre's word (a key's) never reaches */
    CHECK_EQ(analog_steer_target(1), 0x6666);
    CHECK_EQ(analog_steer_target(-3), -0x10000);
    CHECK_EQ(analog_steer_target(13), 0x78000);
    CHECK_EQ(analog_steer_target(32), 0x1c8000);
    CHECK_EQ(analog_steer_target(-32), -0x1c8000);
    CHECK_EQ(analog_steer_target(-1), -0x6666);
    CHECK_EQ(analog_steer_target(40), 0x1c8000);
}

static void test_each_position_is_reached_by_the_least_push(void)
{
    for (int p = -32; p <= 32; p++) {
        if (!allowed(p)) continue;
        const int push = steer_curve_push(p);
        CHECK_EQ(position_of(push), p);
        if (p == 0) {
            CHECK_EQ(push, 0);
            continue;
        }
        const int less = push > 0 ? push - 1 : push + 1;
        const int before = position_of(less);
        CHECK(before > -33 && (before < 0 ? -before : before) < (p < 0 ? -p : p));   /* one step less of the stick falls short of it */
    }
}

static void test_a_position_the_stick_cannot_hold_is_left_out(void)
{
    CHECK_EQ(steer_curve_push(29), 0);
    CHECK_EQ(steer_curve_push(-29), 0);
    CHECK_EQ(steer_curve_push(1), 0);
    CHECK_EQ(steer_curve_push(40), 0);
}

static void test_the_curve_ends(void)
{
    for (int lin = 100; lin <= 300; lin += 50) {
        CHECK_EQ(steer_curve(0, lin), 0);
        CHECK_EQ(position_of(steer_curve(STICK_MAX, lin)), 32);
        CHECK_EQ(position_of(steer_curve(STICK_MIN, lin)), -32);
    }
}

/* the position with the target nearest to the stick's share raised to the linearity, found by trying them all */
static int nearest_position(int s, int lin)
{
    const double end = s < 0 ? 32768.0 : 32767.0;
    const double f = pow(fabs((double)s) / end, lin / 100.0);
    const double t = f * 0x1c8000;
    int best = 0;
    double gap = fabs(t);
    for (int p = 2; p <= 32; p++) {
        if (!allowed(p)) continue;
        const double d = fabs(analog_steer_target(p) - t);
        if (d < gap) gap = d, best = p;
    }
    return s < 0 ? -best : best;
}

static void test_the_stick_goes_to_the_nearest_step(void)
{
    for (int lin = 100; lin <= 300; lin += 25)
        for (int s = -32768; s <= 32767; s += 97) {
            const int got = position_of(steer_curve(s, lin));
            const int want = nearest_position(s, lin);
            if (got != want) {
                const double e = fabs((double)analog_steer_target(got) - (double)analog_steer_target(want));
                CHECK(e < 1.0);   /* only a tie may go either way */
            }
        }
}

static void test_the_curve_never_goes_back_and_is_the_same_either_way(void)
{
    for (int lin = 100; lin <= 300; lin += 100) {
        int last = 0;
        for (int s = 0; s <= STICK_MAX; s += 53) {
            const int p = position_of(steer_curve(s, lin));
            CHECK(p >= last);
            last = p;
            CHECK_EQ(-position_of(steer_curve(-s, lin)), p);
        }
    }
}

static void test_more_linearity_steers_less_through_the_middle(void)
{
    const int half = STICK_MAX / 2;
    const int linear = position_of(steer_curve(half, 100)), eased = position_of(steer_curve(half, 200)), more = position_of(steer_curve(half, 300));
    CHECK(linear > eased);
    CHECK(eased > more);
    CHECK_EQ(steer_curve(half, 100), steer_curve(half, 100));
}

static void test_a_linearity_out_of_range_is_kept_to_it(void)
{
    CHECK_EQ(steer_curve(12345, 0), steer_curve(12345, 100));
    CHECK_EQ(steer_curve(12345, 50), steer_curve(12345, 100));
    CHECK_EQ(steer_curve(12345, 999), steer_curve(12345, 300));
    CHECK_EQ(steer_curve(-12345, -7), steer_curve(-12345, 100));
}

int main(void)
{
    test_the_steps_are_the_cars_own();
    test_each_position_is_reached_by_the_least_push();
    test_a_position_the_stick_cannot_hold_is_left_out();
    test_the_curve_ends();
    test_the_stick_goes_to_the_nearest_step();
    test_the_curve_never_goes_back_and_is_the_same_either_way();
    test_more_linearity_steers_less_through_the_middle();
    test_a_linearity_out_of_range_is_kept_to_it();
    if (failures != 0) {
        fprintf(stderr, "test_steer_curve: %d failures\n", failures);
        return 1;
    }
    printf("test_steer_curve: ok\n");
    return 0;
}

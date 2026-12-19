#include "game/sys/steer_curve.h"

#include <math.h>
#include <string.h>

#include "game/sys/analog_steer.h"
#include "game/sys/joy_calibrate.h"
#include "game/sys/joy_pad.h"

enum { MIDDLE = 0x8000, TOP = 0xffff, STICK_MAX = 32767, STICK_MIN = -32768, FIRST = 2, LAST = 32, RIGHT_KEY_POS = 29, WORD_BITS = 0x3f, WORD_CENTRE = 0x20 };

static int32_t the_axis[JOY_AXES];

static int32_t read_stick(void *ctx, int32_t device, uint32_t *buttons, int32_t axis[JOY_AXES])
{
    (void)ctx, (void)device;
    *buttons = 0;
    memcpy(axis, the_axis, sizeof the_axis);
    return 1;
}

/* the position the race gets from a push: the pad's x as the game reads it, its word (input_read.c: x + 0x20, 6 bits) and car_control.c's centred */
static int position_of(int push)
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
    const JoyOps ops = { NULL, read_stick, NULL };
    the_axis[0] = MIDDLE + push;
    the_axis[1] = the_axis[2] = the_axis[3] = MIDDLE;
    joy_pad_read(&j, &start, &ops);
    const int v = ((j.pad_x + WORD_CENTRE) & WORD_BITS) - WORD_CENTRE;
    return v > 0 ? v + 1 : v;
}

static int allowed(int far)
{
    return far >= FIRST && far <= LAST && far != RIGHT_KEY_POS;
}

static int table[2][LAST + 1];   /* [0] to the right, [1] to the left: the least push (its size) of each position */
static int built;

/* the least push (size) that reaches position far on a side, by halving: the position never falls as the push grows */
static int least(int far, int side)
{
    const int sign = side == 0 ? 1 : -1;
    int low = 0, high = side == 0 ? STICK_MAX : -STICK_MIN;
    while (low < high) {
        const int mid = (low + high) / 2;
        const int got = sign * position_of(sign * mid);
        if (got >= far) high = mid; else low = mid + 1;
    }
    return low;
}

static void build(void)
{
    for (int side = 0; side < 2; side++)
        for (int far = FIRST; far <= LAST; far++) table[side][far] = allowed(far) ? least(far, side) : 0;
    built = 1;
}

int steer_curve_push(int pos)
{
    const int far = pos < 0 ? -pos : pos;
    if (!allowed(far)) return 0;
    if (!built) build();
    return pos < 0 ? -table[1][far] : table[0][far];
}

int steer_curve(int s, int linearity)
{
    if (s == 0) return 0;
    const int lin = linearity < STEER_LINEARITY_MIN ? STEER_LINEARITY_MIN : linearity > STEER_LINEARITY_MAX ? STEER_LINEARITY_MAX : linearity;
    const double end = s < 0 ? -(double)STICK_MIN : (double)STICK_MAX;
    const double share = fabs((double)s) / end;
    const double want = pow(share > 1.0 ? 1.0 : share, lin / 100.0) * ANALOG_STEER_FULL;
    int best = 0;
    double gap = want;   /* the centre's lock is none (its word is a key's) */
    for (int far = FIRST; far <= LAST; far++) {
        if (!allowed(far)) continue;
        const double d = fabs(analog_steer_target(far) - want);
        if (d < gap) gap = d, best = far;
    }
    if (best == LAST) return s < 0 ? STICK_MIN : STICK_MAX;   /* the full lock is the stick's end, not the least push that reaches it: the screens read 100 % */
    return steer_curve_push(s < 0 ? -best : best);
}

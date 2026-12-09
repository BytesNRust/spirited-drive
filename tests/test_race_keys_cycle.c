/* The pad's Next car and Previous car (their virtual keys RACE_KEYS_PAD_NEXT_CAR and RACE_KEYS_PAD_PREV_CAR): the view
 * goes to the next car of the race as Alt + Ctrl + n does, once a press, wrapping, and only to cars that chord may take
 * (cars 3 to 8 only in a race of more than two cars: race type above 1). */
#include "game/race/race_keys.h"
#include "test.h"

#include <string.h>

typedef struct {
    int followed, changed;
    int32_t last;
} Calls;

static void op_follow(void *ctx, int32_t slot) { ((Calls *)ctx)->followed++, ((Calls *)ctx)->last = slot; }
static void op_changed(void *ctx) { ((Calls *)ctx)->changed++; }
static void op_nop(void *ctx) { (void)ctx; }
static void op_reset(void *ctx, int32_t player) { (void)ctx, (void)player; }
static void op_f1(void *ctx) { (void)ctx; }
static void op_screen(void *ctx, int32_t kind) { (void)ctx, (void)kind; }
static void op_detail(void *ctx, int32_t value) { (void)ctx, (void)value; }

static RaceKeysState press(RaceKeysState st, int key, int racers, int race_type, Calls *calls)
{
    const RaceKeysOps ops = { calls, op_follow, op_changed, op_nop, op_nop, op_reset, op_f1, op_screen, op_detail, op_nop, op_nop };
    uint8_t keys[256];
    memset(keys, 0, sizeof keys);
    if (key != 0) keys[key] = 1;
    RaceKeysInputs in;
    memset(&in, 0, sizeof in);
    in.keys = keys, in.humans = 1, in.high = 1, in.racers = racers, in.race_type = race_type;
    race_keys(&ops, &st, &in);
    return st;
}

static void next_wraps_and_acts_once(void)
{
    Calls c = { 0 };
    RaceKeysState st;
    race_keys_start(&st, NULL);
    st = press(st, RACE_KEYS_PAD_NEXT_CAR, 4, 2, &c);
    CHECK_EQ_INT(st.viewed, 1);
    CHECK_EQ_INT(c.last, 1);
    CHECK_EQ_INT(st.view_changed, 1);
    st = press(st, RACE_KEYS_PAD_NEXT_CAR, 4, 2, &c);   /* still held: no second step */
    CHECK_EQ_INT(st.viewed, 1);
    st = press(st, 0, 4, 2, &c);
    st = press(st, RACE_KEYS_PAD_NEXT_CAR, 4, 2, &c);
    CHECK_EQ_INT(st.viewed, 2);
    st = press(st, 0, 4, 2, &c), st = press(st, RACE_KEYS_PAD_NEXT_CAR, 4, 2, &c);
    st = press(st, 0, 4, 2, &c), st = press(st, RACE_KEYS_PAD_NEXT_CAR, 4, 2, &c);
    CHECK_EQ_INT(st.viewed, 0);   /* 3 then back to 0 */
    CHECK_EQ_INT(c.changed, 4);
}

static void previous_wraps_backwards(void)
{
    Calls c = { 0 };
    RaceKeysState st;
    race_keys_start(&st, NULL);
    st = press(st, RACE_KEYS_PAD_PREV_CAR, 4, 2, &c);
    CHECK_EQ_INT(st.viewed, 3);
    st = press(st, 0, 4, 2, &c), st = press(st, RACE_KEYS_PAD_PREV_CAR, 4, 2, &c);
    CHECK_EQ_INT(st.viewed, 2);
}

/* a race of the first two cars' kind (race type 1 or less) offers only cars 1 and 2, as Alt + Ctrl + n */
static void two_car_race_has_two(void)
{
    Calls c = { 0 };
    RaceKeysState st;
    race_keys_start(&st, NULL);
    st = press(st, RACE_KEYS_PAD_NEXT_CAR, 8, 1, &c);
    CHECK_EQ_INT(st.viewed, 1);
    st = press(st, 0, 8, 1, &c), st = press(st, RACE_KEYS_PAD_NEXT_CAR, 8, 1, &c);
    CHECK_EQ_INT(st.viewed, 0);
}

static void a_lone_car_stays(void)
{
    Calls c = { 0 };
    RaceKeysState st;
    race_keys_start(&st, NULL);
    st = press(st, RACE_KEYS_PAD_NEXT_CAR, 1, 2, &c);
    CHECK_EQ_INT(st.viewed, 0);
    CHECK_EQ_INT(c.changed, 0);
}

int main(void)
{
    next_wraps_and_acts_once();
    previous_wraps_backwards();
    two_car_race_has_two();
    a_lone_car_stays();
    return TEST_REPORT();
}

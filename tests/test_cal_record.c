/* cal_record: the Calibrate screen's recorder turns what the device did while it was open into the controls.cfg's cal_* values. */
#include "game/sys/cal_record.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* port_controls.c, which the defaults come from, reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { free(data); }

/* a wheel's reading: the raw axes 0 (steering), 2 (throttle) and 3 (brake) as 0..65535 */
static RawPad wheel(int steer, int gas, int brake)
{
    RawPad r;
    memset(&r, 0, sizeof r);
    r.axes = 4;
    r.axis[0] = (int16_t)(steer - 32768), r.axis[2] = (int16_t)(gas - 32768), r.axis[3] = (int16_t)(brake - 32768);
    return r;
}

static void feed(CalRecord *rec, int steer, int gas, int brake)
{
    const RawPad r = wheel(steer, gas, brake);
    cal_record_sample(rec, &r);
}

static void test_a_wheel_turned_lock_to_lock_and_pedals_pressed_is_measured(void)
{
    CalRecord rec;
    cal_record_start(&rec);
    feed(&rec, 33000, 60000, 65535);   /* the pedals rest high: released at 60000 and 65535 */
    feed(&rec, 5000, 20000, 65535);
    feed(&rec, 60000, 9000, 12000);
    feed(&rec, 32000, 60000, 65535);   /* centred again when the player is done */
    int steer[3], gas[2], brake[2];
    CHECK_EQ_INT(cal_record_steer(&rec, steer), 1);
    CHECK_EQ_INT(steer[0], 5000);
    CHECK_EQ_INT(steer[1], 32000);
    CHECK_EQ_INT(steer[2], 60000);
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_GAS, gas), 1);
    CHECK_EQ_INT(gas[0], 60000);   /* rest: where it was found */
    CHECK_EQ_INT(gas[1], 9000);    /* floor: the end it went toward */
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_BRAKE, brake), 1);
    CHECK_EQ_INT(brake[0], 65535);
    CHECK_EQ_INT(brake[1], 12000);
}

static void test_a_pedal_that_rests_low_has_its_floor_high(void)
{
    CalRecord rec;
    cal_record_start(&rec);
    feed(&rec, 32768, 1000, 0);
    feed(&rec, 32768, 50000, 40000);
    int gas[2], brake[2];
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_GAS, gas), 1);
    CHECK_EQ_INT(gas[0], 1000);
    CHECK_EQ_INT(gas[1], 50000);
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_BRAKE, brake), 1);
    CHECK_EQ_INT(brake[0], 0);
    CHECK_EQ_INT(brake[1], 40000);
}

static void test_what_barely_moved_is_not_measured(void)
{
    CalRecord rec;
    cal_record_start(&rec);
    feed(&rec, 32768, 60000, 65535);
    feed(&rec, 32900, 59000, 65500);   /* noise: no lock to lock, no pedal pressed */
    int steer[3], pedal[2];
    CHECK_EQ_INT(cal_record_steer(&rec, steer), 0);
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_GAS, pedal), 0);
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_BRAKE, pedal), 0);
    CalRecord none;
    cal_record_start(&none);
    CHECK_EQ_INT(cal_record_steer(&none, steer), 0);   /* no reading at all */
}

static void test_a_wheel_left_at_one_end_has_no_middle(void)
{
    CalRecord rec;
    cal_record_start(&rec);
    feed(&rec, 32768, 60000, 65535);
    feed(&rec, 60000, 60000, 65535);
    feed(&rec, 5000, 60000, 65535);
    feed(&rec, 5000, 60000, 65535);   /* finished at full left lock, not centred */
    int steer[3];
    CHECK_EQ_INT(cal_record_steer(&rec, steer), 0);
}

static void test_a_gamepad_and_a_device_without_the_axes_are_not_measured(void)
{
    CalRecord rec;
    cal_record_start(&rec);
    RawPad pad = wheel(0, 0, 0);
    pad.gamepad = 1;
    cal_record_sample(&rec, &pad);
    CHECK_EQ_INT(rec.samples, 0);
    RawPad two = wheel(0, 0, 0);
    two.axes = 2;
    cal_record_sample(&rec, &two);
    cal_record_sample(&rec, &two);
    int out[3];
    CHECK_EQ_INT(cal_record_steer(&rec, out), 0);   /* it has an axis 0, but the lock never moved */
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_GAS, out), 0);
    CHECK_EQ_INT(cal_record_pedal(&rec, PEDAL_BRAKE, out), 0);
}

static void test_apply_stores_the_measured_axes_for_the_chosen_device(void)
{
    CalRecord rec;
    cal_record_start(&rec);
    feed(&rec, 33000, 60000, 65535);
    feed(&rec, 5000, 9000, 65535);
    feed(&rec, 60000, 60000, 65535);
    feed(&rec, 32000, 60000, 65535);
    PortControls c = port_controls_defaults();
    snprintf(c.pad_guid, sizeof c.pad_guid, "030000004c050000cc09000000006800");
    CHECK_EQ_INT(cal_record_apply(&rec, &c), 2);   /* the steering and the throttle; the brake never moved */
    CHECK_EQ_INT(c.cal_set, CAL_STEER | CAL_GAS);
    CHECK(strcmp(c.cal_guid, c.pad_guid) == 0);
    CHECK_EQ_INT(c.cal_steer[1], 32000);
    CHECK_EQ_INT(c.cal_gas[1], 9000);
    c.cal_brake[0] = 100, c.cal_brake[1] = 200;
    CalRecord later;
    cal_record_start(&later);
    feed(&later, 32768, 60000, 65535);
    feed(&later, 32768, 60000, 20000);
    CHECK_EQ_INT(cal_record_apply(&later, &c), 1);   /* a later one measures only the brake: the other two stay */
    CHECK_EQ_INT(c.cal_set, CAL_STEER | CAL_GAS | CAL_BRAKE);
    CHECK_EQ_INT(c.cal_brake[1], 20000);
    CHECK_EQ_INT(c.cal_steer[1], 32000);
}

static void test_a_new_device_does_not_keep_the_old_ones_measures(void)
{
    PortControls c = port_controls_defaults();
    snprintf(c.pad_guid, sizeof c.pad_guid, "aaaa");
    CalRecord rec;
    cal_record_start(&rec);
    feed(&rec, 33000, 60000, 65535);
    feed(&rec, 5000, 9000, 65535);
    feed(&rec, 60000, 60000, 65535);
    feed(&rec, 32000, 60000, 65535);
    cal_record_apply(&rec, &c);
    snprintf(c.pad_guid, sizeof c.pad_guid, "bbbb");
    CalRecord only_brake;
    cal_record_start(&only_brake);
    feed(&only_brake, 32768, 60000, 65535);
    feed(&only_brake, 32768, 60000, 20000);
    CHECK_EQ_INT(cal_record_apply(&only_brake, &c), 1);
    CHECK_EQ_INT(c.cal_set, CAL_BRAKE);   /* aaaa's steering and throttle are gone, bbbb's brake is the whole measure */
    CHECK(strcmp(c.cal_guid, "bbbb") == 0);
}

static void test_nothing_measured_changes_nothing_and_clear_takes_it_all_away(void)
{
    PortControls c = port_controls_defaults();
    CalRecord rec;
    cal_record_start(&rec);
    feed(&rec, 32768, 60000, 65535);
    CHECK_EQ_INT(cal_record_apply(&rec, &c), 0);
    CHECK_EQ_INT(c.cal_set, 0);
    c.cal_set = CAL_STEER | CAL_GAS;
    c.cal_steer[0] = 1, c.cal_steer[1] = 2, c.cal_steer[2] = 3;
    snprintf(c.cal_guid, sizeof c.cal_guid, "abcd");
    cal_record_clear(&c);
    CHECK_EQ_INT(c.cal_set, 0);
    CHECK_EQ_INT(c.cal_steer[2], 0);
    CHECK_EQ_INT(c.cal_guid[0], 0);
}

int main(void)
{
    test_a_wheel_turned_lock_to_lock_and_pedals_pressed_is_measured();
    test_a_pedal_that_rests_low_has_its_floor_high();
    test_what_barely_moved_is_not_measured();
    test_a_wheel_left_at_one_end_has_no_middle();
    test_a_gamepad_and_a_device_without_the_axes_are_not_measured();
    test_apply_stores_the_measured_axes_for_the_chosen_device();
    test_a_new_device_does_not_keep_the_old_ones_measures();
    test_nothing_measured_changes_nothing_and_clear_takes_it_all_away();
    return TEST_REPORT();
}

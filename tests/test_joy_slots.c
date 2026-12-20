/* SPDX-License-Identifier: GPL-3.0-or-later */
/* joy_slots: which pads stay, which go and which are new when the device list changes. */
#include "game/platform/joy_slots.h"
#include "test.h"

/* the pause of the forces: a device that can pause its effects does; one that cannot (a wheel's driver without it) has them stopped and held back, else it
 * keeps pushing in the pause menu */
static void test_the_pause_of_the_forces(void)
{
    CHECK_EQ_INT(joy_forces_pause_way(1), JOY_PAUSE_DEVICE);
    CHECK_EQ_INT(joy_forces_pause_way(0), JOY_PAUSE_STOP);
}

int main(void)
{
    test_the_pause_of_the_forces();
    int from[4], gone[4];
    /* a second pad plugged in: the first keeps its slot */
    joy_slots_match((const uint32_t[]){ 7 }, 1, (const uint32_t[]){ 7, 9 }, 2, from, gone);
    CHECK_EQ_INT(from[0], 0);
    CHECK_EQ_INT(from[1], -1);
    CHECK_EQ_INT(gone[0], 0);
    /* the first of two unplugged: the second moves up to slot 0 and keeps its open device, the first is dropped */
    joy_slots_match((const uint32_t[]){ 7, 9 }, 2, (const uint32_t[]){ 9 }, 1, from, gone);
    CHECK_EQ_INT(from[0], 1);
    CHECK_EQ_INT(gone[0], 1);
    CHECK_EQ_INT(gone[1], 0);
    /* the only pad unplugged: nothing is left and it is dropped */
    joy_slots_match((const uint32_t[]){ 7 }, 1, (const uint32_t[]){ 0 }, 0, from, gone);
    CHECK_EQ_INT(gone[0], 1);
    /* plugged in again: a new id, a new slot, nothing carried */
    joy_slots_match((const uint32_t[]){ 0 }, 0, (const uint32_t[]){ 12 }, 1, from, gone);
    CHECK_EQ_INT(from[0], -1);
    /* a pad replaced by another at once: the old is dropped, the new is new */
    joy_slots_match((const uint32_t[]){ 7 }, 1, (const uint32_t[]){ 8 }, 1, from, gone);
    CHECK_EQ_INT(from[0], -1);
    CHECK_EQ_INT(gone[0], 1);
    /* the same lists: all stay in place */
    joy_slots_match((const uint32_t[]){ 3, 4, 5 }, 3, (const uint32_t[]){ 3, 4, 5 }, 3, from, gone);
    CHECK(from[0] == 0 && from[1] == 1 && from[2] == 2 && !gone[0] && !gone[1] && !gone[2]);
    /* a repeated id (never by SDL) is carried once */
    joy_slots_match((const uint32_t[]){ 3 }, 1, (const uint32_t[]){ 3, 3 }, 2, from, gone);
    CHECK(from[0] == 0 && from[1] == -1);
    /* the forces' way: a wheel's constant force is its own; Linux's pad (a sine made of rumble, no constant force) rumbles; a Mac or Windows pad rumbles; a sine alone is used when there is nothing else */
    CHECK_EQ_INT(joy_forces_pick(1, 1, 0), JOY_FORCES_HAPTIC);
    CHECK_EQ_INT(joy_forces_pick(1, 0, 0), JOY_FORCES_HAPTIC);
    CHECK_EQ_INT(joy_forces_pick(0, 1, 1), JOY_FORCES_RUMBLE);
    CHECK_EQ_INT(joy_forces_pick(0, 0, 1), JOY_FORCES_RUMBLE);
    CHECK_EQ_INT(joy_forces_pick(0, 1, 0), JOY_FORCES_HAPTIC);
    /* the steady steering force: a wheel gets it on its steering axis alone, the level signed by x (Invert FFB already applied), never a y that would weaken it;
     * a stick keeps the two-axis push and the strength of the larger */
    JoyVectorForce f = joy_vector_force(1, 40, -80);
    CHECK(f.steering_axis == 1 && f.dir_y == 0 && f.percent == 40);
    f = joy_vector_force(1, -25, 0);
    CHECK(f.steering_axis == 1 && f.percent == -25);
    f = joy_vector_force(1, 0, -100);   /* x = 0 with y < 0: no force at all, not the full-force kick */
    CHECK(f.steering_axis == 1 && f.percent == 0);
    f = joy_vector_force(0, -30, 60);
    CHECK(f.steering_axis == 0 && f.dir_x == -30 && f.dir_y == 60 && f.percent == 60);
    f = joy_vector_force(0, 70, -20);
    CHECK(f.dir_x == 70 && f.dir_y == -20 && f.percent == 70);
    CHECK_EQ_INT(joy_forces_pick(0, 0, 0), JOY_FORCES_NONE);
    /* the auto pick's order: force feedback, then a wheel, then a gamepad over a plain joystick, then more axes; a tie keeps SDL's order */
    int order[6];
    const JoyRankKey fanatec[] = { { 0, 0, 0, 2 }, { 1, 0, 0, 6 } };   /* the same GUID twice: the dead entry first in SDL's list, the one with force feedback and axes second */
    joy_rank_order(fanatec, 2, order);
    CHECK(order[0] == 1 && order[1] == 0);
    const JoyRankKey mixed[] = { { 0, 0, 0, 8 }, { 0, 0, 1, 6 }, { 0, 1, 0, 3 }, { 1, 0, 0, 2 } };   /* a joystick, a pad, a wheel with no force feedback, a stick with it */
    joy_rank_order(mixed, 4, order);
    CHECK(order[0] == 3 && order[1] == 2 && order[2] == 1 && order[3] == 0);
    const JoyRankKey same[] = { { 0, 0, 1, 6 }, { 0, 0, 1, 6 }, { 0, 0, 1, 6 } };
    joy_rank_order(same, 3, order);
    CHECK(order[0] == 0 && order[1] == 1 && order[2] == 2);
    const JoyRankKey wheel_pad[] = { { 0, 0, 1, 6 }, { 1, 1, 0, 3 } };   /* a pad plugged in beside a wheel: the wheel */
    joy_rank_order(wheel_pad, 2, order);
    CHECK(order[0] == 1 && order[1] == 0);
    joy_rank_order(NULL, 0, order);
    return TEST_REPORT();
}

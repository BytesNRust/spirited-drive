/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see joy_slots.h. */
#include "game/platform/joy_slots.h"

void joy_slots_match(const uint32_t *old_ids, int old_n, const uint32_t *new_ids, int new_n, int *from_old, int *dropped)
{
    for (int o = 0; o < old_n; o++) dropped[o] = 1;
    for (int n = 0; n < new_n; n++) {
        from_old[n] = -1;
        for (int o = 0; o < old_n; o++) {
            if (old_ids[o] != new_ids[n] || !dropped[o]) continue;   /* the first still-unclaimed old slot with this id */
            from_old[n] = o, dropped[o] = 0;
            break;
        }
    }
}

JoyForces joy_forces_pick(int constant, int sine, int rumble)
{
    if (constant) return JOY_FORCES_HAPTIC;
    if (rumble) return JOY_FORCES_RUMBLE;
    return sine ? JOY_FORCES_HAPTIC : JOY_FORCES_NONE;
}

JoyPause joy_forces_pause_way(int has_pause)
{
    return has_pause ? JOY_PAUSE_DEVICE : JOY_PAUSE_STOP;
}

JoyVectorForce joy_vector_force(int wheel, int x, int y)
{
    JoyVectorForce f = { 0, 0, 0, 0 };
    if (wheel) {
        f.steering_axis = 1, f.percent = x;
        return f;
    }
    f.dir_x = x, f.dir_y = y;
    const int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    f.percent = ax > ay ? ax : ay;
    return f;
}

static int rank_before(const JoyRankKey *a, const JoyRankKey *b)
{
    if (a->ffb != b->ffb) return a->ffb > b->ffb;
    if (a->wheel != b->wheel) return a->wheel > b->wheel;
    if (a->gamepad != b->gamepad) return a->gamepad > b->gamepad;
    return a->axes > b->axes;
}

void joy_rank_order(const JoyRankKey *keys, int n, int *order)
{
    for (int k = 0; k < n; k++) {   /* an insertion: stable, and the lists are a few devices */
        int at = k;
        while (at > 0 && rank_before(&keys[k], &keys[order[at - 1]])) order[at] = order[at - 1], at--;
        order[at] = k;
    }
}

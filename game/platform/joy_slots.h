/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the pads' slots when the devices change (a pad plugged in or out while the game runs): the game names a pad by its place in the list, so the ones still there keep what is open for them and the ones gone are closed. */
#ifndef TNFS_JOY_SLOTS_H
#define TNFS_JOY_SLOTS_H

#include <stdint.h>

/* `old_ids` (`old_n`) and `new_ids` (`new_n`) are the lists of device ids before and after. For each new slot n, from_old[n] is the old slot with the same id, or -1 (a new device). For each old slot o, dropped[o] is 1
 * when its id is not in the new list. The arrays are as long as their lists. */
void joy_slots_match(const uint32_t *old_ids, int old_n, const uint32_t *new_ids, int new_n, int *from_old, int *dropped);

/* The way a device's forces are felt. A haptic device with a constant force is a force-feedback wheel or stick: its own effects. Otherwise rumble when the device has it: Linux
 * calls an ordinary pad haptic too, with a sine the kernel makes out of rumble and no constant force, so the knocks and pushes would be lost there. Then a haptic device
 * with a sine alone. */
typedef enum { JOY_FORCES_NONE, JOY_FORCES_HAPTIC, JOY_FORCES_RUMBLE } JoyForces;

JoyForces joy_forces_pick(int constant, int sine, int rumble);

/* How the forces pause (the race's pause menu): a device with the haptic pause feature pauses its running effects and resumes them; one without it has them all stopped and the new
 * ones held back until the resume, which sends them again. Either way no effect is held back past the resume. */
typedef enum { JOY_PAUSE_DEVICE, JOY_PAUSE_STOP } JoyPause;

JoyPause joy_forces_pause_way(int has_pause);

/* The steady steering force (the game's x and y, percent, x with Invert FFB already applied). A wheel gets it on its steering axis alone: `percent` is x, signed, and there is no y (a
 * second axis weakens the steering force by up to 30 %, and x = 0 with y < 0 is a full-force kick in SDL's Logitech driver). A stick keeps the two-axis push (dir_x, dir_y), its strength the
 * larger of the two. */
typedef struct {
    int steering_axis;   /* 1: SDL_HAPTIC_STEERING_AXIS, `percent` signed; 0: the Cartesian push, `percent` its strength */
    int dir_x, dir_y;
    int percent;
} JoyVectorForce;

JoyVectorForce joy_vector_force(int wheel, int x, int y);

/* port: which device the game picks of several. The keys say what each is: force feedback (a constant force, as joy_forces_pick), SDL's wheel type, a gamepad, the number of axes. The order puts the
 * best first: force feedback, then a wheel, then a gamepad over a plain joystick, then more axes; a tie keeps the order it came in. order[k] is the index of the k-th best. A wheel's driver that lists
 * one model twice (one entry with the steering and the force, one without) gets the working one first. */
typedef struct { int ffb, wheel, gamepad, axes; } JoyRankKey;

void joy_rank_order(const JoyRankKey *keys, int n, int *order);

#endif

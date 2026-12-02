/* The joystick and its force-feedback stick for the game (game/sys/joy_*,
 * race_forces) on the platform's (platform.h). Without a joystick nothing is
 * found, the pad is not present and the race's force ops do nothing. */
#ifndef TNFS_DRIVE_JOY_H
#define TNFS_DRIVE_JOY_H

#include "game/race/input_read.h"
#include "game/race/race_state.h"
#include "game/sys/joy_start.h"

/* 0043c744 once (later calls do nothing): the first joystick, joyopt.cfg and
 * joystick.cfg from the config directory; without joystick.cfg (the
 * calibration screen, 0043bc00, dropped) the stick calibrated over its whole
 * travel about where it rests. controls are 0052ad26's words, put back to
 * the keys' when a joystick's were kept and there is no pad. */
void drive_joy_start(int16_t *controls, int16_t german);

const JoyStart *drive_joy_state(void);

/* port: the pad the game plays with is chosen again when the platform's devices change (a pad plugged in at any time, in the menus or in a race, is played with; a gamepad
 * is preferred to a plain joystick); the race's pad read does it, and the platform opens a gamepad plugged in at once, so its keys reach the menus too.
 * For a selector in the controller menu: the usable devices, and the one chosen (0, the default, is auto: the first gamepad, else the first joystick; a chosen device that is not
 * plugged in is auto until it is). drive_joy_choose takes effect at once and is not kept between games. */
typedef struct DriveJoyDevice {
    uint32_t id;       /* stays the same for a device while it is plugged in (platform_joy_id) */
    int gamepad;       /* 1 a gamepad (SDL's mapping), 0 a joystick or wheel */
    char name[JOY_NAME_SIZE];
} DriveJoyDevice;

int drive_joy_devices(DriveJoyDevice *out, int max);   /* the devices now, the ones auto would take first; how many */
void drive_joy_choose(uint32_t id);
uint32_t drive_joy_chosen(void);

/* The menus' joystick (input_on_keys): the block, 004fcdcc, 004bb908 and the read 0043d4c0 polls */
void drive_joy_menu(JoyState **j, int32_t *present, int32_t *device, const JoyOps **ops);

/* 0043d598 into the race's pad (004fce54, 004fce58, 004fce68) */
void drive_joy_pad_read(InputPad *pad);

/* The race's force ops on the stick, and 0052b320 (race->effects) set when
 * it opened. */
void drive_joy_install(RaceState *race);

#endif

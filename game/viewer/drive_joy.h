/* The joystick and its force-feedback stick for the game (game/sys/joy_*,
 * race_forces) on the platform's (platform.h). Without a joystick nothing is
 * found, the pad is not present and the race's force ops do nothing. */
#ifndef TNFS_DRIVE_JOY_H
#define TNFS_DRIVE_JOY_H

#include "game/race/input_read.h"
#include "game/race/race_state.h"
#include "game/sys/joy_start.h"
#include "game/sys/port_controls.h"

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
 * plugged in is auto until it is). drive_joy_choose takes effect at once and is not kept: the setting's owner stores the GUID and chooses it again when a game starts. */
typedef struct DriveJoyDevice {
    uint32_t id;       /* SDL's id: the same while the device stays plugged in, new when it is plugged in again */
    char guid[33];     /* its GUID as text: the same for the pad each time it is plugged in, what a choice is kept by */
    int gamepad;       /* 1 a gamepad (SDL's mapping), 0 a joystick or wheel */
    char name[JOY_NAME_SIZE];
    int in_use;        /* 1 the game plays with it now */
} DriveJoyDevice;

int drive_joy_devices(DriveJoyDevice *out, int max);   /* the devices now, the ones auto would take first; how many */
int drive_joy_in_use(DriveJoyDevice *out);             /* 1 and the device the game plays with (what the menus show), 0 when there is none */
void drive_joy_choose(const char *guid);               /* NULL or "": auto. A chosen pad that is unplugged is auto until it is plugged in again */
const char *drive_joy_chosen(void);                    /* the GUID chosen, "" for auto */

/* The menus' joystick (input_on_keys): the block, 004fcdcc, 004bb908 and the read 0043d4c0 polls */
void drive_joy_menu(JoyState **j, int32_t *present, int32_t *device, const JoyOps **ops);

/* 0043d598 into the race's pad (004fce54, 004fce58, 004fce68) */
void drive_joy_pad_read(InputPad *pad);

/* port (wheel fine steering): the wheel's steering as the last drive_joy_pad_read left it (platform_joy_fine), -32768 for none */
int32_t drive_joy_fine(void);

/* port: Controls Setup's Test feedback on the pad in use, with the strengths of c (the screen's, not the saved ones): step 0 opens the forces and pushes right, 1 pushes left, 2 ends and
 * leaves the forces as the game had them. 0 when the pad has no forces. A wheel (W5c) also has steps 3..6, each effect apart: the centring, a slip, the road's texture, an impact;
 * its steps 0 and 1 are the steering force each way. */
int32_t drive_joy_forces_test(const PortControls *c, int32_t step);

/* The race's force ops on the stick, and 0052b320 (race->effects) set when
 * it opened. */
void drive_joy_install(RaceState *race);

#endif

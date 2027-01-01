/* What platform_joy_sdl3.c (the devices) and platform_joy_forces_sdl3.c (their forces) share. */
#ifndef TNFS_PLATFORM_JOY_PRIVATE_H
#define TNFS_PLATFORM_JOY_PRIVATE_H

#include "game/sys/port_controls.h"

#include <SDL3/SDL.h>
#include <stdbool.h>

/* the devices */
const PortControls *joy_sdl3_bindings(void);   /* those of the device in use */
SDL_Joystick *joy_sdl3_device_of(int device);   /* the slot's, opened at the first ask; NULL for none */
bool joy_sdl3_wheel_of_id(SDL_JoystickID id);
int joy_sdl3_wheel_turn_of_id(SDL_JoystickID id);   /* the range SDL set, 0 when none */
bool joy_sdl3_lg_driver_of_id(SDL_JoystickID id);   /* SDL's own Logitech driver drives it */

/* the forces */
bool joy_sdl3_start_haptic(void);
bool joy_sdl3_forces_hold(const SDL_Joystick *j);   /* a device the list lost: 1 when the forces may be on it */
void joy_sdl3_update_wheel_spring(void);

#endif

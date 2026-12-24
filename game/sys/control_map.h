/* port: the pad's or wheel's raw buttons and axes turned into the virtual joystick the original reads (0043d598's
 * buttons and four axes) through the bindings (port_controls.h), plus the virtual keys they press. Pure: no SDL. */
#ifndef TNFS_CONTROL_MAP_H
#define TNFS_CONTROL_MAP_H

#include "game/sys/port_controls.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { RAW_MAX_BUTTONS = 32, RAW_MAX_AXES = 8, RAW_MAX_HATS = 2 };

/* A device as it is now. `gamepad`: the numbers are SDL_Gamepad's (the buttons SDL_GamepadButton, the axes
 * SDL_GamepadAxis: the sticks -32768..32767, the triggers 0..32767) and not a joystick's own. */
typedef struct {
    int gamepad;
    int wheel;                               /* SDL calls the device a wheel, whether or not it maps it as a gamepad: Auto's curve */
    int buttons, axes, hats;                 /* how many of the arrays below the device has */
    uint8_t button[RAW_MAX_BUTTONS];
    int16_t axis[RAW_MAX_AXES];
    int wheel_turn;                          /* a wheel: the degrees from lock to lock the device itself turns (the range SDL set on it); 0 = not known, taken as 900 */
    int overridden;                          /* the Device type setting changed `wheel`: SDL says the other (wheel ^ overridden) */
    uint8_t unreported[RAW_MAX_AXES];        /* a wheel's axis the device has sent nothing for yet: SDL reads it 0 until its first report, which is no position (set for wheels only) */
    uint8_t hat[RAW_MAX_HATS];               /* SDL's directions: up 1, right 2, down 4, left 8 */
} RawPad;

/* buttons: bit 0 gear up, 1 gear down, 2 camera, 3 handbrake, the rest as the original's pad had them; axis[0] the
 * steering, [1] the menus' vertical (a wheel's is its hat: its second axis is a pedal), [2] and [3] the pedals, each 0..0xffff (the steering 0x8000 at centre, a pedal
 * 0xffff released); keys: bit (1 << action) of ACT_HORN, ACT_PAUSE, ACT_RACE_MENU, ACT_NITRO, ACT_LOOK_BACK and the hotkeys' (ACT_MIRROR on) while their sources are down. */
/* port (wheel fine steering): `fine` is a wheel's steering in full resolution, -32767 (full left) .. 32767, the same turn as axis[0] less its middle; VIRTUAL_NO_FINE
 * for a gamepad, a stick that is not a wheel, or steering from a held button or hat (the keys' full lock). */
enum { VIRTUAL_NO_FINE = -32768 };
typedef struct { uint32_t buttons; int32_t axis[4]; uint32_t keys; int32_t fine; } VirtualPad;

/* Sources the device does not have (a number past its buttons or axes) are ignored. A wheel (not a gamepad) without
 * a controls.cfg (c->custom 0) passes its buttons and first four axes through as before (but [1], as above). */
VirtualPad control_map_apply(const PortControls *c, const RawPad *raw);

/* W4: a wheel's rotation (PortControls.wheel_rotation, 0 or out of range = 360) and the degrees its own turn is (RawPad.wheel_turn, 0 = 900).
 * control_map_wheel_stop: the steering axis value (0..32767, from the centre) at which a wheel is at the player's rotation, so at the full steer; 32767 for a
 * device that is not a wheel, or whose own turn is the rotation or less (the hardware's range does it). The software end stop. */
int control_map_wheel_rotation(const PortControls *c);
/* #549: whether the device is taken to be a wheel: the player's Device type, or with Auto what SDL says (`detected`) */
int control_map_is_wheel(const PortControls *c, int detected);
int control_map_wheel_stop(const PortControls *c, const RawPad *raw);
/* wheel bases that do not say they are one (#549): a Fanatec in a PlayStation compatibility mode */
int control_map_known_wheel(unsigned vendor, unsigned product);
/* SDL drives these Logitech wheels itself and can set their range (SDL_HIDAPI_LG4FF_RANGE); 1 for them */
int control_map_wheel_sets_range(unsigned vendor, unsigned product);

/* A wheel in the menus: its hat moves (dx, dy: -1, 0, 1; up is -1), Menu accept and Menu back are buttons (0 and 1 by default) and so are its gear paddles (the one that
 * shifts up accepts, the one that shifts down goes back); its steering and pedals give nothing there. 0 (and `out` untouched) for a gamepad or a device SDL does not call a wheel:
 * those are read as they were. */
typedef struct { int accept, back, dx, dy; } MenuInput;
int control_map_menu(const PortControls *c, const RawPad *raw, MenuInput *out);
/* port: what presses Menu accept or Menu back (`act`) on a wheel: the action's own sources (else the first or second button), and the gear up or down paddle,
 * less what the other menu action has as its own. The count, 0..3; the paddle is last. */
int control_map_menu_sources(const PortControls *c, PortAction act, ControlSource out[3]);

/* Capture a binding by pressing it. rest: the device's photo when the capture began; now: the one now. The first
 * source that has moved enough, else SRC_NONE: a button newly pressed (not with want_axis), a hat direction newly
 * held (not with want_axis), or an axis moved more than half its travel from its rest toward the end farther away,
 * the most moved if several. An axis is SRC_AXIS_FULL when want_axis (steering) or when it rests at an end
 * (a wheel's pedal), SRC_AXIS_POS / SRC_AXIS_NEG by the way it moved when it rests near its middle (a gamepad's
 * trigger); its `rest` is the photo's value. */
ControlSource control_map_detect(const RawPad *rest, const RawPad *now, bool want_axis);

/* `src` as source `slot` (0 or 1) of `act`, taken from whatever other action (or slot) of its group had it (Menu accept and Menu back are one group, every other action the other); the slots compact to
 * the first. A source is the same by kind and index (and a hat's direction). */
PortControls control_map_assign(const PortControls *c, PortAction act, int slot, ControlSource src);

/* control_map_assign, but a source taken from another action is replaced there by `old`, the source the action gave up
 * (a swap, so neither is left bare): not when `old` is none, or is one that action cannot use (a button for the steering
 * axis) or already has. */
PortControls control_map_swap(const PortControls *c, PortAction act, int slot, ControlSource src, ControlSource old);

/* port: `src` was just bound to Steer left or Steer right (`act`) and is a half of an axis: the other side gets the other half of the same axis (its rest and inversion kept),
 * so one push of a stick binds the steering both ways. It takes the place of the other side's own half-axis source if it has one, else its first free slot; a side with neither is
 * left as it is, and so is anything that is not a half-axis on a steering action. */
PortControls control_map_mirror_half(const PortControls *c, PortAction act, ControlSource src);

/* port: the words the controls screen shows. A source's name: SDL_Gamepad's own ("A", "RT", "Left X") when `gamepad`,
 * else "Button 5", "Axis 2-", "Hat 0 Left"; " inv" after an inverted axis; "-" for none. Cut to `size`. */
void control_map_source_name(const ControlSource *s, int gamepad, char *out, size_t size);
/* an action's sources, both, separated by ", " ("-" for none) */
void control_map_binding_text(const PortControls *c, PortAction act, int gamepad, char *out, size_t size);
const char *control_map_action_name(PortAction act);

/* port: a force the game asks for, in percent (-100..100, or 0..100 for a rumble), scaled to `strength` percent (0..100,
 * clamped): 100 leaves it, 0 is nothing, 50 halves it; cut toward zero, never past 100 either way. */
int control_map_force(int percent_game, int strength);
/* port: 1 when these settings let the steering force and a vibration together pass the wheel's top: the wheel adds them up, so the
 * stronger one hides the other (the Feedback page says so) */
int control_map_forces_clip(const PortControls *c);
/* port: a wheel's force level (-full..full) with the minimum force: a level of 0 stays 0, any other is lifted to `min_percent` of full at least, the rest of the range squeezed
 * above it, so the top stays the top. */
int control_map_min_force(int level, int min_percent, int full);
/* 1 when a gas or brake pedal is bound to something this device (not a gamepad) has: the virtual pad then has its two pedal axes, however few the
 * device's own are. */
int control_map_pedals_bound(const PortControls *c, int axes, int buttons, int hats);
/* ffb_invert for this device: a wheel's forces run the other way unless the player said so. The x of a force vector, and a kick's polar degrees, as sent. */
int control_map_ffb_inverted(const PortControls *c, int wheel);
int control_map_ffb_x(const PortControls *c, int wheel, int x);
int control_map_ffb_degrees(const PortControls *c, int wheel, int degrees);

/* port (speed sensitivity): the player's car's speed (16.16 m/s, its local velocity) while the race reads the pad for it, 0 otherwise: the steering counts for
 * speedsteer % less at 60 m/s and more, on any device and curve. Set before the read and put back to 0 after it. */
void control_map_set_speed(int32_t speed);

#endif

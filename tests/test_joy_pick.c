/* Which pad the game plays with, over SDL's virtual joysticks: a gamepad is chosen ahead of a plain joystick that SDL lists first (an RGB controller, a
 * wheel, vJoy), and the choice is made again when devices come or go, so a pad plugged in after the start is played with and one unplugged is let go.
 *   test_joy_pick */
#include "game/sys/port_controls.h"
#include "game/viewer/drive_joy.h"
#include "platform/platform.h"

#include "test.h"
#include "test_tmp.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { SETTLE_MS = 20, SETTLE_TRIES = 50 };

static SDL_JoystickID attach(SDL_JoystickType type, const char *name, int axes, int buttons)
{
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = (Uint16)type;
    d.naxes = (Uint16)axes;
    d.nbuttons = (Uint16)buttons;
    d.name = name;
    d.vendor_id = 0x1234;
    d.product_id = 0;
    for (const char *c = name; *c != '\0'; c++) d.product_id = (Uint16)(d.product_id * 31 + (unsigned char)*c);   /* its own GUID, as two models of pad have */
    return SDL_AttachVirtualJoystick(&d);
}

static int rumbles;   /* the pad's motors turned on */
static int motor_low, motor_high;   /* what they were last set to */

static bool SDLCALL on_rumble(void *userdata, Uint16 low, Uint16 high)
{
    (void)userdata;
    if (low != 0 || high != 0) rumbles++;
    motor_low = low, motor_high = high;
    return true;
}

static SDL_JoystickID attach_rumbling(const char *name)
{
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = (Uint16)SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = (Uint16)SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = (Uint16)SDL_GAMEPAD_BUTTON_COUNT;
    d.name = name;
    d.vendor_id = 0x1234;
    d.product_id = 0x5678;
    d.Rumble = on_rumble;
    return SDL_AttachVirtualJoystick(&d);
}

/* SDL says a device came or went through its events: pumped until the game's list has moved (or given up) */
static void settle(unsigned from)
{
    for (int k = 0; k < SETTLE_TRIES && platform_joy_generation() == from; k++) SDL_Delay(SETTLE_MS);
}

/* The first look with no pad answers at once (it once waited 300 ms on every start for a pad macOS might announce late), and a pad announced after it
 * is still found and played with: SDL's event for it moves the list, as a pad plugged in later does. */
static void test_a_start_with_no_pad_answers_at_once_and_a_late_pad_is_still_found(void)
{
    enum { AT_ONCE_MS = 150 };
    const Uint64 before = SDL_GetTicks();
    CHECK_EQ_INT(platform_joy_count(), 0);   /* the first look: the subsystem starts here */
    CHECK(SDL_GetTicks() - before < AT_ONCE_MS);
    const unsigned generation = platform_joy_generation();
    const SDL_JoystickID pad = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Slow Pad", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);
    CHECK(pad != 0);
    settle(generation);
    CHECK(platform_joy_generation() != generation);
    CHECK_EQ_INT(platform_joy_count(), 1);
    CHECK(platform_joy_is_gamepad(0));
    char name[64];
    CHECK(platform_joy_caps(0, name, sizeof name, NULL, NULL));
    CHECK(strcmp(name, "Slow Pad") == 0);
    const unsigned attached = platform_joy_generation();
    SDL_DetachVirtualJoystick(pad);
    settle(attached);
    CHECK_EQ_INT(platform_joy_count(), 0);
}

static void test_a_gamepad_is_picked_ahead_of_a_joystick_listed_first(void)
{
    const SDL_JoystickID stick = attach(SDL_JOYSTICK_TYPE_UNKNOWN, "RGB Thing", 1, 4);
    const SDL_JoystickID pad = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Test Pad", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);
    CHECK(stick != 0 && pad != 0);
    CHECK(!SDL_IsGamepad(stick));
    CHECK(SDL_IsGamepad(pad));
    CHECK_EQ_INT(platform_joy_count(), 2);
    CHECK(platform_joy_is_gamepad(0));   /* the pad is first whatever SDL's order */
    CHECK(!platform_joy_is_gamepad(1));
    char name[64];
    CHECK(platform_joy_caps(0, name, sizeof name, NULL, NULL));
    CHECK(strcmp(name, "Test Pad") == 0);
    int16_t controls[13] = { 1, 1, 1 };
    drive_joy_start(controls, 0);
    CHECK_EQ_INT(drive_joy_state()->found, 1);
    CHECK_EQ_INT(drive_joy_state()->device, 0);
    CHECK(platform_joy_is_gamepad(drive_joy_state()->device));
    const unsigned generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(stick);
    SDL_DetachVirtualJoystick(pad);
    settle(generation);
}

static void test_a_pad_plugged_in_after_the_start_is_found_and_one_unplugged_is_let_go(void)
{
    unsigned generation = platform_joy_generation();
    CHECK_EQ_INT(platform_joy_count(), 0);   /* the first test's devices are gone */
    const SDL_JoystickID pad = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Late Pad", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);
    CHECK(pad != 0);
    settle(generation);
    CHECK(platform_joy_generation() != generation);
    CHECK_EQ_INT(platform_joy_count(), 1);
    InputPad in = { 0, 0, 0 };
    drive_joy_pad_read(&in);   /* the race's read: the choice is made again here */
    CHECK_EQ_INT(drive_joy_state()->found, 1);
    CHECK_EQ_INT(drive_joy_state()->device, 0);
    char name[64];
    CHECK(platform_joy_caps(drive_joy_state()->device, name, sizeof name, NULL, NULL));
    CHECK(strcmp(name, "Late Pad") == 0);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(pad);
    settle(generation);
    CHECK_EQ_INT(platform_joy_count(), 0);
    drive_joy_pad_read(&in);   /* nothing to read, and nothing breaks */
}

static void test_a_pad_plugged_in_while_in_the_menus_is_picked_there(void)
{
    unsigned generation = platform_joy_generation();
    CHECK_EQ_INT(platform_joy_count(), 0);
    const SDL_JoystickID pad = attach(SDL_JOYSTICK_TYPE_WHEEL, "Menu Wheel", 4, 9);   /* its own button count, so a pick left from an earlier test is told from this one */
    CHECK(pad != 0);
    settle(generation);
    JoyState *j = NULL;
    int32_t present = 0, device = -1;
    const JoyOps *ops = NULL;
    drive_joy_menu(&j, &present, &device, &ops);   /* the menus' read, with no race read before it */
    CHECK_EQ_INT(drive_joy_state()->found, 1);
    int wheel_buttons = 0;
    CHECK(platform_joy_caps(0, NULL, 0, &wheel_buttons, NULL));
    CHECK_EQ_INT(drive_joy_state()->buttons, wheel_buttons);
    CHECK(wheel_buttons != SDL_GAMEPAD_BUTTON_COUNT);
    CHECK_EQ_INT(device, 0);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(pad);
    settle(generation);
    drive_joy_menu(&j, &present, &device, &ops);
}

static void test_a_joystick_alone_is_still_used(void)
{
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID wheel = attach(SDL_JOYSTICK_TYPE_WHEEL, "Plain Wheel", 4, 8);
    CHECK(wheel != 0);
    settle(generation);
    CHECK_EQ_INT(platform_joy_count(), 1);
    CHECK(!platform_joy_is_gamepad(0));
    InputPad in = { 0, 0, 0 };
    drive_joy_pad_read(&in);
    CHECK_EQ_INT(drive_joy_state()->found, 1);   /* a wheel is what it was */
    CHECK(!platform_joy_is_gamepad(drive_joy_state()->device));
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(wheel);
    settle(generation);
}

/* A wheel next to a pad: the wheel is the device to play with, listed first, and the pick moves to a wheel plugged in after the start; of two joysticks of one model the one with more axes is first. */
static void test_a_wheel_is_picked_ahead_of_a_pad_and_a_late_one_takes_over(void)
{
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID pad = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Beside Pad", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);
    CHECK(pad != 0);
    settle(generation);
    InputPad in = { 0, 0, 0 };
    drive_joy_pad_read(&in);
    CHECK(platform_joy_is_gamepad(drive_joy_state()->device));
    generation = platform_joy_generation();
    const SDL_JoystickID wheel = attach(SDL_JOYSTICK_TYPE_WHEEL, "Beside Wheel", 4, 12);
    CHECK(wheel != 0);
    settle(generation);
    CHECK_EQ_INT(platform_joy_count(), 2);
    CHECK(!platform_joy_is_gamepad(0));   /* the wheel is first though a pad is plugged in */
    CHECK(platform_joy_is_gamepad(1));
    drive_joy_pad_read(&in);
    CHECK_EQ_INT(drive_joy_state()->device, 0);
    CHECK(!platform_joy_is_gamepad(drive_joy_state()->device));
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(wheel);
    SDL_DetachVirtualJoystick(pad);
    settle(generation);
    drive_joy_pad_read(&in);
}

static void test_of_two_joysticks_the_one_with_more_axes_is_first(void)
{
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID dead = attach(SDL_JOYSTICK_TYPE_UNKNOWN, "Twin", 1, 4);   /* the entry with no steering, first in SDL's list */
    const SDL_JoystickID live = attach(SDL_JOYSTICK_TYPE_UNKNOWN, "Twin Live", 6, 4);
    CHECK(dead != 0 && live != 0);
    settle(generation);
    CHECK_EQ_INT(platform_joy_count(), 2);
    uint32_t axes = 0;
    CHECK(platform_joy_caps(0, NULL, 0, NULL, &axes));
    CHECK_EQ_INT((int)axes, 0xf);   /* the one with 6 axes: all four of the game's */
    CHECK_EQ_INT((int)platform_joy_id(0), (int)live);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(dead);
    SDL_DetachVirtualJoystick(live);
    settle(generation);
}

static void test_the_chosen_device_is_used_and_auto_goes_back(void)
{
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID first = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Pad One", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);
    SDL_JoystickID second = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Pad Two", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);
    CHECK(first != 0 && second != 0);
    settle(generation);
    InputPad in = { 0, 0, 0 };
    drive_joy_pad_read(&in);
    DriveJoyDevice list[8], now;
    CHECK_EQ_INT(drive_joy_devices(list, 8), 2);
    CHECK(list[0].gamepad && list[1].gamepad);
    CHECK(list[0].guid[0] != '\0' && strcmp(list[0].guid, list[1].guid) != 0);
    CHECK(strcmp(list[0].name, "Pad One") == 0);
    CHECK(list[0].in_use && !list[1].in_use);                   /* auto: the first */
    CHECK_EQ_INT(drive_joy_chosen()[0], '\0');
    CHECK_EQ_INT(drive_joy_in_use(&now), 1);
    CHECK(strcmp(now.name, "Pad One") == 0 && now.gamepad);
    char two[sizeof list[1].guid];
    strcpy(two, list[1].guid);
    drive_joy_choose(two);                                      /* the second one, at once */
    PortControls mine = platform_controls_get();                /* the chosen device's controls are the ones shown and changed */
    mine.deadzone = 9;
    platform_controls_set(&mine);
    drive_joy_choose("");
    CHECK_EQ_INT(platform_controls_get().deadzone, port_controls_defaults().deadzone);
    drive_joy_choose(two);
    CHECK_EQ_INT(platform_controls_get().deadzone, 9);
    platform_controls_drop();
    CHECK(strcmp(drive_joy_chosen(), two) == 0);
    CHECK_EQ_INT(drive_joy_in_use(&now), 1);
    CHECK(strcmp(now.name, "Pad Two") == 0);
    drive_joy_pad_read(&in);                                    /* and the next read does not undo it */
    CHECK_EQ_INT(drive_joy_in_use(&now), 1);
    CHECK(strcmp(now.name, "Pad Two") == 0);
    CHECK_EQ_INT(drive_joy_devices(list, 8), 2);
    CHECK(!list[0].in_use && list[1].in_use);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(second);                          /* the chosen one unplugged: auto until it is back */
    settle(generation);
    drive_joy_pad_read(&in);
    CHECK_EQ_INT(drive_joy_in_use(&now), 1);
    CHECK(strcmp(now.name, "Pad One") == 0);
    CHECK(strcmp(drive_joy_chosen(), two) == 0);                /* still the choice */
    generation = platform_joy_generation();
    second = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Pad Two", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);   /* plugged in again: a new id, the same pad */
    settle(generation);
    drive_joy_pad_read(&in);
    CHECK_EQ_INT(drive_joy_in_use(&now), 1);
    CHECK(strcmp(now.name, "Pad Two") == 0);
    drive_joy_choose("");                                       /* auto again */
    CHECK_EQ_INT(drive_joy_in_use(&now), 1);
    CHECK(strcmp(now.name, "Pad One") == 0);
    drive_joy_choose("0000");                                   /* a guid nothing has: auto */
    CHECK(strcmp(now.name, "Pad One") == 0);
    CHECK_EQ_INT(drive_joy_in_use(&now), 1);
    CHECK(strcmp(now.name, "Pad One") == 0);
    drive_joy_choose(NULL);
    CHECK_EQ_INT(drive_joy_chosen()[0], '\0');
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(first);
    SDL_DetachVirtualJoystick(second);
    settle(generation);
    CHECK_EQ_INT(drive_joy_devices(list, 8), 0);
    CHECK_EQ_INT(drive_joy_in_use(&now), 0);
}

/* Controls Setup's Test feedback: the forces the game opened at its start are still open for the race after it, on the same device */
static void test_the_feedback_test_leaves_the_forces_as_the_game_had_them(void)
{
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID pad = attach_rumbling("Rumble Pad");
    CHECK(pad != 0);
    settle(generation);
    int16_t controls[13] = { 1, 1, 1 };
    drive_joy_start(controls, 0);
    InputPad in = { 0, 0, 0 };
    drive_joy_pad_read(&in);
    const PortControls c = platform_controls_get();
    RaceState race;
    memset(&race, 0, sizeof race);
    drive_joy_install(&race);
    CHECK_EQ_INT(race.effects, 1);
    CHECK_EQ_INT(drive_joy_forces_test(&c, 0), 1);
    CHECK_EQ_INT(drive_joy_forces_test(&c, 1), 1);
    CHECK_EQ_INT(drive_joy_forces_test(&c, 2), 1);
    rumbles = 0;
    platform_forces_jolt(100, 90, 100);
    CHECK(rumbles > 0);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(pad);
    settle(generation);
}

/* Road and Impacts: each scales its own effects on top of the strength, and Test feedback pushes whatever they say */
static void test_road_and_impacts_scale_their_own_effects(void)
{
    enum { FULL = 0xffff, HALF = 0x7fff };
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID pad = attach_rumbling("Rumble Pad");
    CHECK(pad != 0);
    settle(generation);
    const PortControls before = platform_controls_get();
    PortControls c = port_controls_defaults();
    c.ffb_road = 50;
    platform_controls_set(&c);
    CHECK(platform_forces_open(0));
    platform_forces_jolt(100, 90, 100);                   /* a kick: in full */
    CHECK_EQ_INT(motor_low, FULL);
    platform_forces_vibration(0, 100, 100, 10);           /* the road: half */
    CHECK_EQ_INT(motor_high, HALF);
    c.ffb_road = 100, c.ffb_impacts = 50;
    platform_controls_set(&c);
    platform_forces_jolt(100, 90, 100);
    CHECK_EQ_INT(motor_low, HALF);
    platform_forces_buffeting(100);                       /* a crash's shake is a kick too */
    CHECK_EQ_INT(motor_low, HALF);
    platform_forces_knock(50, 300);                       /* and a hit's knock: half of the half */
    CHECK(motor_low > 0 && motor_low < HALF);
    platform_forces_vibration(0, 100, 100, 10);
    CHECK_EQ_INT(motor_high, FULL);
    platform_forces_close();
    c.ffb_impacts = 50;
    platform_controls_set(&c);
    CHECK_EQ_INT(drive_joy_forces_test(&c, 6), 1);        /* the Impacts row's try on a pad: a kick at that row's value */
    CHECK_EQ_INT(motor_low, HALF);
    platform_forces_close();
    c.ffb_road = 0;
    motor_high = 0;
    CHECK_EQ_INT(drive_joy_forces_test(&c, 5), 1);        /* the Road effects row's try on a pad: the road's shake, at that row's value */
    CHECK_EQ_INT(motor_high, 0);
    c.ffb_road = 100;
    CHECK_EQ_INT(drive_joy_forces_test(&c, 5), 1);
    CHECK(motor_high > 0);
    CHECK_EQ_INT(drive_joy_forces_test(&c, 2), 1);        /* and it stops with the try */
    CHECK_EQ_INT(motor_high, 0);
    platform_forces_close();
    c.ffb_impacts = 0;
    rumbles = 0;
    CHECK_EQ_INT(drive_joy_forces_test(&c, 0), 1);
    CHECK(rumbles > 0);
    platform_forces_close();
    platform_controls_set(&before);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(pad);
    settle(generation);
}

/* #549: a wheel whose second axis is a pedal resting at an end read as up held in every menu, so the pause menu's clicks never activated. Through SDL's virtual
 * wheel as the game reads it: the menu's vertical rests in the middle and follows the hat. */
static void test_a_wheels_resting_pedal_is_not_a_held_menu_direction(void)
{
    enum { AXES = 4, BUTTONS = 12 };
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = (Uint16)SDL_JOYSTICK_TYPE_WHEEL;
    d.naxes = AXES, d.nbuttons = BUTTONS, d.nhats = 1;
    d.name = "Test Wheel Pedals";
    d.vendor_id = 0x1234, d.product_id = 0x0549;
    const unsigned before = platform_joy_generation();
    const SDL_JoystickID wheel = SDL_AttachVirtualJoystick(&d);
    CHECK(wheel != 0);
    settle(before);
    SDL_Joystick *const handle = SDL_OpenJoystick(wheel);
    CHECK(handle != NULL);
    CHECK(SDL_SetJoystickVirtualAxis(handle, 1, -32768));
    uint32_t buttons = 0;
    int32_t axis[4] = { 0 };
    CHECK(platform_joy_read(0, &buttons, axis));
    CHECK_EQ_INT(axis[1], 0x8000);
    CHECK(SDL_SetJoystickVirtualHat(handle, 0, SDL_HAT_UP));
    CHECK(platform_joy_read(0, &buttons, axis));
    CHECK_EQ_INT(axis[1], 0);
    SDL_CloseJoystick(handle);
    const unsigned attached = platform_joy_generation();
    SDL_DetachVirtualJoystick(wheel);
    settle(attached);
}

/* A device model has its own controls: what is assigned on a wheel is not what a gamepad does, and each comes back with its device */
static void test_a_wheels_assignments_are_not_the_gamepads(void)
{
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID wheel = attach(SDL_JOYSTICK_TYPE_WHEEL, "Bank Wheel", 3, 12);
    const SDL_JoystickID pad = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Bank Pad", SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT);
    CHECK(wheel != 0 && pad != 0);
    settle(generation);
    CHECK_EQ_INT(platform_joy_count(), 2);
    platform_controls_use(0);   /* the wheel, listed first */
    PortControls c = platform_controls_get();
    c.custom = 1;
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ .kind = SRC_NONE };
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ .kind = SRC_BUTTON, .index = 0 };
    platform_controls_set(&c);
    SDL_Joystick *const handle = SDL_OpenJoystick(pad);
    CHECK(SDL_SetJoystickVirtualButton(handle, SDL_GAMEPAD_BUTTON_SOUTH, true));
    uint32_t buttons = 0;
    int32_t axis[4] = { 0 };
    CHECK(platform_joy_read(1, &buttons, axis));
    CHECK_EQ_INT(buttons & 3, 1);   /* the pad's own default: gear up */
    platform_controls_use(1);
    CHECK_EQ_INT(platform_controls_get().custom, 0);
    platform_controls_use(0);
    CHECK_EQ_INT(platform_controls_get().bind[ACT_GEAR_DOWN][0].index, 0);
    CHECK_EQ_INT(platform_controls_get().custom, 1);
    CHECK(platform_controls_save());
    platform_controls_drop();
    CHECK_EQ_INT(platform_controls_get().custom, 1);   /* from its file */
    c.bind[ACT_GEAR_DOWN][0].index = 5;
    platform_controls_set(&c);
    platform_controls_drop();   /* not saved: forgotten */
    CHECK_EQ_INT(platform_controls_get().bind[ACT_GEAR_DOWN][0].index, 0);
    SDL_CloseJoystick(handle);
    platform_controls_use(-1);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(wheel);
    SDL_DetachVirtualJoystick(pad);
    settle(generation);
}

/* #549: the Device type is what the game reads the device as: a plain joystick forced to Wheel, a wheel forced to Gamepad */
static void test_the_device_type_drives_what_the_device_is(void)
{
    const PortControls before = platform_controls_get();
    unsigned generation = platform_joy_generation();
    const SDL_JoystickID stick = attach(SDL_JOYSTICK_TYPE_UNKNOWN, "Compat Base", 4, 12);
    settle(generation);
    PortControls c = before;
    RawPad raw;
    CHECK(platform_joy_raw(platform_joy_count() - 1, &raw));
    CHECK_EQ_INT(raw.wheel, 0);
    c.device_type = DEVICE_WHEEL;
    platform_controls_set(&c);
    CHECK(platform_joy_raw(platform_joy_count() - 1, &raw));
    CHECK_EQ_INT(raw.wheel, 1);
    CHECK_EQ_INT(raw.overridden, 1);
    platform_controls_set(&before);
    generation = platform_joy_generation();
    SDL_DetachVirtualJoystick(stick);
    settle(generation);
}

/* #549: a Fanatec base in a PlayStation compatibility mode says nothing of being a wheel; its IDs do */
static void test_a_wheel_base_in_compatibility_mode_is_a_wheel(void)
{
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    d.name = "FANATEC WHEEL(PS5 / PS4 MODE)";
    d.naxes = 6, d.nbuttons = 14, d.nhats = 1;
    d.vendor_id = 0x0eb7, d.product_id = 0x0e07;
    const unsigned before = platform_joy_generation();
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&d);
    CHECK(id != 0);
    settle(before);
    RawPad raw;
    CHECK(platform_joy_raw(0, &raw));
    CHECK_EQ_INT(raw.wheel, 1);
    CHECK_EQ_INT(raw.overridden, 0);   /* detected, not forced */
    const unsigned after = platform_joy_generation();
    SDL_DetachVirtualJoystick(id);
    settle(after);
}

/* the wheel's rotation saved on the controls page is the range SDL's Logitech driver is given at once, not at the next start; a push of the settings alone (Test
 * feedback) gives it nothing */
static void test_a_saved_rotation_reaches_the_drivers_range_with_no_restart(void)
{
    CHECK(platform_joy_count() >= 0);
    PortControls c = port_controls_defaults();
    c.wheel_rotation = 270;
    platform_controls_set(&c);
    platform_joy_wheel_range_apply();
    const char *range = SDL_getenv("SDL_HIDAPI_LG4FF_RANGE");
    CHECK(range != NULL && strcmp(range, "270") == 0);
    c.wheel_rotation = 540;
    platform_controls_set(&c);
    range = SDL_getenv("SDL_HIDAPI_LG4FF_RANGE");
    CHECK(range != NULL && strcmp(range, "270") == 0);
    platform_joy_wheel_range_apply();
    range = SDL_getenv("SDL_HIDAPI_LG4FF_RANGE");
    CHECK(range != NULL && strcmp(range, "540") == 0);
}

/* a wheel of three axes (steer, gas, brake) with its pedals bound: the brake alone brakes. The start takes the axes the device says it has, and a pad of three
 * had no brake's axis (#549). Bindings made after the start (the wizard) count without a restart. */
static void test_a_three_axis_wheel_brakes_with_its_bound_pedal(void)
{
    static const char CFG[] = "gas=axis1@32767\nbrake=axis2@32767\n";
    enum { RELEASED = 32767, FLOORED = -32768, FULL_PEDAL = 30 };
    const PortControls before = platform_controls_get();
    for (int late = 0; late < 2; late++) {   /* 0: the wheel already bound; 1: bound while the game runs */
        PortControls c = port_controls_parse(CFG, strlen(CFG));
        c.custom = 1;
        platform_controls_drop();   /* this wheel model's bindings start over */
        SDL_VirtualJoystickDesc d;
        SDL_INIT_INTERFACE(&d);
        d.type = (Uint16)SDL_JOYSTICK_TYPE_WHEEL;
        d.naxes = 3, d.nbuttons = 14, d.nhats = 1;
        d.name = "Test Wheel Three Axes";
        d.vendor_id = 0x1234, d.product_id = 0x0298;
        unsigned generation = platform_joy_generation();
        const SDL_JoystickID wheel = SDL_AttachVirtualJoystick(&d);
        CHECK(wheel != 0);
        settle(generation);
        if (!late) platform_controls_set(&c);   /* bound before the game looks at the wheel: they are the wheel's, so set with it there */
        SDL_Joystick *const h = SDL_OpenJoystick(wheel);
        CHECK(SDL_SetJoystickVirtualAxis(h, 1, RELEASED));
        CHECK(SDL_SetJoystickVirtualAxis(h, 2, RELEASED));
        int16_t controls[13] = { 1, 1, 1 };
        drive_joy_start(controls, 0);
        InputPad in = { 0, 0, 0 };
        drive_joy_pad_read(&in);
        if (late) platform_controls_set(&c);
        const int gas[] = { RELEASED, RELEASED, FLOORED }, brake[] = { RELEASED, FLOORED, RELEASED }, want[] = { 0, FULL_PEDAL, -FULL_PEDAL };
        for (int k = 0; k < 3; k++) {
            CHECK(SDL_SetJoystickVirtualAxis(h, 1, (Sint16)gas[k]));
            CHECK(SDL_SetJoystickVirtualAxis(h, 2, (Sint16)brake[k]));
            for (int frame = 0; frame < 3; frame++) SDL_UpdateJoysticks(), drive_joy_pad_read(&in);
            CHECK_EQ_INT(in.y, want[k]);
        }
        SDL_CloseJoystick(h);
        generation = platform_joy_generation();
        SDL_DetachVirtualJoystick(wheel);
        settle(generation);
    }
    platform_controls_set(&before);
}

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("SDL_AUDIO_DRIVER", "dummy", 1);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    CHECK(SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD));
    static char dir[1024];   /* the player's folder: controls.cfg and the devices' files are written there, never in the real one */
    test_tmp_template(dir, sizeof dir, "tnfs_joy_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    setenv("TNFS_PREF_DIR", dir, 1);
    test_a_start_with_no_pad_answers_at_once_and_a_late_pad_is_still_found();
    test_a_gamepad_is_picked_ahead_of_a_joystick_listed_first();
    test_a_pad_plugged_in_after_the_start_is_found_and_one_unplugged_is_let_go();
    test_a_pad_plugged_in_while_in_the_menus_is_picked_there();
    test_a_joystick_alone_is_still_used();
    test_a_wheel_is_picked_ahead_of_a_pad_and_a_late_one_takes_over();
    test_of_two_joysticks_the_one_with_more_axes_is_first();
    test_the_chosen_device_is_used_and_auto_goes_back();
    test_the_feedback_test_leaves_the_forces_as_the_game_had_them();
    test_road_and_impacts_scale_their_own_effects();
    test_a_wheels_resting_pedal_is_not_a_held_menu_direction();
    test_a_three_axis_wheel_brakes_with_its_bound_pedal();
    test_a_wheels_assignments_are_not_the_gamepads();
    test_the_device_type_drives_what_the_device_is();
    test_a_wheel_base_in_compatibility_mode_is_a_wheel();
    SDL_Quit();
    test_a_saved_rotation_reaches_the_drivers_range_with_no_restart();
    return TEST_REPORT();
}

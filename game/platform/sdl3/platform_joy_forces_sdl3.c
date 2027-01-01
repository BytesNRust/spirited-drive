/* The force feedback of platform_joy_sdl3.c (platform.h): the device it is on and the effects the race asks for. */
#include "platform/platform.h"

#include "game/platform/sdl3/platform_joy_private.h"
#include "game/platform/joy_slots.h"
#include "game/race/wheel_forces.h"
#include "game/sys/control_map.h"
#include "game/sys/port_controls.h"
#include "game/sys/port_log.h"

#include <SDL3/SDL.h>
#include <string.h>

enum {
    PERCENT = 100,
    LEVEL_MAX = 0x7fff,
    RUMBLE_MAX = 0xffff,
    CENTI_DEGREES = 100,
    BUFFETING_PERIOD_MS = 60,  /* the buffeting's wave: a knock felt about 16 times a second */
    KNOCK_PERIOD_MS = 80,      /* a hit's back and forth: 12 a second */
    BUFFETING_RUMBLE_MS = 30000,
    VIBRATION_RUMBLE_MS = 30000,
    MS_PER_SECOND = 1000,
    VIBRATIONS = 2
};

static bool haptic_started, haptic_failed;
/* the force-feedback device: a haptic one, else a joystick that rumbles */
static SDL_Haptic *haptic;
static SDL_Joystick *rumbler;
static int forces_detected_wheel;            /* the forces are on a wheel as detected; what counts is forces_on_wheel(), with the player's Device type over it (#549) */
static SDL_Joystick *forces_stick;      /* the wheel or pad the forces are on */
static int centring_sent = -1;   /* W5: the spring's coefficient last given to the device (-1: none running), so it is touched only on change */
static bool stop_spring_on;      /* W4: the end-stop spring is what the device plays (update_wheel_spring); on SDL's Logitech driver's one spring slot the centring leaves it alone */
static SDL_HapticEffectID slip_effect = -1;       /* W5b: a wheel's slip vibration */
static bool slip_running;   /* W5b: it plays now; a change of strength then only updates it (running an effect again restarts its sine, which turns a vibration into a pull) */
static SDL_HapticEffectID centring_effect = -1;   /* W5: a wheel's spring toward the middle, by speed */
static SDL_HapticEffectID damper_effect = -1, friction_effect = -1;   /* a wheel's weight when slow */
static int damper_sent, friction_sent;   /* their coefficients on the device, 0 none */
static SDL_HapticEffectID spring_effect = -1;   /* W4: a wheel's spring past its rotation */
static SDL_HapticEffectID jolt_effect = -1, buffeting_effect = -1, vector_effect = -1, knock_effect = -1;
static SDL_HapticEffectID vibration_effect[VIBRATIONS] = { -1, -1 };
static Uint16 rumble_low, rumble_high;  /* what the buffeting and the vibrations rumble with while they run */
static bool forces_held;               /* the race is paused: no effect is sent until the forces are enabled again (the device may not pause its own) */
static bool rumble_off;                 /* _DisableForces on a rumbler: nothing felt until they are enabled again */

bool joy_sdl3_start_haptic(void)
{
    if (!haptic_started) haptic_started = true, haptic_failed = !SDL_InitSubSystem(SDL_INIT_HAPTIC);
    return !haptic_failed;
}

static bool forces_on_wheel(void) { return control_map_is_wheel(joy_sdl3_bindings(), forces_detected_wheel); }

/* a device the list lost: 1 when the forces may be on it */
bool joy_sdl3_forces_hold(const SDL_Joystick *j) { return j == rumbler || haptic != NULL; }

/* the strength the forces are felt at: controls.cfg's, as platform_controls_set last left it */
static Sint16 level_of(int percent, int group)
{
    const int p = control_map_force(control_map_force(percent < -PERCENT ? -PERCENT : percent > PERCENT ? PERCENT : percent,
                                                      joy_sdl3_bindings()->ffb_strength), group);
    return (Sint16)(p * LEVEL_MAX / PERCENT);
}

static Uint16 rumble_of(int percent, int group)
{
    const int p = control_map_force(control_map_force(percent < 0 ? 0 : percent > PERCENT ? PERCENT : percent,
                                                      joy_sdl3_bindings()->rumble_strength), group);   /* its own value: the 30 % default is a wheel's torque */
    return (Uint16)(p * RUMBLE_MAX / PERCENT);
}

/* an effect made (or remade) in its slot and run once */
static void run_effect(SDL_HapticEffectID *slot, const SDL_HapticEffect *e)
{
    if (haptic == NULL || forces_held || !SDL_HapticEffectSupported(haptic, e)) return;
    if (*slot >= 0 && !SDL_UpdateHapticEffect(haptic, *slot, e)) {
        SDL_DestroyHapticEffect(haptic, *slot);
        *slot = -1;
    }
    if (*slot < 0) *slot = SDL_CreateHapticEffect(haptic, e);
    if (*slot >= 0) SDL_RunHapticEffect(haptic, *slot, 1);
}

static void stop_effect(SDL_HapticEffectID slot)
{
    if (haptic != NULL && slot >= 0) SDL_StopHapticEffect(haptic, slot);
}

static void rumble(Uint16 low, Uint16 high, Uint32 ms)
{
    if (rumbler != NULL && !rumble_off) SDL_RumbleJoystick(rumbler, low, high, ms);
}

bool platform_forces_open(int device)
{
    platform_forces_close();
    SDL_Joystick *j = joy_sdl3_device_of(device);
    if (j == NULL) return false;
    forces_detected_wheel = joy_sdl3_wheel_of_id(SDL_GetJoystickID(j));
    forces_stick = j;
    if (joy_sdl3_start_haptic() && SDL_IsJoystickHaptic(j)) {
        haptic = SDL_OpenHapticFromJoystick(j);
        if (haptic == NULL) port_log("pad: force feedback not opened: %s\n", SDL_GetError());
    }
    const Uint32 features = haptic != NULL ? SDL_GetHapticFeatures(haptic) : 0;
    const JoyForces way = joy_forces_pick((features & SDL_HAPTIC_CONSTANT) != 0, (features & SDL_HAPTIC_SINE) != 0,
                                          SDL_GetBooleanProperty(SDL_GetJoystickProperties(j), SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false));
    if (way != JOY_FORCES_HAPTIC && haptic != NULL) SDL_CloseHaptic(haptic), haptic = NULL;
    if (way == JOY_FORCES_RUMBLE) rumbler = j;
    port_log("pad: forces: %s (haptic features 0x%x)\n", way == JOY_FORCES_HAPTIC ? "force feedback" : way == JOY_FORCES_RUMBLE ? "rumble" : "none", (unsigned)features);
    joy_sdl3_update_wheel_spring();
    return way != JOY_FORCES_NONE;
}

void platform_forces_close(void)
{
    platform_forces_clear();
    if (haptic != NULL) SDL_CloseHaptic(haptic);
    haptic = NULL;
    rumbler = NULL;
    rumble_off = false;
    jolt_effect = buffeting_effect = vector_effect = knock_effect = spring_effect = centring_effect = slip_effect = -1;
    damper_effect = friction_effect = -1;
    damper_sent = friction_sent = 0;
    slip_running = false;
    stop_spring_on = false;
    centring_sent = -1;
    forces_stick = NULL;
    vibration_effect[0] = vibration_effect[1] = -1;
}

/* W4: past the player's rotation a wheel that turns further (its own range, or the 900 degrees taken when it does not say) is pushed back by a spring, the end stop felt. A wheel
 * whose own range is the rotation, a stick and a pad have none: nothing is run (or an earlier one is stopped) */
void joy_sdl3_update_wheel_spring(void)
{
    if (haptic == NULL || forces_stick == NULL) return;
    if (!forces_on_wheel()) {   /* the Device type changed under a running spring */
        stop_effect(spring_effect);
        stop_spring_on = false;
        return;
    }
    RawPad r;
    SDL_zero(r);
    r.wheel = 1;
    r.wheel_turn = joy_sdl3_wheel_turn_of_id(SDL_GetJoystickID(forces_stick));
    const int stop = control_map_wheel_stop(joy_sdl3_bindings(), &r);
    if (stop >= 32767 || (SDL_GetHapticFeatures(haptic) & SDL_HAPTIC_SPRING) == 0) {
        stop_effect(spring_effect);
        stop_spring_on = false;
        return;
    }
    stop_spring_on = true;
    SDL_HapticEffect e;
    SDL_zero(e);
    e.condition.type = SDL_HAPTIC_SPRING;
    e.condition.direction.type = SDL_HAPTIC_STEERING_AXIS;
    e.condition.length = SDL_HAPTIC_INFINITY;
    e.condition.right_sat[0] = e.condition.left_sat[0] = 0xa000;
    e.condition.right_coeff[0] = e.condition.left_coeff[0] = 0x6000;
    e.condition.deadband[0] = (Uint16)(2 * stop);   /* the dead zone's whole width, the middle of the wheel to the stop on each side */
    run_effect(&spring_effect, &e);
}

void platform_forces_jolt(int strength, int direction, int ms)
{
    if (haptic != NULL) {
        SDL_HapticEffect e;
        SDL_zero(e);
        e.constant.type = SDL_HAPTIC_CONSTANT;
        e.constant.direction.type = SDL_HAPTIC_POLAR;
        e.constant.direction.dir[0] = control_map_ffb_degrees(joy_sdl3_bindings(), forces_on_wheel(), direction) * CENTI_DEGREES;
        e.constant.length = (Uint32)(ms > 0 ? ms : 0);
        e.constant.level = level_of(strength, joy_sdl3_bindings()->ffb_impacts);
        run_effect(&jolt_effect, &e);
        return;
    }
    const Uint16 kick = rumble_of(strength, joy_sdl3_bindings()->ffb_impacts);
    rumble(kick, kick, (Uint32)(ms > 0 ? ms : 0));
}

void platform_forces_knock(int strength, int ms)
{
    if (ms <= 0) return;
    if (haptic != NULL) {
        SDL_HapticEffect e;
        SDL_zero(e);
        e.periodic.type = SDL_HAPTIC_SINE;
        e.periodic.direction.type = SDL_HAPTIC_CARTESIAN;
        e.periodic.direction.dir[0] = 1;
        e.periodic.length = (Uint32)ms;
        e.periodic.period = KNOCK_PERIOD_MS;
        e.periodic.magnitude = level_of(strength, joy_sdl3_bindings()->ffb_impacts);
        e.periodic.fade_length = (Uint16)ms;   /* it dies away */
        run_effect(&knock_effect, &e);
        return;
    }
    const Uint16 kick = rumble_of(strength, joy_sdl3_bindings()->ffb_impacts);
    rumble(kick, kick, (Uint32)ms);
}

void platform_forces_buffeting(int level)
{
    if (haptic != NULL) {
        SDL_HapticEffect e;
        SDL_zero(e);
        e.periodic.type = SDL_HAPTIC_SINE;
        e.periodic.direction.type = SDL_HAPTIC_CARTESIAN;
        e.periodic.direction.dir[0] = 1;
        e.periodic.length = SDL_HAPTIC_INFINITY;
        e.periodic.period = BUFFETING_PERIOD_MS;
        e.periodic.magnitude = level_of(level, joy_sdl3_bindings()->ffb_impacts);
        run_effect(&buffeting_effect, &e);
        return;
    }
    rumble_low = rumble_of(level, joy_sdl3_bindings()->ffb_impacts);
    rumble(rumble_low, rumble_high, BUFFETING_RUMBLE_MS);
}

void platform_forces_vibration(int axis, int a, int b, int c)
{
    if (axis < 0 || axis >= VIBRATIONS) return;
    const int strength = a > b ? a : b;
    if (haptic != NULL) {
        SDL_HapticEffect e;
        SDL_zero(e);
        e.periodic.type = SDL_HAPTIC_SINE;
        e.periodic.direction.type = SDL_HAPTIC_CARTESIAN;
        e.periodic.direction.dir[axis] = 1;
        e.periodic.length = SDL_HAPTIC_INFINITY;
        e.periodic.period = (Uint16)(MS_PER_SECOND / (c > 0 ? c : 1));
        e.periodic.magnitude = level_of(strength, joy_sdl3_bindings()->ffb_road);
        run_effect(&vibration_effect[axis], &e);
        return;
    }
    rumble_high = rumble_of(strength, joy_sdl3_bindings()->ffb_road);
    rumble(rumble_low, rumble_high, VIBRATION_RUMBLE_MS);
}

void platform_forces_vibration_clear(int axis)
{
    if (axis < 0 || axis >= VIBRATIONS) return;
    if (haptic != NULL) {
        stop_effect(vibration_effect[axis]);
        return;
    }
    rumble_high = 0;
    rumble(rumble_low, rumble_high, rumble_low != 0 ? BUFFETING_RUMBLE_MS : 0);
}

void platform_forces_vector(int x, int y)
{
    if (haptic == NULL) return;  /* a steady push has no rumble to stand for it */
    SDL_HapticEffect e;
    SDL_zero(e);
    e.constant.type = SDL_HAPTIC_CONSTANT;
    const JoyVectorForce f = joy_vector_force(forces_on_wheel(), control_map_ffb_x(joy_sdl3_bindings(), forces_on_wheel(), x), y);
    if (f.steering_axis) {
        e.constant.direction.type = SDL_HAPTIC_STEERING_AXIS;   /* a wheel's steering axis alone: no y, the level carries the side */
    } else {
        e.constant.direction.type = SDL_HAPTIC_CARTESIAN;
        e.constant.direction.dir[0] = f.dir_x;
        e.constant.direction.dir[1] = f.dir_y;
    }
    e.constant.length = SDL_HAPTIC_INFINITY;
    const int level = level_of(f.percent, PERCENT);   /* the steering force: the strength alone */
    e.constant.level = (Sint16)(forces_on_wheel() ? control_map_min_force(level, joy_sdl3_bindings()->ffb_min, LEVEL_MAX) : level);
    run_effect(&vector_effect, &e);
}

void platform_forces_slip(int strength, int hz, int road)
{
    if (haptic == NULL || !forces_on_wheel()) return;
    if (strength <= 0 || (SDL_GetHapticFeatures(haptic) & SDL_HAPTIC_SINE) == 0) {
        stop_effect(slip_effect);
        slip_running = false;
        return;
    }
    SDL_HapticEffect e;
    SDL_zero(e);
    e.periodic.type = SDL_HAPTIC_SINE;
    e.periodic.direction.type = SDL_HAPTIC_STEERING_AXIS;
    e.periodic.length = SDL_HAPTIC_INFINITY;
    e.periodic.period = (Uint16)(MS_PER_SECOND / (hz > 0 ? hz : 1));
    e.periodic.magnitude = level_of(strength, road ? joy_sdl3_bindings()->ffb_road : joy_sdl3_bindings()->ffb_slip);
    if (slip_running && slip_effect >= 0 && SDL_UpdateHapticEffect(haptic, slip_effect, &e)) return;   /* the phase is kept */
    run_effect(&slip_effect, &e);
    slip_running = slip_effect >= 0;
}

bool platform_forces_wheel(void) { return haptic != NULL && forces_on_wheel(); }

void platform_forces_torque(int torque, int centring)
{
    if (haptic == NULL || !forces_on_wheel()) return;
    platform_forces_vector(control_map_force(torque, joy_sdl3_bindings()->ffb_steer), 0);   /* the steering axis alone, the sign of Invert FFB and the strength as the vector's */
    /* the spring follows the force strength as the torque does; the end stop's spring, when it runs, has the one spring slot of SDL's Logitech driver */
    const int strength = control_map_force(control_map_force(centring, joy_sdl3_bindings()->ffb_centring), joy_sdl3_bindings()->ffb_strength);
    const int coeff = wheel_spring_coeff(strength, stop_spring_on, forces_stick != NULL && joy_sdl3_lg_driver_of_id(SDL_GetJoystickID(forces_stick)));
    if (coeff <= 0 || (SDL_GetHapticFeatures(haptic) & SDL_HAPTIC_SPRING) == 0) {
        if (centring_sent != 0) stop_effect(centring_effect);
        centring_sent = 0;
        return;
    }
    if (coeff == centring_sent) return;
    centring_sent = coeff;
    SDL_HapticEffect e;
    SDL_zero(e);
    e.condition.type = SDL_HAPTIC_SPRING;
    e.condition.direction.type = SDL_HAPTIC_STEERING_AXIS;
    e.condition.length = SDL_HAPTIC_INFINITY;
    e.condition.right_sat[0] = e.condition.left_sat[0] = 0xa000;
    e.condition.right_coeff[0] = e.condition.left_coeff[0] = (Sint16)coeff;
    run_effect(&centring_effect, &e);
}

/* one condition effect on the steering axis at coeff (0 stops it), sent only on a change */
static void run_condition(SDL_HapticEffectID *effect, int *sent, Uint16 type, Uint32 feature, int coeff)
{
    if (coeff <= 0 || (SDL_GetHapticFeatures(haptic) & feature) == 0) {
        if (*sent != 0) stop_effect(*effect);
        *sent = 0;
        return;
    }
    if (coeff == *sent) return;
    *sent = coeff;
    SDL_HapticEffect e;
    SDL_zero(e);
    e.condition.type = type;
    e.condition.direction.type = SDL_HAPTIC_STEERING_AXIS;
    e.condition.length = SDL_HAPTIC_INFINITY;
    e.condition.right_sat[0] = e.condition.left_sat[0] = 0xa000;
    e.condition.right_coeff[0] = e.condition.left_coeff[0] = (Sint16)coeff;
    run_effect(effect, &e);
}

void platform_forces_weight(int damper, int friction)
{
    enum { DAMPER_FULL = 0x3000, FRICTION_FULL = 0x2000 };
    if (haptic == NULL || !forces_on_wheel()) return;
    const int row = joy_sdl3_bindings()->ffb_weight, strength = joy_sdl3_bindings()->ffb_strength;
    run_condition(&damper_effect, &damper_sent, SDL_HAPTIC_DAMPER, SDL_HAPTIC_DAMPER, control_map_force(control_map_force(damper, row), strength) * DAMPER_FULL / 100);
    run_condition(&friction_effect, &friction_sent, SDL_HAPTIC_FRICTION, SDL_HAPTIC_FRICTION, control_map_force(control_map_force(friction, row), strength) * FRICTION_FULL / 100);
}

void platform_forces_enable(bool on)
{
    if (rumbler != NULL) {  /* the rumble stopped while disabled, the buffeting and vibrations felt again after */
        if (!on) rumble(0, 0, 0);
        rumble_off = !on;
        if (on && (rumble_low != 0 || rumble_high != 0)) rumble(rumble_low, rumble_high, BUFFETING_RUMBLE_MS);
        return;
    }
    if (haptic == NULL) return;
    forces_held = !on;
    if (joy_forces_pause_way((SDL_GetHapticFeatures(haptic) & SDL_HAPTIC_PAUSE) != 0) == JOY_PAUSE_DEVICE) {
        if (on) SDL_ResumeHaptic(haptic);
        else SDL_PauseHaptic(haptic);
        return;
    }
    if (!on) {   /* no pause in the driver: everything stops, and what the race sends is held back until now */
        centring_sent = -1;
        damper_sent = friction_sent = 0;
        slip_running = false;
        SDL_StopHapticEffects(haptic);
        stop_spring_on = false;
    } else {
        joy_sdl3_update_wheel_spring();   /* the end stop's spring comes back; the race sends the rest again (race_forces_enable) */
    }
}

void platform_forces_clear(void)
{
    forces_held = false;   /* a new start of the forces: a pause that ended some other way does not hold them back */
    centring_sent = -1;
    damper_sent = friction_sent = 0;
    slip_running = false;
    if (haptic != NULL) SDL_StopHapticEffects(haptic);
    stop_spring_on = false;   /* it stopped with the rest: the wheel's end stop starts again, and with it this flag */
    joy_sdl3_update_wheel_spring();
    rumble_low = rumble_high = 0;
    rumble(0, 0, 0);
}

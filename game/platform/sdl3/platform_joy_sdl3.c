/* Joysticks and their force feedback on SDL3 (platform.h): the exe's WinMM
 * joystick calls and IFORCE.DLL. The joystick subsystem starts on the first
 * call; the haptic one (slow to enumerate) only when a stick that has it
 * opens its forces, so a game without one starts as it did.
 *
 * A gamepad (SDL's mapping: Xbox, PlayStation, ...) is shown as the stick with
 * pedals the game was made for: x and y the left stick (the d-pad pushes them
 * to their ends), z the accelerator on the right trigger and r the brake on
 * the left, each at its top released (0043d598's pedals: y = r less z), and
 * the buttons in XInput's WinMM order (A accelerate / gear up, B brake / gear
 * down, X hold, Y handbrake): the default of the port's own joy_sdl3_bindings (game/sys/port_controls.h, user/controls.cfg),
 * through which the pad and the wheels are read (game/sys/control_map.h). */
#include "platform/platform.h"

#include "game/platform/joy_slots.h"
#include "game/race/wheel_forces.h"
#include "game/sys/control_map.h"
#include "game/sys/control_banks.h"
#include "game/sys/port_controls.h"
#include "game/sys/port_log.h"
#include "game/platform/sdl3/platform_joy_private.h"

#include <SDL3/SDL.h>
#include <string.h>
#ifdef __linux__
#include <unistd.h>   /* access: is the device writable */
#endif

enum {
    MAX_DEVICES = 16,
    AXES = 4,
    PERCENT = 100,
    PAD_BUTTONS = 10
};

static bool started, start_failed;
static SDL_JoystickID ids[MAX_DEVICES];
static SDL_Joystick *opened[MAX_DEVICES];
static SDL_Gamepad *pads[MAX_DEVICES];  /* the gamepads among them */
static int devices;

static unsigned generation;   /* counts the lists made again after a change (platform_joy_generation) */


/* W4: SDL's Logitech driver (SDL_hidapi_lg4ff.c) sets the wheel's own range from SDL_HIDAPI_LG4FF_RANGE on the device's first report, once for as long as SDL keeps the device
 * (opening it again does not read the variable): so it is set before SDL starts, from the player's rotation, and a change saved in the menu has the driver let the wheel go and
 * take it again (platform_joy_wheel_range_apply). An own value of the variable is the player's own range and stays. */
static int lg_range_applied;   /* 0: none was set */
static bool lg_range_ours;     /* the variable's value is one set here, not the player's */

static void set_wheel_range(int rotation)
{
    const char *own = lg_range_ours ? NULL : SDL_getenv("SDL_HIDAPI_LG4FF_RANGE");
    int range = own != NULL ? SDL_atoi(own) : rotation;
    if (range < 40) range = 40;
    if (range > 900) range = 900;
    if (own == NULL) {
        char text[16];
        SDL_snprintf(text, sizeof text, "%d", range);
        SDL_setenv_unsafe("SDL_HIDAPI_LG4FF_RANGE", text, 1);
        lg_range_ours = true;
    }
    lg_range_applied = range;
}

/* the wheel is driven by SDL's own Logitech driver (SDL_hidapi_lg4ff.c; Windows has it off, and Linux uses it through hidraw): it has one spring slot, and sets the wheel's range */
bool joy_sdl3_lg_driver_of_id(SDL_JoystickID id)
{
    if (!control_map_wheel_sets_range((unsigned)SDL_GetJoystickVendorForID(id), (unsigned)SDL_GetJoystickProductForID(id))) return false;
#if defined(_WIN32)
    return false;
#elif defined(__linux__)
    const char *const path = SDL_GetJoystickPathForID(id);
    return path != NULL && strstr(path, "hidraw") != NULL;
#else
    return true;
#endif
}

/* the wheel's range SDL set (the degrees of its own turn), 0 when it did not or the wheel is not one SDL drives */
int joy_sdl3_wheel_turn_of_id(SDL_JoystickID id)
{
    return lg_range_applied > 0 && joy_sdl3_lg_driver_of_id(id) ? lg_range_applied : 0;
}

/* SDL's word, or the IDs of a base that does not say it is a wheel */
bool joy_sdl3_wheel_of_id(SDL_JoystickID id)
{
    return SDL_GetJoystickTypeForID(id) == SDL_JOYSTICK_TYPE_WHEEL || control_map_known_wheel((unsigned)SDL_GetJoystickVendorForID(id), (unsigned)SDL_GetJoystickProductForID(id));
}

/* what a device is, for the pick among several: looked at through a handle opened and let go again (no slot is touched), and written in the log, every one of them */
static JoyRankKey probe(SDL_JoystickID id, bool full)
{
    JoyRankKey key = { 0, joy_sdl3_wheel_of_id(id), SDL_IsGamepad(id), 0 };
    Uint32 features = 0;
    int buttons = 0, hats = 0;
    SDL_Joystick *j = SDL_OpenJoystick(id);
    if (j != NULL) {
        key.axes = SDL_GetNumJoystickAxes(j);
        buttons = SDL_GetNumJoystickButtons(j);
        hats = SDL_GetNumJoystickHats(j);
        if (full && joy_sdl3_start_haptic() && SDL_IsJoystickHaptic(j)) {
            SDL_Haptic *h = SDL_OpenHapticFromJoystick(j);
            if (h != NULL) features = SDL_GetHapticFeatures(h), SDL_CloseHaptic(h);
            key.ffb = (features & SDL_HAPTIC_CONSTANT) != 0;
        }
        SDL_CloseJoystick(j);
    }
    const char *const name = SDL_GetJoystickNameForID(id);
    const char *const path = SDL_GetJoystickPathForID(id);
    port_log("pad: seen %s (%04x:%04x), %s, %d axes, %d buttons, %d hats, haptic 0x%x, %s\n", name != NULL ? name : "?", (unsigned)SDL_GetJoystickVendorForID(id),
             (unsigned)SDL_GetJoystickProductForID(id), key.wheel ? "wheel" : key.gamepad ? "gamepad" : "joystick", key.axes, buttons, hats, (unsigned)features, path != NULL ? path : "?");
    return key;
}

/* the sticks SDL knows of now, the best first: force feedback, a wheel, a gamepad, more axes (joy_rank_order); with nothing to tell apart each in SDL's order (an RGB controller or a vJoy that
 * SDL lists ahead of a pad is not the game's first device, and a wheel driver's dead second entry of the same name is not either) */
static void enumerate(void)
{
    int count = 0;
    SDL_JoystickID *list = SDL_GetJoysticks(&count);
    if (list != NULL) {
        if (count > MAX_DEVICES) count = MAX_DEVICES;
        JoyRankKey keys[MAX_DEVICES];
        int order[MAX_DEVICES];
        for (int k = 0; k < count; k++) keys[k] = probe(list[k], count > 1);
        joy_rank_order(keys, count, order);
        devices = 0;
        for (int k = 0; k < count; k++) ids[devices++] = list[order[k]];
        SDL_free(list);
    }
}

/* A pad plugged in or out while the game runs: SDL's events say so (from whichever thread pushes them), and the next look at the devices lists them again. */
static SDL_AtomicInt devices_changed;

static bool SDLCALL watch_devices(void *unused, SDL_Event *event)
{
    (void)unused;
    if (event->type == SDL_EVENT_JOYSTICK_ADDED || event->type == SDL_EVENT_JOYSTICK_REMOVED || event->type == SDL_EVENT_GAMEPAD_ADDED ||
        event->type == SDL_EVENT_GAMEPAD_REMOVED)
        SDL_SetAtomicInt(&devices_changed, 1);
    return true;
}

SDL_Joystick *joy_sdl3_device_of(int device);

/* a gamepad plugged in is opened at once, so its keys reach the menus and the race whichever device the game chose first (a wheel or a stick is opened only when the game picks it) */
static void open_new_gamepads(void)
{
    for (int n = 0; n < devices; n++)
        if (opened[n] == NULL && SDL_IsGamepad(ids[n])) (void)joy_sdl3_device_of(n);
}

/* the list made again after a change: the pads still there keep their slot's open device (their place may move up), the ones gone are closed (and the forces with them when they were on one) */
static void refresh_devices(void)
{
    SDL_JoystickID old_ids[MAX_DEVICES];
    SDL_Joystick *old_open[MAX_DEVICES];
    SDL_Gamepad *old_pads[MAX_DEVICES];
    const int old_n = devices;
    memcpy(old_ids, ids, sizeof ids);
    memcpy(old_open, opened, sizeof opened);
    memcpy(old_pads, pads, sizeof pads);
    enumerate();
    uint32_t before[MAX_DEVICES], after[MAX_DEVICES];
    int from_old[MAX_DEVICES], dropped[MAX_DEVICES];
    for (int d = 0; d < old_n; d++) before[d] = (uint32_t)old_ids[d];
    for (int d = 0; d < devices; d++) after[d] = (uint32_t)ids[d];
    joy_slots_match(before, old_n, after, devices, from_old, dropped);
    memset(opened, 0, sizeof opened);
    memset(pads, 0, sizeof pads);
    for (int n = 0; n < devices; n++) {
        if (from_old[n] < 0) continue;
        opened[n] = old_open[from_old[n]];
        pads[n] = old_pads[from_old[n]];
    }
    for (int o = 0; o < old_n; o++) {
        if (!dropped[o] || old_open[o] == NULL) continue;
        if (joy_sdl3_forces_hold(old_open[o])) platform_forces_close();   /* the forces were on a device: its handle goes with it */
        if (old_pads[o] != NULL) SDL_CloseGamepad(old_pads[o]);
        else SDL_CloseJoystick(old_open[o]);
    }
    generation++;
    open_new_gamepads();
}

/* the devices listed again when SDL said one came or went since the last look */
static void follow_devices(void)
{
    if (started && !start_failed && SDL_CompareAndSwapAtomicInt(&devices_changed, 1, 0)) refresh_devices();
}

static void virtual_refresh(void);

/* Some sticks (macOS's GameController pads: Xbox, PlayStation, MFi) are announced a moment after the subsystem
 * starts, through its events: the watch is on before any is pumped, so one of those is found as a pad plugged in later
 * is (the list made again, drive_joy picks it at its next read), and the first look does not wait for it */
const PortControls *joy_sdl3_bindings(void);
static const PortControls *bindings_of(int device);
static const PortControls *bindings_of_id(SDL_JoystickID id);

static bool start(void)
{
    if (started) return !start_failed;
    started = true;
    if (joy_sdl3_bindings()->device_type != DEVICE_GAMEPAD) set_wheel_range(control_map_wheel_rotation(joy_sdl3_bindings()));   /* a wheel taken for a gamepad is shared out in software alone */
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {  /* the joystick subsystem with it */
        start_failed = true;
        return false;
    }
    SDL_AddEventWatch(watch_devices, NULL);
    enumerate();
    platform_joy_virtual_refresher(virtual_refresh);   /* from the start, so a pad plugged in later is seen with no other pad open */
    platform_joy_wheel_range_apply();   /* the listed wheel's own rotation, known only now */
    return true;
}

static void virtual_refresh(void);

/* what the log says of a pad or wheel as it is opened, for a report: what it is and where it comes from */
static void log_opened(SDL_Joystick *j, bool gamepad)
{
    const char *const name = SDL_GetJoystickName(j);
    const char *const path = SDL_GetJoystickPath(j);
    port_log("pad: %s (%04x:%04x), %s, %s\n", name != NULL ? name : "?", (unsigned)SDL_GetJoystickVendor(j), (unsigned)SDL_GetJoystickProduct(j), gamepad ? "gamepad" : "joystick",
             path != NULL ? path : "?");
#ifdef __linux__
    if (path != NULL && strncmp(path, "/dev/", 5) == 0 && access(path, W_OK) != 0) port_log("pad: no write access to %s: no rumble or force feedback (README-linux)\n", path);
#endif
}

SDL_Joystick *joy_sdl3_device_of(int device)
{
    if (!start() || device < 0 || device >= devices) return NULL;
    if (opened[device] != NULL) return opened[device];
    if (SDL_IsGamepad(ids[device])) pads[device] = SDL_OpenGamepad(ids[device]);
    opened[device] = pads[device] != NULL ? SDL_GetGamepadJoystick(pads[device]) : SDL_OpenJoystick(ids[device]);
    if (opened[device] != NULL) log_opened(opened[device], pads[device] != NULL), platform_joy_virtual_refresher(virtual_refresh);
    return opened[device];
}

SDL_Gamepad *pad_of(int device) { return joy_sdl3_device_of(device) != NULL ? pads[device] : NULL; }

/* #549: what the device is taken to be (the player's Device type over the detection); returns what was detected */
static int set_wheel_type(SDL_Joystick *j, RawPad *out)
{
    const int detected = joy_sdl3_wheel_of_id(SDL_GetJoystickID(j));
    out->wheel = control_map_is_wheel(bindings_of_id(SDL_GetJoystickID(j)), detected);
    out->overridden = out->wheel != detected;
    if (out->wheel) out->wheel_turn = joy_sdl3_wheel_turn_of_id(SDL_GetJoystickID(j));
    return detected;
}

/* the pad's buttons and axes, all of them, in SDL_Gamepad's numbers */
static void raw_of_gamepad(SDL_Gamepad *pad, RawPad *out)
{
    SDL_zerop(out);
    out->gamepad = 1;
    set_wheel_type(SDL_GetGamepadJoystick(pad), out);
    out->buttons = SDL_GAMEPAD_BUTTON_COUNT < RAW_MAX_BUTTONS ? SDL_GAMEPAD_BUTTON_COUNT : RAW_MAX_BUTTONS;
    out->axes = SDL_GAMEPAD_AXIS_COUNT < RAW_MAX_AXES ? SDL_GAMEPAD_AXIS_COUNT : RAW_MAX_AXES;
    for (int k = 0; k < out->buttons; k++) out->button[k] = SDL_GetGamepadButton(pad, (SDL_GamepadButton)k) ? 1 : 0;
    for (int k = 0; k < out->axes; k++) out->axis[k] = SDL_GetGamepadAxis(pad, (SDL_GamepadAxis)k);
}

/* W6: a wheel's axis the device gave no initial value for reads 0 until its first report; that is no position (a pedal that rests at an end read half pushed: the brake on by itself).
 * Kept per device and axis until the axis first reads anything but 0; a device with an initial value for an axis is never unreported there. */
static uint8_t axis_reported[MAX_DEVICES][RAW_MAX_AXES];
static SDL_JoystickID axis_reported_of[MAX_DEVICES];

static void mark_unreported(SDL_Joystick *j, RawPad *out)
{
    const SDL_JoystickID id = SDL_GetJoystickID(j);
    int slot = -1;
    for (int d = 0; d < MAX_DEVICES && slot < 0; d++)
        if (axis_reported_of[d] == id) slot = d;
    if (slot < 0) {   /* a device first read: each axis starts as reported when SDL has its initial state */
        for (int d = 0; d < MAX_DEVICES && slot < 0; d++)
            if (axis_reported_of[d] == 0) slot = d;
        if (slot < 0) return;
        axis_reported_of[slot] = id;
        for (int k = 0; k < RAW_MAX_AXES; k++) {
            Sint16 initial = 0;
            axis_reported[slot][k] = k < out->axes && SDL_GetJoystickAxisInitialState(j, k, &initial);
        }
    }
    for (int k = 0; k < out->axes; k++) {
        if (out->axis[k] != 0) axis_reported[slot][k] = 1;
        out->unreported[k] = !axis_reported[slot][k];
    }
}

/* a stick or wheel's, up to the arrays' sizes */
static void raw_of_joystick(SDL_Joystick *j, RawPad *out)
{
    SDL_zerop(out);
    const int buttons = SDL_GetNumJoystickButtons(j), axes = SDL_GetNumJoystickAxes(j), hats = SDL_GetNumJoystickHats(j);
    out->buttons = buttons < RAW_MAX_BUTTONS ? buttons : RAW_MAX_BUTTONS;
    out->axes = axes < RAW_MAX_AXES ? axes : RAW_MAX_AXES;
    out->hats = hats < RAW_MAX_HATS ? hats : RAW_MAX_HATS;
    const int detected = set_wheel_type(j, out);
    for (int k = 0; k < out->buttons; k++) out->button[k] = SDL_GetJoystickButton(j, k) ? 1 : 0;
    for (int k = 0; k < out->axes; k++) out->axis[k] = SDL_GetJoystickAxis(j, k);
    if (out->wheel || detected) mark_unreported(j, out);   /* the axes' silence is the hardware's, whatever it is taken for */
    for (int k = 0; k < out->hats; k++) out->hat[k] = SDL_GetJoystickHat(j, k);
}

/* the bindings: each device model's own (control_banks.h), by the device's place; the last slot is no device's */
static SDL_JoystickID in_use_id;   /* platform_controls_use's; 0 the first listed */

/* what tells the device's model; `guid` keeps the text the model points at */
static ControlsModel model_of(SDL_JoystickID id, char guid[33])
{
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, 33);
    return (ControlsModel){ SDL_GetJoystickVendorForID(id), SDL_GetJoystickProductForID(id), SDL_GetJoystickNameForID(id), guid, joy_sdl3_wheel_of_id(id) };
}

static const PortControls *bindings_of_id(SDL_JoystickID id)
{
    static PortControls slot[MAX_DEVICES + 1];
    int place = 0;
    while (place < devices && ids[place] != id) place++;
    if (place == devices) return slot[MAX_DEVICES] = control_banks_get(NULL), &slot[MAX_DEVICES];
    char guid[33];
    const ControlsModel model = model_of(id, guid);
    return slot[place] = control_banks_get(&model), &slot[place];
}

static const PortControls *bindings_of(int device) { return bindings_of_id(device >= 0 && device < devices ? ids[device] : 0); }

static int in_use_place(void)
{
    for (int d = 0; d < devices; d++)
        if (ids[d] == in_use_id) return d;
    return devices > 0 ? 0 : -1;
}

const PortControls *joy_sdl3_bindings(void) { return bindings_of(in_use_place()); }


void platform_controls_use(int device)
{
    in_use_id = device >= 0 && device < devices ? ids[device] : 0;
    platform_joy_wheel_range_apply();
}

void platform_controls_set(const PortControls *c)
{
    const int place = in_use_place();
    if (place < 0) {
        control_banks_set(NULL, c);
    } else {
        char guid[33];
        const ControlsModel model = model_of(ids[place], guid);
        control_banks_set(&model, c);
    }
    joy_sdl3_update_wheel_spring();
}

PortControls platform_controls_get(void) { return *joy_sdl3_bindings(); }
bool platform_controls_save(void) { return control_banks_save(); }
void platform_controls_drop(void) { control_banks_reset(); }

/* SDL has no call for the range: switched off and on again, its Logitech driver takes the wheel afresh and sends it. The device comes back as a new one, as one plugged in
 * again: the list is made again (and with it the pick and the forces). */
void platform_joy_wheel_range_apply(void)
{
    if (!started || start_failed || joy_sdl3_bindings()->device_type == DEVICE_GAMEPAD) return;
    const int before = lg_range_applied;
    set_wheel_range(control_map_wheel_rotation(joy_sdl3_bindings()));
    if (lg_range_applied == before) return;
    bool driven = false;
    for (int d = 0; d < devices; d++) driven = driven || joy_sdl3_lg_driver_of_id(ids[d]);
    if (!driven) return;
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_LG4FF, "0");
    SDL_UpdateJoysticks();
    SDL_ResetHint(SDL_HINT_JOYSTICK_HIDAPI_LG4FF);
    SDL_UpdateJoysticks();
    SDL_memset(axis_reported_of, 0, sizeof axis_reported_of);   /* the new device's axes are silent until it reports, and the slots are not run out */
    follow_devices();
}

bool platform_joy_raw(int device, RawPad *out)
{
    follow_devices();
    SDL_Joystick *j = joy_sdl3_device_of(device);
    if (j == NULL) return false;
    SDL_UpdateJoysticks();
    follow_devices();   /* the update is what brings a plug in or out */
    j = joy_sdl3_device_of(device);
    if (j == NULL) return false;
    if (pad_of(device) != NULL) raw_of_gamepad(pads[device], out);
    else raw_of_joystick(j, out);
    return true;
}

/* a stick plugged in after the start is found on the next count */
int platform_joy_count(void)
{
    if (!start()) return 0;
    SDL_PumpEvents();
    follow_devices();
    if (devices == 0) enumerate();   /* a stick found with no event (the first ones announced late) */
    return devices;
}

unsigned platform_joy_generation(void)
{
    if (!started || start_failed) return generation;
    SDL_PumpEvents();
    follow_devices();
    return generation;
}

bool platform_joy_is_gamepad(int device) { return start() && device >= 0 && device < devices && SDL_IsGamepad(ids[device]); }

uint32_t platform_joy_id(int device) { return start() && device >= 0 && device < devices ? (uint32_t)ids[device] : 0; }

void platform_joy_guid(int device, char *out, size_t size)
{
    if (size == 0) return;
    out[0] = '\0';
    if (!start() || device < 0 || device >= devices || size < 33) return;
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[device]), out, (int)size);
}

void platform_joy_name(int device, char *out, size_t size)
{
    if (size == 0) return;
    out[0] = '\0';
    if (!start() || device < 0 || device >= devices) return;
    const char *const n = SDL_GetJoystickNameForID(ids[device]);
    SDL_strlcpy(out, n != NULL ? n : "", size);
}

bool platform_joy_caps(int device, char *name, size_t name_size, int *buttons, uint32_t *axes)
{
    SDL_Joystick *j = joy_sdl3_device_of(device);
    if (j == NULL) return false;
    if (name != NULL && name_size > 0) {
        const char *n = SDL_GetJoystickName(j);
        SDL_strlcpy(name, n != NULL ? n : "", name_size);
    }
    const bool pad = pads[device] != NULL;
    if (buttons != NULL) *buttons = pad ? PAD_BUTTONS : SDL_GetNumJoystickButtons(j);
    if (axes != NULL) {
        int n = pad ? AXES : SDL_GetNumJoystickAxes(j);
        /* port: bound pedals are the virtual pad's third and fourth axes: a wheel of three axes brakes too */
        if (!pad && control_map_pedals_bound(bindings_of(device), n, SDL_GetNumJoystickButtons(j), SDL_GetNumJoystickHats(j))) n = AXES;
        *axes = 0;
        for (int k = 0; k < AXES && k < n; k++) *axes |= 1u << k;
    }
    return true;
}

/* the keys of every pad open so far, as they are now */
static void virtual_refresh(void)
{
    follow_devices();   /* a pad plugged in while nothing else reads one is found here, opened, and its keys read below */
    for (int d = 0; d < devices; d++) {
        RawPad raw;
        if (opened[d] == NULL || !platform_joy_raw(d, &raw)) continue;
        platform_joy_virtual_set(d, control_map_apply(bindings_of(d), &raw).keys);
    }
}

static int32_t last_fine = VIRTUAL_NO_FINE;   /* VirtualPad.fine of the last read, with the device it was of */
static int last_fine_device = -1;

int32_t platform_joy_fine(int device) { return device == last_fine_device ? last_fine : VIRTUAL_NO_FINE; }

bool platform_joy_read(int device, uint32_t *buttons, int32_t axis[4])
{
    RawPad raw;
    last_fine = VIRTUAL_NO_FINE;
    if (!platform_joy_raw(device, &raw)) return false;
    const VirtualPad v = control_map_apply(bindings_of(device), &raw);
    last_fine = v.fine, last_fine_device = device;
    *buttons = v.buttons;
    for (int k = 0; k < 4; k++) axis[k] = v.axis[k];
    platform_joy_virtual_set(device, v.keys);
    return true;
}

int platform_joy_menu(int device, uint32_t *buttons, int *dx, int *dy)
{
    RawPad raw;
    MenuInput m;
    if (!platform_joy_raw(device, &raw) || !control_map_menu(bindings_of(device), &raw, &m)) return 0;
    *buttons = (m.accept ? 1u : 0u) | (m.back ? 2u : 0u);
    *dx = m.dx, *dy = m.dy;
    return 1;
}

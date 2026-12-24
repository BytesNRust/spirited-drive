/* The joystick and its force-feedback stick (drive_joy.h). */
#include "viewer/drive_joy.h"

#include "platform/platform.h"
#include "game/frontend/save_files.h"
#include "game/race/race_camera.h"
#include "game/race/race_forces.h"
#include "game/sys/port_controls.h"
#include "game/sys/port_follow.h"
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/sys/joy_calibrate.h"
#include "game/sys/joy_pad.h"
#include "game/sys/resource.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { AXIS_MIN = 0, AXIS_MIDDLE = 0x8000, AXIS_MAX = 0xffff, Z_AXIS = 2, R_AXIS = 3 };

static JoyState joy;
static JoyStart start;
static RaceForces forces;
static bool started, forces_open;
static RaceState *quiet_race;   /* port (replay_no_ffb): the race whose replay leaves the stick still */
static int replay_no_ffb, was_quiet;

/* a replay that starts silent clears what was already running (a vibration holds until cleared), once */
static bool quiet(void)
{
    const int silent = race_forces_replay_silent(quiet_race, replay_no_ffb);
    if (race_forces_edge(&was_quiet, silent)) race_forces_clear(quiet_race);
    return silent != 0;
}

static int32_t joy_read(void *ctx, int32_t device, uint32_t *buttons, int32_t axis[JOY_AXES])
{
    (void)ctx;
    return platform_joy_read(device, buttons, axis) ? 1 : 0;
}

static int32_t joy_menu(void *ctx, int32_t device, uint32_t *buttons, int32_t *dx, int32_t *dy)
{
    (void)ctx;
    int hx = 0, hy = 0;
    if (!platform_joy_menu(device, buttons, &hx, &hy)) return 0;
    *dx = hx, *dy = hy;
    return 1;
}

static const JoyOps JOY = { NULL, joy_read, joy_menu };

/* 0043bc00's place: the stick measured as resting at its mids, with the
 * whole of each axis's travel */
static void calibrate(void *ctx, int32_t mode)
{
    (void)ctx, (void)mode;
    uint32_t buttons = 0;
    int32_t rest[JOY_AXES] = { AXIS_MIDDLE, AXIS_MIDDLE, AXIS_MIDDLE, AXIS_MIDDLE };
    if (!platform_joy_read(start.device, &buttons, rest))
        for (int k = 0; k < JOY_AXES; k++) rest[k] = AXIS_MIDDLE;
    joy.x_min = joy.y_min = joy.z_min = joy.r_min = AXIS_MIN;
    joy.x_max = joy.y_max = joy.z_max = joy.r_max = AXIS_MAX;
    joy.x_mid = rest[0], joy.y_mid = rest[1], joy.z_mid = rest[Z_AXIS];
    joy_calibrate(&joy, start.has_axis[Z_AXIS] != 0 || start.has_axis[R_AXIS] != 0);
    start.present = 1;
}

/* 0043cb50: the stick's device rather than ports 1..4 */
static void open_forces(void *ctx)
{
    (void)ctx;
    if (!forces_open) forces_open = platform_forces_open(start.device);
}

enum { GUID_SIZE = 33 };
static char chosen_guid[GUID_SIZE];   /* port: the pad the player chose, by its GUID (platform_joy_guid); "" for auto: the first gamepad, else the first joystick */

/* the place of the chosen pad in the platform's list, -1 when none is chosen or it is not plugged in */
static int chosen_place(void)
{
    if (chosen_guid[0] == '\0') return -1;
    const int n = platform_joy_count();
    for (int d = 0; d < n; d++) {
        char guid[GUID_SIZE];
        platform_joy_guid(d, guid, sizeof guid);
        if (strcmp(guid, chosen_guid) == 0) return d;
    }
    return -1;
}

static int32_t count(void *ctx)
{
    (void)ctx;
    return platform_joy_count();
}

static int32_t caps(void *ctx, int32_t device, char *name, int32_t *buttons, uint32_t *flags)
{
    (void)ctx;
    int n = 0;
    const int chosen = chosen_place();
    if (chosen >= 0 && device != chosen) return 0;   /* port: a pad the player chose is the only device the start sees */
    if (!platform_joy_caps(device, name, JOY_NAME_SIZE, &n, flags)) return 0;
    *buttons = n;
    return 1;
}

static uint32_t picked_id;       /* port: the device the game picked (platform_joy_id), 0 when none */
static uint32_t picked_axes;     /* port: the axes the picked device had at the pick: pedals bound since give it two more */

static uint32_t axes_now(void)
{
    uint32_t axes = 0;
    return start.found && platform_joy_caps(start.device, NULL, 0, NULL, &axes) ? axes : 0;
}
static unsigned seen_generation;   /* port: the platform's list as the pick last saw it */

/* port: what the log says of the pad the game plays with: its name and its kind, no path */
static void log_picked(void)
{
    char name[JOY_NAME_SIZE] = "";
    int buttons = 0;
    uint32_t axes = 0;
    if (!start.found || !platform_joy_caps(start.device, name, sizeof name, &buttons, &axes)) {
        port_log("pad: none picked\n");
        return;
    }
    port_log("pad: picked %s, %s\n", name, platform_joy_is_gamepad(start.device) ? "gamepad" : "joystick");
}

static void pick(int16_t *controls, int16_t german)
{
    const JoyStartOps ops = { NULL, calibrate, open_forces, count, caps };
    joy_start(&start, &joy, controls, german, resource_dir(PATH_CONFIG), &save_files_ops, &JOY, &ops);
    start.brake_wins = port_brake_over_gas();   /* port (brake_over_gas) */
    picked_id = start.found ? platform_joy_id(start.device) : 0;
    platform_controls_use(start.found ? start.device : -1);   /* port: its own bindings and settings are the ones shown and changed */
    picked_axes = axes_now();
    seen_generation = platform_joy_generation();
    log_picked();
}

/* port (#549): a menu input the device never lets go of, named in the log; capped, a long corner in a race menu's poll counts too */
static void stuck_input(const char *input)
{
    static int told;
    if (told < 8) told++, port_log("pad: %s held for 5 s, ignored in the menus until it is let go\n", input);
}

void drive_joy_start(int16_t *controls, int16_t german)
{
    if (started) return;
    started = true;
    joy_stuck_watch(platform_ticks_ms, stuck_input);
    drive_joy_choose(port_controls_load().pad_guid);   /* port: the device the Controls Setup Device row chose (controls.cfg), "" auto */
    pick(controls, german);
}

/* port: the pad is chosen again when the devices changed (a pad plugged in after the start, the picked one gone, a better one that came while another was picked): joy_start's
 * first device, which the platform lists the best first (force feedback, a wheel, a gamepad, more axes). A pad that is still the best one is left as it is, and with no device left nothing is redone: the controls the start
 * put back to the keys' when there was no pad are not its to put back again. */
static void pick_now(void);

static void pick_again(void)
{
    if (start.found && picked_id != 0 && platform_joy_id(start.device) == picked_id && axes_now() != picked_axes) {
        pick_now();
        return;
    }
    const unsigned now = platform_joy_generation();
    if (now == seen_generation) return;
    seen_generation = now;
    const bool still = start.found && picked_id != 0 && platform_joy_id(start.device) == picked_id;
    const int chosen = chosen_place();
    const bool kept = chosen >= 0 ? still && start.device == chosen : still && start.device == 0;
    if (kept || platform_joy_count() == 0) return;
    pick_now();
}

/* the pick made over, the forces that were on the old pad let go; the player's own controls are left as they are */
static void pick_now(void)
{
    if (forces_open) platform_forces_close();
    forces_open = false;
    int16_t no_controls[JOY_CONTROLS] = { 0 };
    pick(no_controls, 0);
}

/* the game plays with this device now: the one picked, while it is still plugged in */
static int in_use_place(void)
{
    if (!start.found || picked_id == 0 || platform_joy_id(start.device) != picked_id) return -1;
    return start.device;
}

static void describe(int place, DriveJoyDevice *e, int in_use)
{
    e->id = platform_joy_id(place);
    e->gamepad = platform_joy_is_gamepad(place) ? 1 : 0;
    e->in_use = in_use;
    platform_joy_guid(place, e->guid, sizeof e->guid);
    platform_joy_name(place, e->name, sizeof e->name);
}

int drive_joy_devices(DriveJoyDevice *out, int max)
{
    const int n = platform_joy_count(), used = in_use_place();
    int listed = 0;
    for (int d = 0; d < n && listed < max; d++)
        if (platform_joy_id(d) != 0) describe(d, &out[listed++], d == used);
    return listed;
}

int drive_joy_in_use(DriveJoyDevice *out)
{
    const int used = in_use_place();
    if (used < 0) return 0;
    describe(used, out, 1);
    return 1;
}

void drive_joy_choose(const char *guid)
{
    snprintf(chosen_guid, sizeof chosen_guid, "%s", guid != NULL ? guid : "");
    if (started) pick_now();
}

const char *drive_joy_chosen(void) { return chosen_guid; }

const JoyStart *drive_joy_state(void) { return &start; }

void drive_joy_menu(JoyState **j, int32_t *present, int32_t *device, const JoyOps **ops)
{
    if (started) pick_again();   /* port: a pad plugged in or out while the menus are up is picked here, as the race's read does */
    *j = &joy, *present = start.present, *device = start.device, *ops = &JOY;
}

void drive_joy_pad_read(InputPad *pad)
{
    if (started) pick_again();   /* port: a pad plugged in or out since the last read */
    if (forces_open) (void)quiet();   /* port (replay_no_ffb): the edge, seen even when nothing asks for a force */
    static PortFollow brake;   /* port (brake_over_gas): the start runs once a game; the mode's or the row's change with no restart is followed */
    start.brake_wins = port_follow(&brake, port_brake_over_gas);
    joy_pad_read(&joy, &start, &JOY);
    pad->x = joy.pad_x;
    pad->y = joy.pad_y;
    pad->buttons = (uint8_t)joy.pad_buttons;
}

int32_t drive_joy_fine(void) { return started && start.present ? platform_joy_fine(start.device) : -32768; }

/* RaceSounds' force ops, user the race */
static void jolt_tone(void *user, int32_t strength, int32_t direction, int32_t ms)
{
    (void)user;
    if (quiet()) return;
    platform_forces_jolt(strength, direction, ms);
}

static void knock_wheel(void *user, int32_t strength, int32_t ms)
{
    (void)user;
    if (quiet()) return;
    platform_forces_knock(strength, ms);
}

static void buffet(void *user, int32_t speed, int32_t kick)
{
    (void)speed, (void)kick;
    if (quiet()) return;
    race_buffet(user, 1);
}

static void jolt(void *user, int32_t car_a, int32_t car_b, int32_t x, int32_t y, int32_t z, int32_t impulse)
{
    (void)car_b, (void)y, (void)z;
    const RaceState *race = user;
    race_jolt(&forces, race->start_clock, race->viewed, race->cars[car_a]->player, x, impulse, &race->sounds);
}

static void vector(void *user, int32_t x, int32_t y)
{
    (void)user;
    if (!quiet() && !platform_forces_wheel()) platform_forces_vector(x, y);   /* a wheel has the torque below instead */
}

static void slip(void *user, int32_t strength, int32_t hz, int32_t road)
{
    (void)user;
    if (!quiet() && platform_forces_wheel()) platform_forces_slip(strength, hz, road);
}

static void torque(void *user, int32_t torque, int32_t centring)
{
    (void)user;
    if (!quiet() && platform_forces_wheel()) platform_forces_torque(torque, centring);
}
static void weight(void *user, int32_t damper, int32_t friction)
{
    (void)user;
    if (!quiet() && platform_forces_wheel()) platform_forces_weight(damper, friction);
}
static void release(void *user) { race_buffet(user, 0); }
static int32_t on_wheel(void *user) { (void)user; return platform_forces_wheel(); }

static void vibration(void *user, int32_t axis, int32_t a, int32_t b, int32_t c)
{
    (void)user;
    if (quiet()) return;
    platform_forces_vibration(axis, a, b, c);
}

static void vibration_clear(void *user, int32_t axis) { (void)user; platform_forces_vibration_clear(axis); }
static void enable(void *user) { (void)user; platform_forces_enable(true); }
static void disable(void *user) { (void)user; platform_forces_enable(false); }
static void clear(void *user) { (void)user; platform_forces_clear(); }
static void buffeting(void *user, int32_t level)
{
    (void)user;
    if (!quiet()) platform_forces_buffeting(level);
}

int32_t drive_joy_forces_test(const PortControls *c, int32_t step)
{
    enum { FULL = 100, RIGHT_DEGREES = 90, LEFT_DEGREES = 270, PUSH_MS = 400,
           TEST_CENTRING = 3, TEST_SLIP = 4, TEST_ROAD = 5, TEST_IMPACT = 6, TEST_WEIGHT = 7, TEST_SLIP_STRENGTH = 60, TEST_SLIP_HZ = 20, TEST_ROAD_STRENGTH = 20, TEST_ROAD_HZ = 44 };
    if (step == 2) {
        platform_forces_vibration_clear(0);   /* a pad's road shake lasts until it is told to stop */
        if (forces_open) forces_open = platform_forces_open(start.device);   /* the race takes them as open: nothing else opens them again */
        else platform_forces_close();
        return 1;
    }
    if (!platform_forces_open(start.found ? start.device : 0)) return 0;   /* every step: a row's try may begin at any of them */
    const PortControls saved = platform_controls_get();
    PortControls push = *c;
    platform_controls_set(&push);   /* the page's Device type decides whether this is a wheel (#549) */
    if (platform_forces_wheel()) {   /* a wheel: each effect apart, at the screen's strengths (the impact at the Impacts row's): steps 0 and 1 the steering force each way, 3 the centring, 4 a slip, 5 the road's texture, 6 an impact */
        platform_forces_torque(0, 0);
        platform_forces_slip(0, 0, 0);
        platform_forces_weight(0, 0);
        if (step == 0 || step == 1) platform_forces_torque(step == 0 ? FULL : -FULL, 0);
        else if (step == TEST_CENTRING) platform_forces_torque(0, FULL);
        else if (step == TEST_SLIP) platform_forces_slip(TEST_SLIP_STRENGTH, TEST_SLIP_HZ, 0);
        else if (step == TEST_ROAD) platform_forces_slip(TEST_ROAD_STRENGTH, TEST_ROAD_HZ, 1);
        else if (step == TEST_IMPACT) platform_forces_jolt(FULL, RIGHT_DEGREES, PUSH_MS);
        else if (step == TEST_WEIGHT) platform_forces_weight(FULL, FULL);
        platform_controls_set(&saved);
        return 1;
    }
    if (step == TEST_ROAD) {   /* the road's shake as the race sends it, at the Road effects row's value */
        platform_forces_vibration(0, TEST_ROAD_STRENGTH, TEST_ROAD_STRENGTH, TEST_ROAD_HZ);
        platform_controls_set(&saved);
        return 1;
    }
    if (step != TEST_IMPACT) push.ffb_impacts = FULL;   /* the push tries the strength, whatever the kicks are set to; the Impacts row tries the kicks */
    platform_controls_set(&push);
    platform_forces_jolt(FULL, step == 0 ? RIGHT_DEGREES : LEFT_DEGREES, PUSH_MS);
    platform_controls_set(&saved);
    return 1;
}

void drive_joy_install(RaceState *race)
{
    quiet_race = race;
    was_quiet = 0;
    replay_no_ffb = port_replay_no_ffb();
    race->effects = forces_open ? 1 : 0;
    if (!forces_open) return;
    race->sounds.tone = jolt_tone;
    race->sounds.buffet = buffet;
    race->sounds.jolt = jolt;
    race->sounds.force = vector;
    race->sounds.slip = slip;
    race->sounds.weight = weight;
    race->sounds.torque = torque;   /* the device is asked when it sends: a wheel picked later in the race takes it, a stick and a pad ignore it */
    race->sounds.force_release = release;
    race->sounds.wheel = on_wheel;
    race->sounds.knock = knock_wheel;
    race->sounds.vibration = vibration;
    race->sounds.vibration_clear = vibration_clear;
    race->sounds.forces_enable = enable;
    race->sounds.forces_disable = disable;
    race->sounds.forces_clear = clear;
    race->sounds.buffeting = buffeting;
}

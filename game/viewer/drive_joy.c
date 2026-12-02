/* The joystick and its force-feedback stick (drive_joy.h). */
#include "viewer/drive_joy.h"

#include "platform/platform.h"
#include "game/frontend/save_files.h"
#include "game/race/race_camera.h"
#include "game/race/race_forces.h"
#include "game/sys/port_follow.h"
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/sys/joy_calibrate.h"
#include "game/sys/joy_pad.h"
#include "game/sys/resource.h"

#include <stdbool.h>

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

static const JoyOps JOY = { NULL, joy_read };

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

static uint32_t chosen_id;   /* port: the device the player chose (platform_joy_id), 0 for auto: the first gamepad, else the first joystick */

/* the chosen device is plugged in */
static bool chosen_there(void)
{
    const int n = chosen_id != 0 ? platform_joy_count() : 0;
    for (int d = 0; d < n; d++)
        if (platform_joy_id(d) == chosen_id) return true;
    return false;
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
    if (chosen_there() && platform_joy_id(device) != chosen_id) return 0;   /* port: a device the player chose is the only one the start sees */
    if (!platform_joy_caps(device, name, JOY_NAME_SIZE, &n, flags)) return 0;
    *buttons = n;
    return 1;
}

static uint32_t picked_id;       /* port: the device the game picked (platform_joy_id), 0 when none */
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
    seen_generation = platform_joy_generation();
    log_picked();
}

void drive_joy_start(int16_t *controls, int16_t german)
{
    if (started) return;
    started = true;
    pick(controls, german);
}

/* port: the pad is chosen again when the devices changed (a pad plugged in after the start, the picked one gone, a gamepad that came while a plain joystick was picked): joy_start's
 * first device, which the platform lists a gamepad first. A pad that is still the best one is left as it is, and with no device left nothing is redone: the controls the start
 * put back to the keys' when there was no pad are not its to put back again. */
static void pick_now(void);

static void pick_again(void)
{
    const unsigned now = platform_joy_generation();
    if (now == seen_generation) return;
    seen_generation = now;
    const bool still = start.found && picked_id != 0 && platform_joy_id(start.device) == picked_id;
    const bool kept = chosen_there() ? still && picked_id == chosen_id : still && (platform_joy_is_gamepad(start.device) || !platform_joy_is_gamepad(0));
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

int drive_joy_devices(DriveJoyDevice *out, int max)
{
    const int n = platform_joy_count();
    int listed = 0;
    for (int d = 0; d < n && listed < max; d++) {
        DriveJoyDevice *const e = &out[listed];
        int buttons = 0;
        uint32_t axes = 0;
        e->id = platform_joy_id(d);
        e->gamepad = platform_joy_is_gamepad(d) ? 1 : 0;
        e->name[0] = '\0';
        if (e->id != 0 && platform_joy_caps(d, e->name, sizeof e->name, &buttons, &axes)) listed++;
    }
    return listed;
}

void drive_joy_choose(uint32_t id)
{
    chosen_id = id;
    if (started) pick_now();
}

uint32_t drive_joy_chosen(void) { return chosen_id; }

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

/* RaceSounds' force ops, user the race */
static void jolt_tone(void *user, int32_t strength, int32_t direction, int32_t ms)
{
    (void)user;
    if (quiet()) return;
    platform_forces_jolt(strength, direction, ms);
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
    if (!quiet()) platform_forces_vector(x, y);
}
static void release(void *user) { race_buffet(user, 0); }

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
    race->sounds.force_release = release;
    race->sounds.vibration = vibration;
    race->sounds.vibration_clear = vibration_clear;
    race->sounds.forces_enable = enable;
    race->sounds.forces_disable = disable;
    race->sounds.forces_clear = clear;
    race->sounds.buffeting = buffeting;
}

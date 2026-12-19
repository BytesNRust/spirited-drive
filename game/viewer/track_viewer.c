/* `tnfs --drive`: the race the menus and the command line start, on the ported race loop: the cars and specs loaded, the
 * race started (start_drive) and ended (drive_end), and the entries track_viewer.h gives the menus. Its frame is
 * drive_draw.c, the wide screen drive_wide.c, the bumper view drive_bumper_draw.c, its loop, window and screenshots
 * drive_run.c (drive_session.h holds what they share); `--track`'s fly-through is track_fly.c and a track's loading
 * track_load.c. */
#include "viewer/live_run.h"
#include "viewer/track_viewer.h"
#include "game/race/track_traits.h"
#include "viewer/drive_session.h"
#include "viewer/track_viewer_cars.h"
#include "viewer/shine_class.h"
#include "game/race/car_registry.h"
#include "game/sys/car_pieces.h"
#include "game/race/car_load.h"
#include "game/race/single_rival.h"
#include "game/race/race_chase.h"
#include "game/race/race_detail.h"
#include "game/race/ai_setup.h"
#include "game/race/race_draw_setup.h"
#include "game/sys/port_extras.h"
#include "game/sys/free_laps.h"
#include "game/race/track_wall.h"
#include "game/sys/race_records.h"
#include "game/sys/reverse_track.h"
#include "game/race/race_schedule.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "formats/stock_content.h"
#include "game/sys/track_pieces.h"
#include "game/sys/track_registry.h"
#include "game/sys/race_records_tracks.h"
#include "game/race/car_livery.h"
#include "game/race/car_paint.h"
#include "viewer/drive_livery.h"
#include "viewer/drive_replay.h"
#include "viewer/drive_light.h"
#include "viewer/drive_lamps.h"
#include "game/race/weather.h"
#include "game/sys/bands.h"
#include "game/race/race_replay_image.h"
#include "viewer/drive_slide.h"
#include "viewer/drive_joy.h"
#include "viewer/drive_smoke.h"
#include "game/sys/port_log.h"
#include "game/viewer/view_lamps.h"
#include "game/viewer/replay_mode.h"
#include "game/sys/shape_bank.h"
#include "game/race/lunar_springs.h"
#include "game/race/session_rules.h"
#include "game/sys/extras_marks.h"
#include "game/race/difficulty.h"
#include "game/race/rally_gravel.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include "game/viewer/scenery_dump.h"
#include "game/race/wet_zones.h"
#include "game/race/weather_snow.h"
#include <string.h>
#include <time.h>

/* port: the menus' (or the replay's) time of day for the track raced, 004fbae0[track], kept in a replay */
static int32_t drive_time_of_day = 1;

/* Drive mode (`tnfs --drive NAME [--car N]`): the ported race loop with
 * the follow camera (race_chase) on the player's car. Keys as the game's
 * defaults: arrows steer and work the pedals, A and Z change gear (an
 * automatic starts in neutral: A for drive, Z for reverse; the gears work
 * after 5 seconds), Space and H the 0x8000 / 0x4000 bits. The race's key
 * commands (004381f8, drive_keys): C the next view kind (0040594c; the race
 * turns to 13 while the car does not face the road), Alt + Ctrl + 1..8
 * another car, F1 the next view row, F2 the window size, F3 the detail,
 * F4 / F6 their flags, F5 the sound and music off and on. F9, a
 * development key standing in for the menus: the director's replay, and
 * during it back to the race (drive_replay.h). Headless, TNFS_REPLAY_AT and
 * TNFS_REPLAY_BACK press it on those frames. */
enum {
    DRIVE_VIEW = 5            /* the kind the record takes attached to a car (004f8020) */
};

RaceSim drive_sim;
DriveInput drive_input;
TrackViewerLink drive_link;  /* a link race's, taken by the next drive */
int drive_link_on;

DriveKeys drive_keys;
DriveReplay drive_replay;

DrivePause drive_pause;
DriveMenu drive_menu;

DriveCars drive_cars;
DriveHud drive_hud;
DriveBumper drive_bumper;  /* port: EXTRAS' Bumper Mirror / Radar, F1 / F2 in a race */
DriveMirror bumper_mirror;  /* port: the bumper view's mirror, the same for every car (drive_mirror_start_own) */
static DriveSmoke drive_smoke;

/* 00405210 for the race (race->select_view): the camera takes its view's
 * layout for the window size. */
static void select_view(void *user, RaceCamera *camera, int32_t view, int32_t size)
{
    race_view_select(user, camera, view, size);
}

/* port: an environment switch for the checks (1 / 0), else `otherwise` */
static int env_switch(const char *name, int otherwise)
{
    const char *v = getenv(name);
    return v != NULL ? atoi(v) != 0 : otherwise;
}

/* port: the menu's Ultra, TNFS_VIEW_ULTRA overriding port.cfg's view_ultra for the checks */
static int view_ultra_on(const PortSettings *ps) { return env_switch("TNFS_VIEW_ULTRA", ps->view_ultra); }

/* port: the race about to start: its 640 x 480 rows without the strip in every format but Stock's (the exe's black strip under the outside view), the field's adjustment, and
 * 640 wide until drive_wide_size */
static void drive_wide_setup(void)
{
    const PortSettings ps = port_settings_load();
    screen_layouts(SCREEN_W, ps.profile == PROFILE_STOCK, drive_views.layouts[HIGH_SCREEN]);
    drive_wide.fov_adjust = ps.fov_adjust;
    /* port: the "ultra" view distance (TNFS_VIEW_ULTRA=1 / 0 overrides port.cfg for the checks) and F3's rotation */
    const int ultra = view_ultra_on(&ps);
    const int f3 = env_switch("TNFS_F3_ULTRA", ps.f3_ultra);
    drive_keys_port(f3, ultra);
    ported_view_set_reach(ultra ? DRAW_SEGMENTS_ULTRA : 0);
    /* port: Perspective Correction, Texture Filter and Fog live on the Graphics screen now and are read from port.cfg
     * (port_settings_load still falls back to the mode's file for a file written before they moved). The TNFS_MODERN_3D,
     * TNFS_TEXTURE_FILTER and TNFS_FOG env vars override them for the checks. */
    const PortExtras extras = port_extras_load();
    const int weather = port_weather();   /* port: weather=fog needs the per-pixel fog of Modern 3D, so it turns Modern 3D on */
    ported_view_set_modern(env_switch("TNFS_MODERN_3D", ps.perspective) || weather == WEATHER_FOG);
    ported_view_set_weather(weather);
    ported_view_set_look(env_switch("TNFS_TEXTURE_FILTER", ps.texture_filter), env_switch("TNFS_FOG", ps.fog));
    /* port: the render threads (the Graphics screen's "Render threads" row, port.cfg's render_bands). The
     * TNFS_BANDS environment variable wins over the file's value, and "auto" is as many as the logical cores. */
    bands_apply(ps.render_bands);
    drive_bumper_start(&drive_bumper, env_switch("TNFS_BUMPER_MIRROR", extras.bumper_mirror),
                       env_switch("TNFS_BUMPER_RADAR", extras.bumper_radar && port_host_allows_radar_and_camera()));   /* port (online): not under a Stock/Restored host */
    drive_mirror_free(&bumper_mirror);  /* the last track's horizon with it */
    drive_mirror_start_own(&bumper_mirror, DRIVE_BUMPER_MIRROR_PERCENT);
    race_detail_set_ceiling(ultra || f3 ? DRAW_SEGMENTS_ULTRA : 0);
    drive_wide.width = SCREEN_W;
    drive_wide.ready = 0;
}

enum {
    HEAD_TO_HEAD = 1,       /* RaceField.race_type */
    SINGLE_RACE = 2,
    DRIVE_SEED = 0x2b67,    /* 004fb7f4's stand-in for --drive without the menus */
    REPLAY_KIND = 1,        /* 00524e9f for a replay played back (0042c498's 1..3): any set */
    WARRIOR_CAR = 11        /* the secret car (CONCEPTCAR), "Traffc" */
};

/* Slot 0 the human's `model`, then the other race models (0..7) as
 * computer racers (a single race, as test_race runs it); racers 1 drives
 * alone. race_type 0..3: the cars 0042702c sets for it, the police and
 * traffic (slots past the racers) by their drawn models. */
TrackViewerMenus drive_menus;
int drive_menus_on;
const ReplayRace *replay_of;   /* the replay played back, its file replay_file; NULL a race */
static const uint8_t *replay_file;
static size_t replay_file_size;   /* its size, the trailers included */
static int replay_request;            /* 0044f534's: 4 or 5 */
TrackViewerResults drive_results;

TrackViewerResults track_viewer_drive_results(void) { return drive_results; }
DriveCount drive_count;
static DriveTold drive_told;
DriveTold track_viewer_drive_told(void) { return drive_told; }

void track_viewer_drive_menus(const TrackViewerMenus *m)
{
    drive_menus = *m;
    drive_menus_on = 1;
}

void track_viewer_drive_link(const TrackViewerLink *l)
{
    drive_link = *l;
    drive_link_on = l->humans >= 1 && l->humans <= RACE_PLAYERS && l->slot >= 0 && l->slot < l->humans;
}

/* port (online): the link's exchange (the setup and the host's rules) is done before the track loads, since the rules say which track (reversed, the moon's, the time of day) to
 * load: start_drive takes its results */
static struct { int done; const uint8_t *entries; uint32_t seed, flags; } early;

/* 004273d0 in a link game: this machine's entry (its car and aids, as a solo race's first) out, every slot's back */
static const uint8_t *link_entries(int model, uint32_t *seed, uint32_t *flags)
{
    RaceEntry own;
    memset(&own, 0, sizeof own);
    own.car = model, own.automatic = 1;
    if (drive_menus_on) own.automatic = drive_menus.automatic, own.anti_lock = drive_menus.anti_lock, own.traction = drive_menus.traction;
    return drive_link.exchange(&own, drive_menus_on ? drive_menus.game_state : NULL, &link_wait_ticks, seed, flags);
}

/* 004275f8 for a replay: 0052b316, 0044f528 and 0044f534(4); the cars' models 00457870 drew against the file's */
static void replay_begin(void)
{
    enum { MODELS_AT = 0x2d8 };
    RaceState *race = &drive_sim.race;
    drive_replay.file = replay_file, drive_replay.file_size = replay_file_size;
    race->replay = 1;
    race_replay_end_clear(&drive_replay.dir);
    race_replay_request(&drive_replay.dir, replay_request);
    for (int i = 0; i < RACE_CARS; i++) {
        const uint8_t *m = replay_file + MODELS_AT + 4 * i;
        const int32_t model = (int32_t)(m[0] | m[1] << 8 | m[2] << 16 | (uint32_t)m[3] << 24);
        if (race->models[i] != model)
            port_log("track_viewer: the replay's slot %d model %d, drawn %d\n", i, model, race->models[i]);
    }
}

/* port (replay extras): the replay's own moon, gravity and gravel when its record has them; NULL for a race, or a replay without them
 * (the CD's, an older port's), which takes the switches as they are now */
static const ReplayConditions *replay_extras(void)
{
    return replay_of != NULL && replay_of->conditions_known && replay_of->conditions.extras_known ? &replay_of->conditions : NULL;
}

/* port: the moon's textures on Rusty Springs' rally (lunar_springs.h): the mode's file's switch, a replay's own */
static int drive_moon(void)
{
    const ReplayConditions *x = replay_extras();
    return x != NULL ? x->moon : race_extras().lunar_springs;
}

/* port: lunar_gravity (lunar_springs.h): the moon's race takes the moon's pull and grip (track_gravity.h); a replay's own */
static int lunar_gravity_race(const char *name, int arcade)
{
    const ReplayConditions *x = replay_extras();
    if (x != NULL) return x->lunar_gravity;
    const PortExtras e = race_extras();
    return lunar_gravity_active(race_sim_track_index(name), arcade, e.lunar_springs, e.lunar_gravity);
}

/* port (tunnel_dry): how much rain reaches each node, from the road's own property bytes (wet_zones.h): the places file's tunnels and Coastal's galleries, as the weather's looks; kept for the race's life, the next drive frees it */
static uint8_t *drive_wet_open;

static int drive_snow;   /* port (snow_weather): this race's track is a snowy one (its places file's `snow 1`) and the switch is on; set before the field is made */

static const Tri *drive_wet_tri;   /* what drive_wet_open was made from, for the light editor's reload (drive_wet_reload) */
static char drive_wet_name[16];
static int drive_wet_reversed;

static const uint8_t *drive_wet_open_make(const Tri *tri, const char *name, int reversed)
{
    free(drive_wet_open);
    drive_wet_open = wet_zones_for_track(tri, name, reversed);
    drive_wet_tri = tri, drive_wet_reversed = reversed;
    snprintf(drive_wet_name, sizeof drive_wet_name, "%s", name);
    return drive_wet_open;
}

/* port (light_edit): the places file saved in the race: the dry zones are made again from it, over the same array (the race holds its pointer; the ring's length does not change), the new ones freed after the copy.
 * 0 with no zones made. Only the light editor calls it: without it nothing changes. */
int drive_wet_reload(void)
{
    if (drive_wet_open == NULL || drive_wet_tri == NULL) return 0;
    uint8_t *again = wet_zones_for_track(drive_wet_tri, drive_wet_name, drive_wet_reversed);
    if (again == NULL) return 0;
    memcpy(drive_wet_open, again, drive_wet_tri->ring_nodes);
    free(again);
    port_log("wet zones: %s made again\n", drive_wet_name);
    return 1;
}

static CarSpecs human_specs[RACE_PLAYERS];  /* a link race's other humans' */

/* The race field for a race: its racers, type and counts, seed, flags and mirroring; the racer count the field settles on. */
static int drive_field_init(RaceField *field, const char *name, int racers, int race_type, uint32_t seed, uint32_t flags)
{
    memset(field, 0, sizeof *field);
    field->racers = racers;
    field->race_type = racers > 1 ? SINGLE_RACE : 0;
    if (race_type >= 0) {
        field->race_type = race_type;
        race_field_counts(field, track_traits_of_stem(name).traffic, track_traits_of_stem(name).police, flags, drive_link_on);  /* 0052b312: no police in a link game */
        racers = field->racers;
    }
    field->seed = seed;
    field->track_flags = flags;
    field->mirrored = drive_menus_on ? drive_menus.variant_m != 0 : 0;  /* 004fbad8 / 004fbadc: the cheats' and track select's */
    return racers;
}

/* The field's entries: the racers' names and cars, the menus' and the opponent's picks, the link machines' entries and specs; 0 if a human's specs do not load. */
static int drive_field_entries(RaceField *field, const char *data_root, int model, int racers, const uint8_t *entries)
{
    drive_cars.data_root = data_root;
    drive_cars.tint.tint = (RacePaletteTint){ 0x10000, 0x100, 0, 0x100, 0x100 };
    drive_cars.tint.tint_ready = 1;
    for (int i = 0, next = 0; i < racers; i++) {
        if (i > 0 && next == model) next++;
        const int m = i == 0 ? model : next++;  /* the others: the 8 race models in order */
        if (i == 0) snprintf(field->entries[i].name, sizeof field->entries[i].name, "%s",
                             drive_menus_on && drive_menus.name != NULL ? drive_menus.name : "Player");
        else snprintf(field->entries[i].name, sizeof field->entries[i].name, "%s", car_model_names[m]);
        field->entries[i].car = m;
        field->entries[i].automatic = 1;
    }
    if (drive_menus_on) {
        field->entries[0].automatic = drive_menus.automatic, field->entries[0].anti_lock = drive_menus.anti_lock;
        field->entries[0].traction = drive_menus.traction;
        if (field->race_type == HEAD_TO_HEAD && racers > 1) field->entries[1].car = drive_menus.opponent;
    }
    /* port, for the checks: TNFS_OPPONENT=<car 0..7, 11> the head to head opponent without the menus */
    const char *opponent = getenv("TNFS_OPPONENT");
    if (!drive_menus_on && opponent != NULL && field->race_type == HEAD_TO_HEAD && racers > 1) {
        const int car = atoi(opponent);
        if ((car >= 0 && car <= 7) || car == WARRIOR_CAR) field->entries[1].car = car;
    }
    /* A single race with the other entry's car 8 gets 00457870's field of eight different cars (004c5628); any other
     * car there races seven copies of it. The menus' pick (0042702c's second record) is that entry; --drive without
     * them stands in with the whole field. */
    if (field->race_type == SINGLE_RACE && racers > 1 && !drive_link_on)
        field->entries[1].car = single_rival_car(drive_menus_on, drive_menus.opponent);
    for (int i = 0; entries != NULL && i < drive_link.humans && i < racers; i++) {  /* the machines' entries */
        memcpy(&field->entries[i], entries + sizeof(RaceEntry) * (size_t)i, sizeof field->entries[i]);
        field->entries[i].name[sizeof field->entries[i].name - 1] = 0;   /* port guard: the name came over the network */
        if (i > 0 && !load_specs(data_root, field->entries[i].car, &human_specs[i])) return 0;
        field->specs[i] = i > 0 ? &human_specs[i] : NULL;
    }
    if (drive_link_on) field->humans = drive_link.humans;
    return 1;
}

/* A replay's own field takes the place of the one built, with its humans' specs; 0 if they do not load. */
static int drive_field_replay(RaceField *field, int *arcade, const char *data_root)
{
    if (replay_of != NULL) {  /* the replay's own field (0044d3b0's setup), with its seed and its humans' specs */
        *field = replay_of->field;
        field->track_flags = replay_of->track_flags;
        *arcade = replay_of->arcade;
        field->load = drive_load;
        field->slide = drive_menus_on ? drive_slide : NULL;
        for (int i = 1; i < field->humans && i < RACE_PLAYERS; i++) {
            if (!load_specs(data_root, field->entries[i].car, &human_specs[i])) return 0;
            field->specs[i] = &human_specs[i];
        }
    }
    return 1;
}

/* port (replay mode): the wet grip and the reversed rows a replay's record names are its own, the mode's otherwise */
static int race_rain_grip(void)
{
    const int own = replay_of != NULL ? race_replay_play_rain_grip(&replay_of->conditions) : -1;
    return own >= 0 ? own : port_rain_grip_active();
}
static int race_reverse_rows(void)
{
    const int own = replay_of != NULL ? race_replay_play_reverse_rows(&replay_of->conditions) : -1;
    return own >= 0 ? own : port_reverse_rows();
}

/* The field's port words: the moon's gravity, the rain's grip, the difficulty, the gravel and the pad's, chase's settings. */
static void drive_field_port(RaceField *field, const char *name, int arcade)
{
    field->port_lunar_gravity = lunar_gravity_race(name, arcade);
    field->port_rain_grip = race_rain_grip();
    /* port (difficulty.h): the mode's file's level; Original in a link race, a replay's own (the CD's demos: Original) */
    field->port_difficulty = drive_link_on && session_rules_active() != NULL ? difficulty_from_extras(race_extras().difficulty)   /* port (online): the host's */
        : difficulty_resolve(port_extras_load().difficulty, replay_of != NULL ? &replay_of->field.port_difficulty : NULL, drive_link_on);
    {   /* port: the mode's file's rally_gravel (rally_gravel.h) */
        const PortExtras gravel = race_extras();
        const ReplayConditions *x = replay_extras();   /* port (replay extras): a replay's own */
        field->port_rally_gravel = x != NULL ? x->gravel : rally_gravel_kind(track_traits_of_stem(name).rally_dust, arcade, gravel.lunar_springs, gravel.rally_gravel, drive_snow);
        field->port_rally_road = arcade != 0;
        field->port_analog_pad = port_analog_pad();
        field->port_rally_shoulder_sound = port_rally_gravel_shoulder();
        field->port_chase_height = 1;   /* the follow camera's chase eye (they act only with port_follow_camera; 0 is kept for test_chase_steady's comparison) */
        field->port_chase_steady = 1;
    }
}

static const Track *lit_track;   /* the race's, for drive_relight */
static const char *lit_data_root;
static char lit_name[16];

/* the light of the race's track at `time`, loaded over the one there */
static void drive_light_world(int time)
{
    drive_light_load(port_light_effects(), time, port_settings_load().psx_dir, lit_name, lit_track->tri.node_count);
    drive_light_set_direction(lit_track->reversed);   /* port: a track light file is mirrored to the way the track runs */
    drive_light_set_art(&lit_track->art);
    drive_light_load_synth(&lit_track->tri, lit_name);   /* port: Burnt Sienna and Transtropolis, which the CD has no light for */
    drive_light_load_alt_sky(lit_data_root, lit_name);
    drive_light_set_reversed(lit_track->reversed);   /* port: the light's nodes and sides of the file's own direction */
}

void drive_relight(int time)
{
    if (lit_track == NULL) return;
    drive_light_world(time);
    ported_view_forget_track();
}

/* After the field starts: the light, the track's direction and walls, and the free laps. */
static void drive_start_world(const Track *t, const char *data_root, const char *name, RaceField *field, int laps, int exe_laps, int free_race)
{
    lit_track = t, lit_data_root = data_root;
    snprintf(lit_name, sizeof lit_name, "%s", name);
    drive_light_world(port_light_time());
    drive_sim.race.port_free_laps = free_race;
    drive_sim.race.port_reverse = t->reversed;
    reverse_track_set(t->reversed);
    track_wall_set_inner(t->reversed);   /* the walls where they were */
    track_wall_set_rows(race_reverse_rows());   /* port (reverse_rows) */
    difficulty_running_set(&field->port_difficulty);
    /* port (dep55): the conditions the race's records are marked with (race_records.h) */
    race_records_conditions_set(race_records_conditions_of(port_weather(), drive_snow, field->port_rain_grip, port_light_effects() ? port_light_time() : race_records_original_time(drive_time_of_day),
                                                           field->port_difficulty.rivals, field->port_difficulty.police, field->port_difficulty.traffic));
    port_log("race field: %d racers, police %d, traffic %d\n", field->racers, field->cops, field->traffic);
    race_records_lunar_set(field->port_lunar_gravity);   /* port (dep55): the moon's gravity is a cheat for the records */
    race_schedule_port_wrap = free_race;
    free_laps_set(free_race ? laps : 0);
    if (free_race) port_log("free laps: %d laps (the exe's would be %d)\n", laps, exe_laps);
}

/* The race's port words: the camera, the cheats, the replay's launch and the config.dat words it reads in place. */
static void drive_start_race_words(const char *name, int laps)
{
    drive_sim.race.port_last_camera = replay_of == NULL ? port_last_camera() : 0;   /* port: the race starts in the last camera used */
    drive_sim.race.port_start_camera = 0;
    if (drive_sim.race.port_last_camera != 0) {
        const PortSettings cam = port_settings_load();
        if (cam.camera_kind >= 0 && cam.camera_kind <= 5) drive_sim.race.port_start_camera = cam.camera_kind + 1;
    }
    drive_sim.race.port_follow_camera = port_extras_load().follow_camera && port_host_allows_radar_and_camera();   /* port: the mode's file's Follow camera (CUSTOMIZE, Unlocks & mods) */
    drive_sim.race.port_follow_ring = drive_sim.race.port_follow_camera != 0;   /* port: and its arm behind, a longer one, in a bigger cache */
    if (drive_menus_on && replay_of == NULL) {  /* the cheats' words, shared with the menus in the original */
        const PortExtras cheats = race_extras();
        drive_sim.race.unknown_4c5cd4 = drive_link_on && session_rules_active() != NULL ? cheats.explode : drive_menus.explode;   /* port (online): the host's cheats */
        drive_sim.race.start_input = drive_link_on && session_rules_active() != NULL ? cheats.nitro : drive_menus.start_boost;
        drive_sim.race.port_replay_cameras = drive_menus.replay_cameras;
    }
    if (replay_of != NULL) race_replay_apply_cheats(&drive_sim.race, replay_of);  /* port: the recording's cheat, or the horn's spin-outs are missing */
    port_log("mark:race_start\n");   /* port: the test harness */
    drive_sim.race.port_replay_launch = 1;  /* port: and the NITRO start is recorded in the replay and played back */
    drive_sim.race.port_nitro_start = 1;  /* port: the NITRO start takes N alone or the pad's key (start_keys.h) */
    drive_sim.race.port_pad_and_keys = 1;  /* port: the keys and the pad are both live (input_read.c), not one device per action */
    drive_sim.race.port_stop_replaced = 1;  /* port: a horn's looping voice is cut when a tyre or crash sound takes its channel */
    drive_sim.race.port_time_of_day = drive_time_of_day;  /* the replay's setup keeps it */
    /* config.dat's words the race reads in place: 00524e85 the track, 00524e9f the replay's kind (0 a race; set, the
     * results and records are left alone, 0045af80) with 00524ea1 the laps above it */
    drive_sim.race.frontend_track = drive_menus_on && replay_of == NULL ? drive_menus.track : race_sim_track_index(name);
    drive_sim.race.frontend_laps_word = (int32_t)((uint32_t)(uint16_t)laps << 16) | (replay_of != NULL ? REPLAY_KIND : 0);
}

/* The race's players and their controls: the link's side, the joystick, the menus' game state, the entries' controls and the link's queues. */
static void drive_start_input(void)
{
    if (drive_link_on) {  /* 004275f8 in a link game: 0052b312 1, this machine's car followed and viewed, its side */
        RaceState *race = &drive_sim.race;
        race->playback = 1, race->player = race->viewed = drive_link.slot;
        race->unknown_4fbb0c = drive_link.host, race->unknown_4fb7d4 = 1;
    }
    drive_joy_install(&drive_sim.race);
    if (drive_menus_on && drive_menus.game_state != NULL)
        memcpy(drive_sim.race.game_state, drive_menus.game_state, sizeof drive_sim.race.game_state);
    drive_results = (TrackViewerResults){ 0 };
    drive_told = (DriveTold){ .camera = -1, .replay = replay_of != NULL };
    drive_count_start(&drive_count);
    drive_input_start(&drive_input, &drive_sim.race);
    /* 004275f8: the player's controls (00426ddc's, drive_input_start's above) go into its entry (0042702c's, at
     * local_39, which 004273d0 copies into the setup the replay keeps); then each human's come back out of the
     * entries, a replay's from its file (the CD's demos were driven on a pad). A link race's entries are the
     * machines' exchange, left as they were. */
    if (!drive_link_on) {
        if (replay_of == NULL) drive_sim.race.entries[0].controls = drive_sim.race.controls[0];
        race_controls_from_entries(&drive_sim.race);
    }
    drive_input.hud = &drive_hud.hud;
    drive_input.own_specs = &drive_sim.specs[drive_sim.race.player];  /* port: test harness only (drive_autopilot) */
    if (drive_link_on) {
        drive_input.link = &drive_link, drive_input.stand_in_block = drive_link.stand_ins;
        for (int i = 0; i < drive_link.humans; i++) drive_input.queues[i].active = 1;
        drive_link.racing(drive_input.queues, drive_sim.race.players, drive_link_stand_in);
        drive_sim.race.sounds.start_line = race_stand_in;
    }
}

/* The keys, the pause, the views and the replay's recording, as the race starts. */
static void drive_start_views(uint32_t seed)
{
    drive_keys_start(&drive_keys);
    drive_pause_start(&drive_pause);
    memcpy(drive_views.layouts, race_view_layouts, sizeof drive_views.layouts);
    memcpy(drive_views.rows, race_view_rows, sizeof drive_views.rows);
    drive_views.mode = HIGH_SCREEN;
    drive_wide_setup();
    drive_sim.race.select_view = select_view;
    drive_sim.race.view_user = &drive_views;
    drive_sim.race.window_size = 0;
    race_chase_follow(&drive_sim.race, &drive_sim.race.chase, drive_sim.race.cars[drive_link_on ? drive_link.slot : 0], DRIVE_VIEW);
    if (drive_link_on) {  /* a link game records none (0044edd8 with 0052b312 1): 004fbb0c stays the link's */
        drive_replay_start(&drive_replay, &drive_sim, &drive_views);
        drive_sim.race.unknown_4fbb0c = drive_link.host;
    } else if (!drive_replay_start(&drive_replay, &drive_sim, &drive_views)) {
        port_log("track_viewer: no replay recording\n");
    }
    drive_replay.seed = seed;
    if (replay_of != NULL) replay_begin();
}

/* The frame's words, the cars' palette file, the HUD and the dash, the smoke and the race palette. */
static void drive_start_hud(Track *t, const char *data_root, const char *stem)
{
    /* 0044cc74's words before any frame; race_run's 0044d2c4 (drive_frame_setup) sets the race's start on them */
    drive_frame = (FrameDraw){ 0 };
    if (drive_menus_on && drive_menus.options != NULL) track_viewer_options_from_settings(drive_menus.options);
    drive_frame.pending_segments = -1;
    drive_frame.mirror_count = DRAW_SETUP_MIRROR_COUNT;
    drive_cars.ended = 0;
    static const char *const CARPAL[] = { ".FSH", ".fsh", NULL };
    size_t carpal_size = 0;
    drive_cars.carpal = track_viewer_read_any(data_root, "CARFAMS", "CARPAL", CARPAL, &carpal_size);
    if (drive_cars.carpal != NULL && !shape_bank_valid(drive_cars.carpal, carpal_size)) {   /* port: refused as a missing one */
        port_log("track_viewer: CARPAL is not a shape bank the game can read\n");
        platform_free_file(drive_cars.carpal);
        drive_cars.carpal = NULL;
    }
    CarLoad *cars[RACE_CARS] = { 0 };
    for (int i = 0; i < RACE_CARS; i++) cars[i] = drive_cars.loaded[i] ? &drive_cars.load[i] : NULL;
    if (!drive_hud_read(&drive_hud, data_root)) port_log("track_viewer: no HUD\n");
    drive_hud.port_grab = drive_wide_map_grab;
    drive_hud.director = drive_replay.recording != NULL ? &drive_replay.dir : NULL;  /* the dash controls' words */
    drive_replay.hud = &drive_hud.hud;
    drive_replay.key_flags = drive_input.keys;  /* 0044f55c reads 004c693c */
    drive_replay.dash = &drive_hud.art;
    drive_replay.panel = &drive_hud.panel, drive_replay.replay_art = &drive_hud.replay;  /* 00471460 */
    /* 0041f9a0 from 004400f4, before 00455a5c builds the palette (0041f818 maps the dash onto it) */
    drive_hud.dash_paint = paint_dash;
    drive_hud_cockpit(&drive_hud, &drive_sim.race, data_root, stem);
    /* 00456a7c from 00455a5c (after the cars' load), its bank and 00456948 at 00447098's end */
    drive_smoke_setup(&drive_smoke, data_root, &drive_sim.race.trail);
    const DrivePaletteLate late = { &drive_smoke, drive_smoke_palette, drive_smoke_blend };
    if (!drive_palette_build(&drive_sim.race, &t->fam, cars, drive_cars.carpal, &drive_hud, &late, &t->tint, t->art.palette)) {
        port_log("track_viewer: the race palette was not built; the track's own is used\n");
        view_lamps_set_remapped(NULL);   /* port: no colours moved, none of the last race's stay */
    }
    else drive_light_lamps_night(&t->art);   /* port (night): the tunnel lamps' colours in entries of their own */
    if (getenv("TNFS_SCENERY_DUMP_NIGHT") != NULL) scenery_dump(t, getenv("TNFS_SCENERY_DUMP_NIGHT"));   /* port (dev): the boards as the night leaves them */
    if (drive_smoke.ready) ported_view_set_puffs(&drive_smoke.art, &drive_smoke.blend, drive_draw_rand, NULL, &drive_sim.race.trail);
}

static int start_drive(Track *t, const char *data_root, const char *name, int model, int racers, int race_type)
{
    /* 004fb7f4: 004275f8's time(0), the race's random seed (00428fe0); --drive alone keeps a fixed one */
    uint32_t seed = drive_menus_on ? (uint32_t)time(NULL) : DRIVE_SEED;
    const char *const seed_env = getenv("TNFS_DRIVE_SEED");   /* port (dev, env only): another fixed seed, so another draw of the traffic's models (Studio's Test in race looks for the one that has a car) */
    if (!drive_menus_on && seed_env != NULL && seed_env[0] != '\0') seed = (uint32_t)strtoul(seed_env, NULL, 0);
    uint32_t flags = drive_menus_on ? drive_menus.track_flags : 0;  /* 004fb7d8: 0042702c's copy of 0052b306 */
    const uint8_t *entries = NULL;   /* the host's setup's, 004fb7fa */
    if (drive_link_on && early.done) entries = early.entries, seed = early.seed, flags = early.flags;
    else if (drive_link_on) entries = link_entries(model, &seed, &flags);
    if (entries != NULL) memcpy(&model, entries + offsetof(RaceEntry, car), sizeof model);  /* slot 0's specs: the host's car's */
    CarSpecs specs;
    if (!load_specs(data_root, model, &specs)) return 0;
    int own = model;  /* the dash (0041f9a0) is this machine's car's: in a link race its slot's in the setup */
    if (entries != NULL) memcpy(&own, entries + sizeof(RaceEntry) * (size_t)drive_link.slot + offsetof(RaceEntry, car), sizeof own);
    char stem[16];
    const int dash = car_registry_dash_model(own);   /* port (dep59): an added car shows its dash_from's cockpit (car_registry.h)... */
    car_stem(dash >= 0 ? dash : CAR_HUD_STAND_IN, stem);   /* ...or, with none, a fixed one for the HUD alone, never shown (3b) */
    RaceField field;
    racers = drive_field_init(&field, name, racers, race_type, seed, flags);
    /* port (dev, env only): TNFS_RALLY=1 runs the headless --drive as the rally (the menus' variant), for the lunar gravity's trace and the rally gravel's captures */
    int arcade = drive_menus_on ? drive_menus.variant_r != 0 : getenv("TNFS_RALLY") != NULL;
    field.load = drive_load;
    field.slide = drive_menus_on ? drive_slide : NULL;  /* the front end's screen is up only with the menus */
    car_registry_race_set(0);
    if (!drive_field_entries(&field, data_root, model, racers, entries)) return 0;
    if (!drive_field_replay(&field, &arcade, data_root)) return 0;
    car_registry_race_set(car_registry_entries_added(field.entries, field.racers));   /* port (dep59): its records and replay go to files of their own */
    car_registry_race_player_set(own);
    drive_replay_set_cars(&field);
    drive_replay_set_track(track_registry_piece(track_traits_race_added(name)));   /* port (dep59 step 5, T5): an added track's replay names it */
    drive_snow = snow_race_wanted(replay_of != NULL, replay_of != NULL && replay_of->snow, port_snow_weather()) && track_snow_for(&t->tri, name, NULL);   /* port (snow_weather): a replay's own, else the host's or the setting's */
    ported_view_set_snow(drive_snow);
    drive_replay_set_snow(drive_snow);
    drive_replay_set_conditions(port_light_time(), port_weather(), t->reversed);   /* port (replay conditions): what the replay of this race is played with */
    port_log("%s: time %d, weather %d, reverse %d\n", replay_of != NULL ? (replay_of->conditions_known ? "replay conditions (recorded)" : "replay conditions (the original's)") : "race conditions", port_light_time(), port_weather(), t->reversed);
    drive_field_port(&field, name, arcade);
    drive_replay_set_mode(port_settings_profile(), field.port_rain_grip, race_reverse_rows());   /* port (replay mode): what its replay plays in */
    port_log("%s: %s, rain grip %d, reverse rows %d\n", replay_of != NULL ? "replay mode" : "race mode",
             port_profile_key((Profile)port_settings_profile()), field.port_rain_grip, race_reverse_rows());
    drive_replay_set_extras(drive_moon(), field.port_lunar_gravity, field.port_rally_gravel);   /* port (replay extras): what its replay plays with */
    port_log("%s: moon %d, gravity %d, gravel %d\n", replay_of == NULL ? "race extras" : replay_extras() != NULL ? "replay extras (recorded)" : "replay extras (now)",
             drive_moon(), field.port_lunar_gravity, field.port_rally_gravel);
    snow_grip_set(field.port_rally_gravel == RALLY_GRAVEL_SNOW);   /* port (snow_weather): this race's grip is the snow's: no time or record (records_glue_route) */
    field.port_open = drive_wet_open_make(&t->tri, name, t->reversed);   /* port (tunnel_dry): the rain's grip loss stops inside a closed zone, the weather's own */
    const int exe_laps = replay_of != NULL ? replay_of->laps : drive_menus_on && drive_menus.laps > 0 ? drive_menus.laps : 2;
    /* port (free laps, free_laps.h): `laps=N` is the race's lap count (not a link game's, nor a replay's: those carry their own);
     * a race whose laps are not the exe's for its track and difficulty is a free one, and guards what the lap count outgrows */
    const int wanted = replay_of == NULL && !drive_link_on ? port_laps() : 0;
    const int laps = wanted > 0 ? wanted : exe_laps;
    const int free_race = replay_of != NULL ? !free_laps_is_exe(laps) : wanted > 0 && wanted != exe_laps;
    rival_liveries(&field, drive_link_on ? drive_link.slot : 0, name, replay_of != NULL);
    field.port_reverse = t->reversed;   /* port: the grid is placed at the start, before the race knows its direction otherwise */
    race_sim_start_field(&drive_sim, track_cars_tri(t), name, &specs, &field, laps, arcade);
    drive_start_world(t, data_root, name, &field, laps, exe_laps, free_race);
    drive_start_race_words(name, laps);
    drive_sim.race.port_no_cockpit = dash < 0;   /* port (dep59 3b): the chase never takes view 0 for it */
    drive_start_input();
    drive_start_views(field.seed);
    drive_start_hud(t, data_root, stem);
    return 1;
}

static void free_drive(void)
{
    for (int i = 0; i < RACE_CARS; i++) {
        ported_view_set_car_slot(i, NULL, NULL);
        car_load_free(&drive_cars.load[i]);
        drive_cars.loaded[i] = 0;
        platform_free_file(drive_cars.file[i]);
        drive_cars.file[i] = NULL;
        shine_class_drop_slot(i);
    }
    drive_lamps_clear_all();   /* port (emissive lamps): their texels point into the files just freed */
    platform_free_file(drive_cars.carpal);
    drive_cars.carpal = NULL;
    drive_hud.director = NULL;
    drive_replay_end(&drive_replay);
    drive_hud_end(&drive_hud, &drive_sim.race);
    drive_hud_free(&drive_hud);
    ported_view_set_puffs(NULL, NULL, NULL, NULL, NULL);
    drive_smoke_free(&drive_smoke);
}

/* The race's end (once): 004275f8 runs 0045af80 after race_run however it
 * stopped, a game given up from the pause menu too; the results printed. */
/* 004275f8's option bytes and the words they come from and go back to, a short each from 00524e71 */
enum { OPT_WINDOW, OPT_IMAGE, OPT_VIEW, OPT_CARS, OPT_HORIZON, OPTS };
enum { GAME_KEPT_OPTIONS = 0x520 };  /* 0052b264 less the game state 0052ad44 */

void track_viewer_options_from_settings(const uint8_t *options)
{
    drive_sim.race.window_size = options[2 * OPT_WINDOW];
    drive_keys.state.screen_kind = options[2 * OPT_IMAGE];
    drive_keys.state.detail = options[2 * OPT_VIEW];
    drive_frame.alternate = options[2 * OPT_CARS];
    drive_keys.state.w4fb786 = options[2 * OPT_HORIZON];
}

/* After the race, and when its menu opens: 004054cc's size, 004fb789, 785, 787 and 786 as shorts */
void track_viewer_options_to_settings(uint8_t *options)
{
    const uint8_t bytes[OPTS] = { (uint8_t)drive_sim.race.window_size, drive_keys.state.screen_kind,
                                  drive_keys.state.detail, drive_frame.alternate, drive_keys.state.w4fb786 };
    for (int k = 0; k < OPTS; k++) options[2 * k] = bytes[k], options[2 * k + 1] = 0;
}

/* port: the Graphics screen's settings the race takes when the pause menu's Graphics closes (drive_menu.c). Perspective
 * correction, texture filter and fog, the field, and the refresh rate are read here, and the view distance's segments
 * are asked for through the pause's pending detail, which the same frame takes (drive_run.c). Scaling, the format,
 * full screen and Ultra wait for the next race. `options` are the race's option bytes, as the menu writes them. */
void track_viewer_graphics_close(const uint8_t *options)
{
    const PortSettings ps = port_settings_load();
    drive_wide.fov_adjust = ps.fov_adjust;
    const int weather = port_weather();   /* port: weather=fog needs the per-pixel fog of Modern 3D, so it turns Modern 3D on */
    ported_view_set_modern(env_switch("TNFS_MODERN_3D", ps.perspective) || weather == WEATHER_FOG);
    ported_view_set_weather(weather);
    ported_view_set_look(env_switch("TNFS_TEXTURE_FILTER", ps.texture_filter), env_switch("TNFS_FOG", ps.fog));
    const char *hz = getenv("TNFS_REFRESH_HZ");  /* as the race's start reads it */
    drive_run_refresh_set(hz != NULL && atoi(hz) >= 30 && atoi(hz) <= 240 ? atoi(hz) : ps.refresh_hz);
    drive_keys.state.detail = options[2 * OPT_VIEW];
    /* the menu's Ultra is its View at Far with port.cfg's view_ultra on: the race takes it at once */
    drive_keys.state.ultra = view_ultra_on(&ps) && drive_keys.state.detail == 0;
    const int32_t segments = drive_keys.state.ultra ? DRAW_SEGMENTS_ULTRA : race_draw_detail_segments(drive_keys.state.detail);
    if (segments != -1) race_detail_request(segments, &drive_keys.detail_pending);
}

void drive_end(void)
{
    if (drive_cars.ended) return;
    race_sim_end(&drive_sim);
    drive_cars.ended = 1;
    const RaceState *race = &drive_sim.race;
    if (race->port_last_camera != 0 && race->port_start_camera > 0) {   /* port (last_camera): the camera in use is kept for the next race */
        PortSettings cam = port_settings_load();
        if (cam.camera_kind != race->port_start_camera - 1) {
            cam.camera_kind = race->port_start_camera - 1;
            if (!port_settings_save(&cam)) port_log("last camera: port.cfg could not be saved\n");
        }
    }
    drive_results = (TrackViewerResults){ 1, (int16_t)race->end_request, race->results_player_rank, race->results_rival_rank,
                                    race->results_rival, race->results_rival_name, { 0 }, race->results_player_place,
                                    race->results_shown_place, race->racers, race->player, race->end_state };
    memcpy(drive_results.dropped, race->unknown_4f82a0, sizeof drive_results.dropped);
    /* port (usage statistics v2): the conditions while they are still the race's */
    drive_told.laps = race->laps, drive_told.difficulty = race->port_difficulty.rivals;
    drive_told.weather = port_weather(), drive_told.snow = drive_snow && drive_told.weather >= WEATHER_RAIN;
    drive_told.light = port_light_effects() ? port_light_time() : LIGHT_TIME_DAY;
    drive_told.reverse = reverse_track_running(), drive_told.hz = platform_refresh_hz();
    {   /* how far the player's car got: what a race that was left early had reached (race_end's "progress") */
        const Car *const car = race->cars[race->player & (RACE_PLAYERS - 1)];
        if (car != NULL) {
            drive_told.has_progress = 1;
            drive_told.progress = drive_told_progress(car->lap, car->node, race->loop_nodes, ai_grid_moved(race), race->laps, race->end_request == 1);
        }
    }
    drive_count_end(&drive_count, &drive_told);
    if (drive_menus_on && drive_menus.game_state != NULL)
        memcpy(drive_menus.game_state, race->game_state, sizeof race->game_state);
    if (drive_menus_on && drive_menus.options != NULL) track_viewer_options_to_settings(drive_menus.options);
    /* 004275f8 hands them back at 0052b264.., the kept copy of the settings in the game state (+0x4a8, their +0x78),
     * which the menus' race puts back over the image (00427ae0) */
    if (drive_menus_on && drive_menus.game_state != NULL) track_viewer_options_to_settings(drive_menus.game_state + GAME_KEPT_OPTIONS);
    port_out("race over (%d):", drive_sim.race.end_request);
    for (int i = 0, place = 0; i < drive_sim.count; i++) {  /* the racers only, not the traffic or police */
        const int slot = drive_sim.race.results_order[i];
        if (slot >= drive_sim.race.racers) continue;
        const Car *c = slot >= 0 ? drive_sim.race.cars[slot] : NULL;
        port_out(" %d.%s", ++place, c == NULL ? "?" : slot == 0 ? "Player"
                 : car_registry_is_added(c->model) ? car_registry_stem(c->model) : car_model_names[c->model & 7]);   /* port (dep59): an added rival's stem */
    }
    port_out("\n");
    /* port, for the checks: each racer's model and finish (the tick - 300, 0 still racing; 00440c30) */
    port_out("finish:");
    for (int slot = 0; slot < drive_sim.race.racers && slot < RACE_PLAYERS; slot++) {
        const Car *c = drive_sim.race.cars[slot];
        port_out(" %d=%s:%d", slot, c != NULL && car_registry_stem(c->model) != NULL ? car_registry_stem(c->model) : "?",
               drive_sim.race.players[slot].finish);
    }
    port_out("\n");
    port_log("mark:race_over\n");   /* port: the test harness waits for it (after the standings above) */
}

/* port (online): a link game takes the exchange first, then the track the host's rules describe; else no rules. */
static void drive_early_link(int model)
{
    if (!drive_link_on) session_rules_set(NULL);
    else if (replay_file == NULL && model >= 0 && model < CAR_MODELS) {   /* port (online): the exchange first, then the track the host's rules describe */
        early.seed = drive_menus_on ? (uint32_t)time(NULL) : DRIVE_SEED, early.flags = drive_menus_on ? drive_menus.track_flags : 0;
        early.entries = link_entries(model, &early.seed, &early.flags), early.done = 1;
        const SessionRules *rules = session_rules_active();
        if (rules != NULL && drive_menus_on) drive_menus.time_of_day = rules->time_of_day;
        if (rules != NULL && drive_menus_on && rules->variants)   /* port (dep56): the host's mirror and rally (an older host's: the guest's own) */
            drive_menus.variant_m = rules->mirror, drive_menus.variant_r = rules->rally;
    }
}

static int drive_moon_look;   /* port (dep59 Lunar, 0.15.1): the race on the moon's look, for the pause menu's map */
int drive_moon_race(void) { return drive_moon_look; }

/* The track's art inputs (variant, time of day, direction) from the replay, the menus or the files on disk. */
static void drive_look_fill(TrackFamInputs *look, const char *data_root, const char *name)
{
    look->port_lunar = drive_moon();   /* port: the moon's textures for the rally on Rusty Springs (a replay's own) */
    look->port_reverse = replay_file == NULL ? (drive_link_on ? session_rules_active() != NULL && session_rules_active()->reverse : reverse_track_wanted()) : replay_of != NULL && replay_of->conditions.reverse;   /* port: the circuit backwards (a replay's: the way it was recorded; a link game's is the host's) */
    look->port_portal_faces = port_portal_both(look->port_reverse != 0 || (port_extras_load().follow_camera && port_host_allows_radar_and_camera()));   /* port (portal_both): the portal on both mouths where the track is seen from the other way */
    if (replay_file != NULL) {
        const int32_t track = le32_at(replay_file + 6);
        look->variant_m = le32_at(replay_file + 0x31c), look->variant_r = le32_at(replay_file + 0x320), look->track = track;
        /* port: the replay's art as its race had it: both variants together, and the time of day with a variant
         * (the mode's file's variant_time), each where the exe takes the mirror's art and midday */
        look->port_both_variants = look->variant_m != 0 && look->variant_r != 0;
        const int32_t time = track >= 0 && track < 9 ? le32_at(replay_file + 0x324 + 4 * track) : 1;  /* port guard */
        drive_time_of_day = time;
        look->time_of_day = track_fam_time_of(track, look->variant_m, look->variant_r, port_extras_load().variant_time,
                                             time);
    } else if (drive_menus_on) {
        look->variant_m = drive_menus.variant_m, look->variant_r = drive_menus.variant_r;
        /* port: the menus' own pair is the combined state when both are on — the race reads the rally's FAM, the
         * mirror keeping the geometry (variant_rule.h's rule). Asking the mode's file instead would miss a race the
         * frontend reached with both on but no the mode's file on disk, which is every --drive NAME mr run.
         * A replay takes the same rule on its own pair (above). */
        look->port_both_variants = drive_menus.variant_m != 0 && drive_menus.variant_r != 0;
        /* port: the mode's file's variant_time keeps the time of day with a variant (fam_mirror.h makes its art) */
        look->time_of_day = track_fam_time_of(drive_menus.track, drive_menus.variant_m, drive_menus.variant_r,
                                             port_extras_load().variant_time, drive_menus.time_of_day);
        drive_time_of_day = drive_menus.time_of_day;
    } else if (track_viewer_fam_missing(data_root, name, look) || getenv("TNFS_MIDDAY") != NULL) {
        look->time_of_day = 1;   /* port (dev, env only): TNFS_MIDDAY=1 takes the midday art as the menus' race does under the light effects */
    }
    look->port_snow = snow_race_wanted(replay_of != NULL, replay_of != NULL && replay_of->snow, port_snow_weather());   /* port (snow_weather) */
    if (replay_file == NULL && !drive_menus_on && getenv("TNFS_RALLY_ART") != NULL) {   /* port (dev, env only): the headless --drive with the rally's art, as the menus' rally has it (with TNFS_RALLY for the rally's physics) */
        look->variant_r = 1;
        look->time_of_day = track_fam_time_of(look->track, 0, 1, port_extras_load().variant_time, 1);
    }
}

int track_viewer_drive(const char *data_root, const char *name, int model, int racers, int race_type, uint32_t ticks,
                       const char *screenshot)
{
    drive_setup_begin();
    car_pieces_follow();   /* port (dep59): the added cars of the mods in effect, before the car is checked or anything of the race reads them; never during one */
    drive_time_of_day = 1;
    early.done = 0;
    drive_early_link(model);
    static Track t;
    /* 004278c0: 004fa0ec 1 with a variant, else the track's time of day (004fbae0[004fb7c2]): a replay's from its
     * setup (004fbad8 +0x31c, 004fbadc +0x320, 004fbae0 +0x324, 004fb7c2 +6), the menus'; else 0 and no variant */
    TrackFamInputs look = { .time_of_day = 0, .variant_m = 0, .variant_r = 0, .track = race_sim_track_index(name),
                            .stem = NULL, .dir = NULL, .dir_midday = NULL, .port_both_variants = 0 };
    drive_look_fill(&look, data_root, name);
    /* port (dep59 Lunar): the moon's race is by day and clear, whatever port.cfg or the host says (a replay keeps its own record) */
    drive_moon_look = lunar_springs_active(look.track, look.variant_r, look.port_lunar);
    const int moon_forced = replay_of == NULL && drive_moon_look;
    if (moon_forced) port_conditions_force(1, LIGHT_TIME_DAY, WEATHER_CLEAR);
    const int records_outer = race_records_tracks_race() != NULL;   /* the menus' race for an added track holds its id past the drive (T7g) */
    {   /* port (dep59 step 5, T5): the moon's race and an added track's keep their records by the track's id (race_records_tracks.h) */
        const TrackPiece *const piece = track_registry_piece(track_traits_race_added(name));
        race_records_tracks_race_set(moon_forced ? stock_track_id(STOCK_TRACK_LUNAR) : piece != NULL ? piece->id : NULL);
    }
    drive_setup_phase("look and records");
    int ok = ((model >= 0 && model < CAR_MODELS) || car_registry_is_added(model)) && racers >= 1 && racers <= RACE_PLAYERS && race_type <= 3 &&
             track_viewer_load(&t, data_root, name, &look);
    drive_setup_phase("track data, textures and scenery");
    ok = ok && start_drive(&t, data_root, name, model, racers, race_type);
    drive_setup_phase("cars and sim start");
    uint8_t *pixels = ok ? malloc(SCREEN_W * SCREEN_H) : NULL;
    ok = ok && pixels != NULL;
    if (ok && live_run_name() != NULL)   /* port (live view) */
        ok = (race_sim_begin(&drive_sim), live_run(&t, pixels));
    else if (ok && screenshot != NULL && getenv("TNFS_RUN") != NULL)
        ok = drive_run_screenshot(&t, pixels, ticks, screenshot);
    else if (ok && screenshot != NULL)
        ok = (race_sim_begin(&drive_sim), drive_screenshot(&t, pixels, ticks, screenshot));
    else if (ok)
        ok = drive_window(&t, pixels);
    free(pixels);
    free_drive();
    track_viewer_free(&t);
    if (moon_forced) port_conditions_force(0, 0, 0);
    if (!records_outer && !lunar_records_outlive_drive(moon_forced, drive_menus_on)) race_records_tracks_race_set(NULL);
    if (drive_link_on) drive_link.racing(NULL, NULL, NULL);
    drive_menus_on = 0, drive_link_on = 0;
    session_rules_set(NULL);
    drive_input.link = NULL, drive_input.stand_in_block = drive_input.own_stand_ins;
    return ok;
}

/* port (dep59 1b): a Replay.rpx's race: its setup with today's number of each added car its last block names; 0 with the reason
 * logged (a mod it needs not loaded, or changed since) */
static int added_race(const uint8_t *file, size_t size, ReplayRace *race)
{
    char id[REPLAY_CARS_ID];
    car_pieces_follow();   /* the added cars of the mods in effect now */
    track_pieces_follow();   /* port (dep59 step 5, T5): and their added tracks */
    switch (race_replay_file_cars(file, size, race, id)) {
    case REPLAY_CARS_OK:
        if (size > (size_t)REPLAY_CARS_AT + REPLAY_CARS_BLOCK && !race->looks_known)
            port_log("replay: its cars' looks do not read: each as picked now\n");
        return 1;
    case REPLAY_CARS_MISSING: port_fatal("replay: needs the mod %s\n", id); port_log_fatal_went_on(); return 0;
    case REPLAY_CARS_CHANGED:
        port_fatal("replay: the mod %s has changed since this replay was made, or the game's rules for added %s have\n", id,
                   race_replay_file_track_changed(file, size) ? "tracks" : "cars");
        port_log_fatal_went_on();
        return 0;
    case REPLAY_CARS_BAD: break;
    }
    port_log("track_viewer: not a replay\n");
    return 0;
}

static int play_replay(const char *data_root, const uint8_t *file, size_t size, int request, int added)
{
    static ReplayRace race;
    const int known = file != NULL && (added ? added_race(file, size, &race)
                                             : size >= REPLAY_FILE_SIZE && race_replay_image_race(file, &race));
    if (!known) {
        if (!added) port_log("track_viewer: not a replay\n");
        drive_menus_on = 0;
        return 0;
    }
    race.snow_known = race_replay_snow_get(file, size, &race.snow);   /* port (snow_weather): whether it ran on snow; a CD's or older file: no */
    race.paint_known = race_replay_paint_get(file, size, race.paint);   /* port (replay colours): the paints the race wore; a CD's or older file has none */
    race.conditions_known = race_replay_conditions_get(file, size, &race.conditions);   /* port (replay conditions): a CD's or older file plays as the original: day, clear, forward */
    port_conditions_force(1, race.conditions.light_time, race.conditions.weather);
    reverse_track_force(1, race.conditions.reverse);
    replay_of = &race, replay_file = file, replay_file_size = size, replay_request = request;
    const TrackPiece *const piece = race.added_track != 0 ? track_registry_piece(race.added_track) : NULL;
    if (piece != NULL) {   /* port (dep59 step 5, T5): the stem races as the added track its block names, with its traits */
        const TrackPieceFields fields = track_piece_fields(&piece->spec);
        track_traits_race_set(race.stem, race.added_track, &fields);
    }
    replay_mode_begin(&race.conditions, race.snow, drive_menus_on);   /* port (replay mode): in the mode it was recorded in */
    const int ok = track_viewer_drive(data_root, race.stem, race.field.entries[0].car, race.field.racers, -1, 0, NULL);
    replay_mode_end();
    if (piece != NULL) track_traits_race_set(NULL, 0, NULL);
    replay_of = NULL, replay_file = NULL;
    port_conditions_force(0, 0, 0);
    reverse_track_force(0, 0);
    return ok;
}

int track_viewer_drive_replay_data(const char *data_root, const uint8_t *file, size_t size, int request)
{
    return play_replay(data_root, file, size, request, 0);
}

int track_viewer_drive_replay_added_data(const char *data_root, const uint8_t *file, size_t size, int request)
{
    return play_replay(data_root, file, size, request, 1);
}

int track_viewer_last_replay_added(void) { return drive_replay_kept_added(); }

/* port (dep59 1b): a path ending in .rpx (any case) is a race with an added car's */
static int is_rpx(const char *path)
{
    const size_t n = strlen(path);
    return n >= 4 && path[n - 4] == '.' && tolower((unsigned char)path[n - 3]) == 'r' && tolower((unsigned char)path[n - 2]) == 'p' &&
           tolower((unsigned char)path[n - 1]) == 'x';
}

int track_viewer_drive_replay(const char *data_root, const char *path)
{
    enum { FROM_START = 4 };
    /* port, for the checks: TNFS_REPLAY_REQUEST=5 / 8 plays it as the menus' director (8 the intro's) does */
    const char *asked = getenv("TNFS_REPLAY_REQUEST");
    const int request = asked != NULL && (atoi(asked) == 5 || atoi(asked) == 8) ? atoi(asked) : FROM_START;
    size_t size = 0;
    uint8_t *file = platform_read_file(path, &size);
    const int ok = play_replay(data_root, file, size, request, is_rpx(path));
    platform_free_file(file);
    return ok;
}

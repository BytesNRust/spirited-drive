/* `tnfs --drive`'s race field: the racers' entries and specs, the replay's own field and the port words the field takes (split out of
 * track_viewer.c, which starts the race; track_viewer_internal.h is what they share). */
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
#include "viewer/track_viewer_internal.h"

static CarSpecs human_specs[RACE_PLAYERS];  /* a link race's other humans' */

/* The race field for a race: its racers, type and counts, seed, flags and mirroring; the racer count the field settles on. */
int drive_field_init(RaceField *field, const char *name, int racers, int race_type, uint32_t seed, uint32_t flags)
{
    memset(field, 0, sizeof *field);
    field->racers = racers;
    field->race_type = racers > 1 ? SINGLE_RACE : 0;
    if (race_type >= 0) {
        field->race_type = race_type;
        const TrackTraits traits = track_traits_of_stem(name);
        int traffic = traits.traffic, police = traits.police;
        race_field_circuit(traits.kind == TRACK_KIND_CIRCUIT, port_settings_profile() == PROFILE_RESTOMOD, drive_link_on, &traffic, &police);
        race_field_counts(field, traffic, police, flags, drive_link_on);  /* 0052b312: no police in a link game */
        const PortExtras settings = race_extras();   /* port: the player's traffic and police */
        field->port_field_eased = race_field_settings(field, settings.traffic_amount, settings.no_police, drive_link_on);
        field->port_field_eased |= race_field_pursuit(field, settings.pursuit, drive_link_on);
        const SessionRules *host = drive_link_on ? session_rules_active() : NULL;   /* port (online): the host's switch, never a guest's own */
        const int grid_on = drive_link_on ? host != NULL && host->single_race_traffic : settings.single_race_traffic;
        field->port_field_eased |= race_field_grid(field, track_traits_of_stem(name).traffic, track_traits_of_stem(name).police, flags, grid_on, drive_link_on ? drive_link.humans : 0);
        field->port_field_eased |= race_field_ring(field, traits.kind == TRACK_KIND_CIRCUIT);
        racers = field->racers;
    }
    field->seed = seed;
    field->track_flags = flags;
    field->mirrored = drive_menus_on ? drive_menus.variant_m != 0 : getenv("TNFS_MIRROR") != NULL;  /* 004fbad8 / 004fbadc: the cheats' and track select's */
    return racers;
}

/* The field's entries: the racers' names and cars, the menus' and the opponent's picks, the link machines' entries and specs; 0 if a human's specs do not load. */
int drive_field_entries(RaceField *field, const char *data_root, int model, int racers, const uint8_t *entries)
{
    drive_cars.data_root = data_root;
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
int drive_field_replay(RaceField *field, int *arcade, const char *data_root)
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
int drive_race_rain_grip(void)
{
    const int own = replay_of != NULL ? race_replay_play_rain_grip(&replay_of->conditions) : -1;
    return own >= 0 ? own : port_rain_grip_active();
}
int drive_race_reverse_rows(void)
{
    const int own = replay_of != NULL ? race_replay_play_reverse_rows(&replay_of->conditions) : -1;
    return own >= 0 ? own : port_reverse_rows();
}

/* The field's port words: the moon's gravity, the rain's grip, the difficulty, the gravel and the pad's, chase's settings. */
void drive_field_port(RaceField *field, const char *name, int arcade)
{
    field->port_lunar_gravity = drive_lunar_gravity_race(name, arcade);
    field->port_rain_grip = drive_race_rain_grip();
    /* port (rival grip): Restomod's (a link race's mode is the host's); a replay's own */
    field->port_rival_grip = replay_of != NULL ? race_replay_play_rival_grip(&replay_of->conditions) : port_settings_profile() == PROFILE_RESTOMOD;
    /* port (difficulty.h): the mode's file's level; Original in a link race, a replay's own (the CD's demos: Original) */
    field->port_difficulty = drive_link_on && session_rules_active() != NULL ? difficulty_from_extras(race_extras().difficulty)   /* port (online): the host's */
        : difficulty_resolve(port_extras_load().difficulty, replay_of != NULL ? &replay_of->field.port_difficulty : NULL, drive_link_on);
    {   /* port: the mode's file's rally_gravel (rally_gravel.h) */
        const PortExtras gravel = race_extras();
        const ReplayConditions *x = drive_replay_extras();   /* port (replay extras): a replay's own */
        field->port_rally_gravel = x != NULL ? x->gravel : rally_gravel_kind(track_traits_of_stem(name).rally_dust, arcade, gravel.lunar_springs, gravel.rally_gravel, drive_snow);
        field->port_rally_road = arcade != 0;
        field->port_analog_pad = port_analog_pad();
        field->port_rally_shoulder_sound = port_rally_gravel_shoulder();
        field->port_chase_height = 1;   /* the follow camera's chase eye (they act only with port_follow_camera; 0 is kept for test_chase_steady's comparison) */
        field->port_chase_steady = 1;
    }
}

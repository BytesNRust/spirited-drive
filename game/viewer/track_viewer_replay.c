/* A replay played back (track_viewer.h): from a Replay file's bytes or path, through track_viewer_drive. */
#include "viewer/track_viewer_internal.h"
#include "game/race/race_replay_police.h"
#include "game/sys/reverse_track.h"
#include "game/sys/track_pieces.h"
#include "game/sys/port_log.h"
#include "game/viewer/replay_mode.h"
#include "viewer/track_viewer.h"
#include "game/race/track_traits.h"
#include "game/sys/car_pieces.h"
#include "game/sys/port_settings.h"
#include "game/sys/track_registry.h"
#include "viewer/drive_replay.h"
#include "game/race/race_replay_image.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
    race_replay_police_get(file, size, race.police);   /* port (police_car): the police cars' looks; a CD's or older file: the originals */
    race.conditions_known = race_replay_conditions_get(file, size, &race.conditions);   /* port (replay conditions): a CD's or older file plays as the original: day, clear, forward */
    port_conditions_force(1, race.conditions.light_time, race.conditions.weather);
    reverse_track_force(1, race.conditions.reverse);
    replay_of = &race, drive_replay_file = file, drive_replay_file_size = size, drive_replay_request = request;
    const TrackPiece *const piece = race.added_track != 0 ? track_registry_piece(race.added_track) : NULL;
    if (piece != NULL) {   /* port (dep59 step 5, T5): the stem races as the added track its block names, with its traits */
        const TrackPieceFields fields = track_piece_fields(&piece->spec);
        track_traits_race_set(race.stem, race.added_track, &fields);
    }
    replay_mode_begin(&race.conditions, race.snow, drive_menus_on);   /* port (replay mode): in the mode it was recorded in */
    const int ok = track_viewer_drive(data_root, race.stem, race.field.entries[0].car, race.field.racers, -1, 0, NULL);
    replay_mode_end();
    if (piece != NULL) track_traits_race_set(NULL, 0, NULL);
    replay_of = NULL, drive_replay_file = NULL;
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

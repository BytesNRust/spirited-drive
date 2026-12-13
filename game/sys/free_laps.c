#include "game/sys/free_laps.h"

#include "game/sys/port_settings.h"
#include "game/sys/track_registry.h"

#include <stdlib.h>

static int running;

int free_laps_is_exe(int laps)
{
    return laps == 2 || laps == 4 || laps == 6 || laps == 8 || laps == 12 || laps == 16;
}

enum { FIRST_CIRCUIT = 3, FIRST_SHORT = 4, LAST_SHORT = 7, LAST_TRACK = 8 };

int free_laps_exe_laps(int track, int choice)
{
    static const int SHORT_TRACKS[3] = { 2, 6, 12 }, LONG_TRACKS[3] = { 4, 8, 16 };
    if (choice < 0 || choice > 2) return 0;
    const TrackPiece *added = track_registry_piece(track);   /* an added circuit's set is its card's */
    if (added != NULL && added->spec.kind == TRACK_KIND_CIRCUIT) return (added->spec.laps == TRACK_LAPS_SHORT ? SHORT_TRACKS : LONG_TRACKS)[choice];
    if (track < FIRST_CIRCUIT || track > LAST_TRACK) return 0;
    return (track >= FIRST_SHORT && track <= LAST_SHORT ? SHORT_TRACKS : LONG_TRACKS)[choice];
}

int free_laps_choice(int track, int laps)
{
    for (int choice = 0; choice < 3; choice++)
        if (free_laps_exe_laps(track, choice) == laps) return choice;
    return -1;
}

int port_laps(void)
{
    const char *v = getenv("TNFS_LAPS");
    char *end;
    if (v != NULL && v[0] != '\0') {
        const long n = strtol(v, &end, 10);
        if (*end == '\0' && n >= 0 && n <= FREE_LAPS_MAX) return (int)n;
    }
    return port_settings_load().laps;
}

void free_laps_set(int laps) { running = laps > 0 && laps <= FREE_LAPS_MAX ? laps : 0; }
int free_laps_count(void) { return running; }
int free_laps_or(int exe_laps) { return running != 0 ? running : exe_laps; }

int32_t free_laps_distance(int exe_laps, int32_t lap)
{
    return lap > 0 ? (int32_t)((uint32_t)free_laps_or(exe_laps) * (uint32_t)lap) : 0;
}

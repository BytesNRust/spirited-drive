/* port (dep59 step 3): what the replay list says of a Replay.rpx (replay_label.h) */
#include "game/frontend/replay_label.h"
#include "game/sys/port_profile.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

void replay_label(const char *name, ReplayCars status, const char *id, char *out, size_t cap)
{
    if (cap == 0) return;
    const char *const dot = strchr(name, '.');
    const int n = (int)(dot != NULL ? (size_t)(dot - name) : strlen(name));
    switch (status) {
    case REPLAY_CARS_OK: snprintf(out, cap, "%.*s", n, name); break;
    case REPLAY_CARS_MISSING: snprintf(out, cap, "%.*s - needs %s", n, name, id); break;
    case REPLAY_CARS_CHANGED: snprintf(out, cap, "%.*s - %s changed", n, name, id); break;
    case REPLAY_CARS_BAD: snprintf(out, cap, "%.*s - not a replay", n, name); break;
    }
}

int replay_label_plays(ReplayCars status) { return status == REPLAY_CARS_OK; }

int replay_label_added(const char *name)
{
    const size_t n = strlen(name);
    return n > 4 && strcasecmp(name + n - 4, ".RPX") == 0;
}

int replay_label_other_mode(const uint8_t *file, size_t size, int current)
{
    if (file == NULL) return -1;
    ReplayConditions c;
    int snow = 0;
    race_replay_conditions_get(file, size, &c);   /* none: all zero, the mode in use */
    race_replay_snow_get(file, size, &snow);
    const int mode = race_replay_play_mode(&c, snow, current);
    return mode != current ? mode : -1;
}

void replay_label_mode(char *text, size_t cap, int mode)
{
    const size_t n = strlen(text);
    static const char *const SHORT[PROFILE_COUNT] = { "Stock", "Restored", "Restomod" };   /* without the titles' years: the list is narrow */
    if (mode >= 0 && mode < PROFILE_COUNT && n < cap) snprintf(text + n, cap - n, " - %s", SHORT[mode]);
}

/* The car's own sounds (pieces 2 and 3): a WAV the person chose is checked as the game checks it (engine_wav.h) and copied into the car's folder as engine.wav (under
 * load), engine_off.wav (off the throttle) or shift.wav (the gear change), at once: they are files of the car, not lines of its card, so there is nothing to Save. */
#include "app.h"
#include "formats/car_piece.h"
#include "formats/engine_wav.h"
#include "studio/fsio.h"
#include "library.h"
#include "trash.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *const NAMES[APP_SOUNDS] = { CAR_PIECE_ENGINE_WAV, CAR_PIECE_ENGINE_OFF_WAV, CAR_PIECE_SHIFT_WAV };

void app_engine_path(const App *a, int which, char *out, size_t cap)
{
    snprintf(out, cap, "%s/%s", a->car.root, NAMES[which]);
}

/* what the car's folder holds, looked at once a second at most (no file work per frame at rest), and again after Choose and Remove */
static char seen_root[APP_PATH];
static int seen[APP_SOUNDS];
static Uint64 seen_at;   /* 0: look again */

int app_engine_has(const App *a, int which)
{
    const Uint64 now = SDL_GetTicks() + 1;
    if (seen_at == 0 || now - seen_at >= 1000 || strcmp(seen_root, a->car.root) != 0) {
        char path[APP_PATH + 32];
        for (int k = 0; k < APP_SOUNDS; k++) {
            app_engine_path(a, k, path, sizeof path);
            seen[k] = access(path, F_OK) == 0;
        }
        snprintf(seen_root, sizeof seen_root, "%s", a->car.root);
        seen_at = now;
    }
    return seen[which];
}

int app_act_picks_sound(AppAction kind)
{
    return kind >= APP_ACT_ENGINE_PICK && kind <= APP_ACT_SHIFT_PICK;
}

/* The file at `path`, about to be replaced or removed, is kept: in the trash, or where there is none for it as <name>.old beside it. NULL when
 * it could not be kept (it is left where it is); "" when there was none. */
static const char *keep(const char *path)
{
    char why[200], old[APP_PATH + 40];
    if (access(path, F_OK) != 0) return "";
    if (trash_move(path, why, sizeof why)) return "the one before is in the trash";
    snprintf(old, sizeof old, "%s.old", path);
    (void)remove(old);
    return rename(path, old) == 0 ? "the one before is kept beside it, as .old" : NULL;
}

/* the file at `path` already holds these bytes */
static int same_file(const char *path, const uint8_t *data, size_t size)
{
    ExchangeError err = { 0 };
    size_t had = 0;
    uint8_t *old = fsio_read_file(path, &had, &err);
    const int same = old != NULL && had == size && memcmp(old, data, size) == 0;
    free(old);
    return same;
}

int app_engine_add(App *a, const char *source, int which)
{
    const char *name = NAMES[which];
    if (a->kind != APP_KIND_CAR || a->car.masks_only) return snprintf(a->status, sizeof a->status, "a sound of its own needs a car with a card"), 0;
    if (which == APP_SOUND_ENGINE_OFF && !app_engine_has(a, APP_SOUND_ENGINE))
        return snprintf(a->status, sizeof a->status, "%s needs engine.wav: choose the sound under load first", name), 0;
    ExchangeError err = { 0 };
    size_t size = 0;
    uint8_t *data = fsio_read_file(source, &size, &err), *pcm = NULL;
    if (data == NULL) return snprintf(a->status, sizeof a->status, "%s", err.message), 0;
    WavInfo info;
    const char *why = engine_wav_read(data, size, &info, &pcm);
    free(pcm);
    char path[APP_PATH + 32];
    app_engine_path(a, which, path, sizeof path);
    const char *kept = why != NULL || same_file(path, data, size) ? "" : keep(path);
    const int ok = why == NULL && kept != NULL && fsio_write_atomic(path, data, size, &err);
    free(data);
    seen_at = 0;
    if (why != NULL) return snprintf(a->status, sizeof a->status, "%s: %s", name, why), 0;
    if (kept == NULL) return snprintf(a->status, sizeof a->status, "%s: the one the car has could not be kept, so it stays", name), 0;
    if (!ok) return snprintf(a->status, sizeof a->status, "%s: %s", name, err.message), 0;
    snprintf(a->status, sizeof a->status, "added %s to the car's folder%s%s", name, kept[0] != '\0' ? "; " : "", kept);
    library_changed();
    return 1;
}

void app_engine_remove(App *a, int which)
{
    static const char *const WHAT[APP_SOUNDS] = { "engine sound", "off-throttle sound", "gear change sound" };
    char path[APP_PATH + 32];
    app_engine_path(a, which, path, sizeof path);
    const char *kept = keep(path);
    if (kept != NULL && which == APP_SOUND_ENGINE) {   /* engine_off.wav alone is refused */
        app_engine_path(a, APP_SOUND_ENGINE_OFF, path, sizeof path);
        if (keep(path) == NULL) kept = NULL;
    }
    seen_at = 0;
    library_changed();
    if (kept == NULL) snprintf(a->status, sizeof a->status, "the car's own %s could not be moved aside, so it stays", WHAT[which]);
    else snprintf(a->status, sizeof a->status, "removed the car's own %s%s%s", WHAT[which], kept[0] != '\0' ? "; " : "", kept);
}

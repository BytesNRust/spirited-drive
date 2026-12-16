/* The car's own sounds (pieces 2 and 3): a WAV the person chose is checked as the game checks it (engine_wav.h) and copied into the car's folder as engine.wav (under
 * load), engine_off.wav (off the throttle) or shift.wav (the gear change), at once: they are files of the car, not lines of its card, so there is nothing to Save. */
#include "app.h"
#include "formats/car_piece.h"
#include "formats/engine_wav.h"
#include "studio/fsio.h"
#include "library.h"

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
    const int ok = why == NULL && fsio_write_atomic(path, data, size, &err);
    free(data);
    seen_at = 0;
    if (why != NULL) return snprintf(a->status, sizeof a->status, "%s: %s", name, why), 0;
    if (!ok) return snprintf(a->status, sizeof a->status, "%s: %s", name, err.message), 0;
    snprintf(a->status, sizeof a->status, "added %s to the car's folder", name);
    library_changed();
    return 1;
}

void app_engine_remove(App *a, int which)
{
    static const char *const WHAT[APP_SOUNDS] = { "engine sound", "off-throttle sound", "gear change sound" };
    char path[APP_PATH + 32];
    app_engine_path(a, which, path, sizeof path);
    (void)remove(path);
    if (which == APP_SOUND_ENGINE) {   /* engine_off.wav alone is refused */
        app_engine_path(a, APP_SOUND_ENGINE_OFF, path, sizeof path);
        (void)remove(path);
    }
    seen_at = 0;
    library_changed();
    snprintf(a->status, sizeof a->status, "removed the car's own %s", WHAT[which]);
}

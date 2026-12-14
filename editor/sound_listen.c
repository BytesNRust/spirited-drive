#include "sound_listen.h"

#include "proc_run.h"

#include <SDL3/SDL.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#ifndef environ   /* MinGW's is a macro of <stdlib.h> */
extern char **environ;
#endif

static ProcRun run;
static char wav[APP_PATH + 64], name[16];
static SDL_AudioStream *stream;

static int make_dir(const char *path) { return mkdir(path, 0755) == 0 || errno == EEXIST; }

static int play(void)
{
    SDL_AudioSpec spec;
    Uint8 *data = NULL;
    Uint32 size = 0;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !SDL_LoadWAV(wav, &spec, &data, &size)) return 0;
    SDL_DestroyAudioStream(stream);   /* the one before, still playing or not */
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    const int ok = stream != NULL && SDL_PutAudioStreamData(stream, data, (int)size) && SDL_FlushAudioStream(stream) && SDL_ResumeAudioStreamDevice(stream);
    SDL_free(data);
    return ok;
}

void sound_listen_start(App *a, const char *word)
{
    char why[256], folder[APP_PATH + 32];
    if (run.running) return;
    if (a->game[0] == '\0') {
        snprintf(a->status, sizeof a->status, "listen: the game program was not found (File > Settings)");
        return;
    }
    snprintf(name, sizeof name, "%s", word);
    snprintf(folder, sizeof folder, "%s/build", a->dir);
    const int made = make_dir(folder);
    snprintf(folder, sizeof folder, "%s/build/listen", a->dir);
    if (!made || !make_dir(folder)) {
        snprintf(a->status, sizeof a->status, "listen: cannot make %s: %s", folder, strerror(errno));
        return;
    }
    snprintf(wav, sizeof wav, "%s/%s.wav", folder, name);
    char *argv[] = { a->game, "--data", a->export_src.cd, "--user", folder, "--engine-sound", name, "--wav", wav, NULL, NULL, NULL };
    if (app_engine_has(a, 0)) argv[9] = "--engine-own", argv[10] = a->car.root;
    proc_free(&run);
    if (!proc_start(&run, argv, environ, NULL, why, sizeof why)) snprintf(a->status, sizeof a->status, "listen: %s", why);
    else snprintf(a->status, sizeof a->status, "making the %s engine's sound...", name);
}

int sound_listen_poll(App *a)
{
    if (!run.running) return 0;
    if (proc_poll(&run)) return 1;
    if (run.exit_code != 0) snprintf(a->status, sizeof a->status, "listen: the game could not make the sound (%d): %.120s", run.exit_code, run.log != NULL ? run.log : "");
    else if (!play()) snprintf(a->status, sizeof a->status, "listen: cannot play %s: %s", wav, SDL_GetError());
    else snprintf(a->status, sizeof a->status, "playing the %s engine", name);
    return 0;
}

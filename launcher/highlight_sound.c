/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "highlight_sound.h"

#include <SDL3/SDL.h>

#include "formats/bnk.h"

static struct {
    void *bank;            /* the whole file: `pcm` points into it */
    HighlightPcm pcm;
    SDL_AudioStream *out;
    char at[64];           /* the last item highlighted */
    int seen;              /* one was: the first is where the window opens, not a move */
} sound;

int highlight_sound_pcm(const uint8_t *bnk, size_t size, HighlightPcm *out)
{
    Bnk bank;
    BnkSample s;
    if (bnk_open(&bank, bnk, size) != BNK_OK || bnk_sample(&bank, HIGHLIGHT_SOUND_SLOT, &s) != BNK_OK) return 0;
    const size_t bytes = (size_t)s.length * (size_t)bnk_frame_bytes(&s);
    if (bytes == 0 || s.data_offset >= size || bytes > size - s.data_offset) return 0;
    *out = (HighlightPcm){ bnk + s.data_offset, bytes, (int)s.rate, s.bits, s.channels };
    return 1;
}

void highlight_sound_close(void)
{
    if (sound.out != NULL) SDL_DestroyAudioStream(sound.out);   /* closes its device */
    SDL_free(sound.bank);
    SDL_zero(sound);
}

int highlight_sound_open(const char *cd)
{
    highlight_sound_close();
    if (cd == NULL || cd[0] == '\0') return 0;
    char path[1280];
    SDL_snprintf(path, sizeof path, "%s/SIMDATA/SOUNDBNK/FRONT_MW.BNK", cd);   /* the CD's names are upper case */
    size_t size = 0;
    sound.bank = SDL_LoadFile(path, &size);
    if (sound.bank == NULL || !highlight_sound_pcm((const uint8_t *)sound.bank, size, &sound.pcm) || !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        highlight_sound_close();
        return 0;
    }
    const SDL_AudioSpec spec = { sound.pcm.bits == 8 ? SDL_AUDIO_S8 : SDL_AUDIO_S16LE, sound.pcm.channels, sound.pcm.rate };
    sound.out = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (sound.out == NULL || !SDL_ResumeAudioStreamDevice(sound.out)) {
        highlight_sound_close();
        return 0;
    }
    return 1;
}

int highlight_sound_at(const char *item)
{
    if (sound.out == NULL) return 0;
    if (item == NULL || item[0] == '\0') {
        sound.at[0] = '\0';
        return 0;
    }
    const int moved = sound.seen && SDL_strncmp(sound.at, item, sizeof sound.at - 1) != 0;
    sound.seen = 1;
    SDL_strlcpy(sound.at, item, sizeof sound.at);
    if (!moved) return 0;
    SDL_ClearAudioStream(sound.out);   /* one voice, as the game's: a new move starts the sound again */
    return SDL_PutAudioStreamData(sound.out, sound.pcm.data, (int)sound.pcm.bytes) && SDL_FlushAudioStream(sound.out);
}

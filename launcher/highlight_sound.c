/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "highlight_sound.h"

#include <SDL3/SDL.h>

#include "formats/bnk.h"

enum { ITEMS = 4, QUIET_FRAMES = 4, NAME_CAP = 64 };

static struct {
    void *bank;            /* the whole file: `pcm` points into it */
    HighlightPcm pcm;
    SDL_AudioStream *out;
    char folder[1200];     /* the CD's folder it was read from */
    int frames;            /* since it was opened */
} sound;

/* the items lit in the frame being drawn and in the two before */
typedef struct {
    char item[ITEMS][NAME_CAP];
    int count;
} Lit;
static Lit lit_now, lit_before, lit_earlier;

static int in(const Lit *lit, const char *item)
{
    for (int i = 0; i < lit->count; i++)
        if (SDL_strcmp(lit->item[i], item) == 0) return 1;
    return 0;
}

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
    if (sound.out != NULL && cd != NULL && SDL_strcmp(sound.folder, cd) == 0) return 1;   /* already */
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
    SDL_strlcpy(sound.folder, cd, sizeof sound.folder);
    return 1;
}

void highlight_sound_lit(const char *item)
{
    if (item != NULL && lit_now.count < ITEMS) SDL_strlcpy(lit_now.item[lit_now.count++], item, NAME_CAP);
}

int highlight_sound_frame(void)
{
    int moved = 0;   /* to an item lit for two frames now: the focus lights the old one for a frame on its way */
    for (int i = 0; i < lit_now.count; i++) moved |= in(&lit_before, lit_now.item[i]) && !in(&lit_earlier, lit_now.item[i]);
    lit_earlier = lit_before;
    lit_before = lit_now;
    lit_now.count = 0;
    if (sound.out == NULL) return 0;
    if (sound.frames < QUIET_FRAMES) {
        sound.frames++;
        return 0;
    }
    if (!moved) return 0;
    SDL_ClearAudioStream(sound.out);   /* one voice, as the game's: a new move starts the sound again */
    return SDL_PutAudioStreamData(sound.out, sound.pcm.data, (int)sound.pcm.bytes) && SDL_FlushAudioStream(sound.out);
}

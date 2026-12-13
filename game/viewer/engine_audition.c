#include "game/viewer/engine_audition.h"

#include "formats/car_piece.h"
#include "formats/engine_wav.h"
#include "game/race/race_sound.h"
#include "game/viewer/drive_audio.h"
#include "platform/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ENGINE_CHANNEL = 7, STEPS_PER_REVS = 30 };

static const int32_t REVS[] = { 0x10, 0x40, 0x70 };

static void no_music(void *user, int16_t volume) { (void)user, (void)volume; }

static const char *audition_dir;   /* --engine-own */

static void audition_own(void *user, int32_t car, int32_t rival)
{
    (void)user, (void)car, (void)rival;
    if (audition_dir != NULL) (void)drive_audio_engine_own(audition_dir, 0);
}

/* 1 when `dir`'s `name` is an engine loop, or is not there and need not be; else 0, said on stderr */
static int own_ok(const char *dir, const char *name, int required)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    size_t size = 0;
    uint8_t *file = platform_read_file(path, &size), *pcm = NULL;
    if (file == NULL) {
        if (required) fprintf(stderr, "%s: no %s\n", dir, name);
        return !required;
    }
    WavInfo info;
    const char *why = engine_wav_read(file, size, &info, &pcm);
    platform_free_file(file);
    free(pcm);
    if (why != NULL) fprintf(stderr, "%s: %s\n", name, why);
    return why == NULL;
}

int engine_audition_run(const char *data_root, const char *word, const char *own_dir, const char *wav_path)
{
    static RaceState race;   /* large: not on the stack */
    static RaceSoundBanks banks;
    const int model = car_piece_sound_model_of_word(word);
    if (model < 0) {
        fprintf(stderr, "%s is not an engine: supra, diablo, 911, zr1, 512tr, viper, nsx, rx7 or warrior\n", word);
        return 1;
    }
    if (own_dir != NULL && (!own_ok(own_dir, CAR_PIECE_ENGINE_WAV, 1) || !own_ok(own_dir, CAR_PIECE_ENGINE_OFF_WAV, 0))) return 1;
    audition_dir = own_dir;
    memset(&race, 0, sizeof race);
    race.entries[0].car = model;
    race.engine_sound.channel = ENGINE_CHANNEL;
    if (!drive_audio_offline_open(&race, data_root, wav_path)) {
        fprintf(stderr, "cannot write %s\n", wav_path);
        return 1;
    }
    race.sounds.engine_own = audition_own;
    race_sound_setup(&race, 0, no_music, NULL);
    race_sound_load_banks(&race, drive_audio_load, &banks);
    for (size_t i = 0; i < sizeof REVS / sizeof REVS[0]; ++i)
        for (int step = 0; step < STEPS_PER_REVS; ++step) {
            race_sound_audition(&race, REVS[i]);
            drive_audio_offline_tick();
        }
    drive_audio_offline_close();
    return 0;
}

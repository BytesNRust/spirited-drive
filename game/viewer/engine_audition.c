#include "game/viewer/engine_audition.h"

#include "formats/car_piece.h"
#include "game/race/race_sound.h"
#include "game/viewer/drive_audio.h"

#include <stdio.h>
#include <string.h>

enum { ENGINE_CHANNEL = 7, STEPS_PER_REVS = 30 };

static const int32_t REVS[] = { 0x10, 0x40, 0x70 };

static void no_music(void *user, int16_t volume) { (void)user, (void)volume; }

int engine_audition_run(const char *data_root, const char *word, const char *wav_path)
{
    static RaceState race;   /* large: not on the stack */
    static RaceSoundBanks banks;
    const int model = car_piece_sound_model_of_word(word);
    if (model < 0) {
        fprintf(stderr, "%s is not an engine: supra, diablo, 911, zr1, 512tr, viper, nsx, rx7 or warrior\n", word);
        return 1;
    }
    memset(&race, 0, sizeof race);
    race.entries[0].car = model;
    race.engine_sound.channel = ENGINE_CHANNEL;
    if (!drive_audio_offline_open(&race, data_root, wav_path)) {
        fprintf(stderr, "cannot write %s\n", wav_path);
        return 1;
    }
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

/* The gear change's click has one channel in the car's bank, the crashes' and the skids' too, and less priority than a crash or a horn: in the original it is dropped while one of them
 * holds it (seen in the dashboard view: the gear change is sometimes silent). The port gives it a channel of its own (RACE_GEAR_CHANNEL).
 *   test_gear_click SIMDATA_DIR/.. WAV_OUT */
#include "game/race/race_sound.h"
#include "game/platform/platform.h"
#include "game/viewer/drive_audio.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* no device: the sound is rendered offline. The banks are the CD's own files, read as they are */
bool platform_audio_open(int rate, PlatformAudioFill fill, void *user) { (void)rate, (void)fill, (void)user; return false; }
void platform_audio_close(void) {}
void platform_audio_lock(void) {}
void platform_audio_unlock(void) {}
bool platform_audio_device_added(void) { return false; }
void platform_sleep_ms(uint32_t ms) { (void)ms; }
uint32_t platform_ticks_ms(void) { return 0; }
void platform_free_file(uint8_t *data) { free(data); }
uint8_t *platform_read_file(const char *path, size_t *size)
{
    *size = 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    uint8_t *data = n > 0 && fseek(f, 0, SEEK_SET) == 0 ? malloc((size_t)n) : NULL;
    if (data != NULL && fread(data, 1, (size_t)n, f) == (size_t)n) *size = (size_t)n;
    else free(data), data = NULL;
    fclose(f);
    return data;
}

enum { CLICK_B = 0xd, CRASH_B = 4, CRASH_C = 1, CRASH_SPEED = 0x10000, NEAR = 1, BEHIND = 0xf00000, GEAR_CLICK = 0x20, CAR_CHANNEL = 4 };

static RaceState race;
static RaceSoundBanks banks;

static void click(void) { race_sound_play(&race, -1, CLICK_B, 0, 0, NEAR, BEHIND); }
static void crash(void) { race_sound_play(&race, -1, CRASH_B, CRASH_C, CRASH_SPEED, NEAR, 0); }

static int playing(int32_t channel, int32_t sound)
{
    const RaceVoice *v = &race.voices[channel];
    return v->sound == sound && v->voice >= 0 && !race.sounds.voice_stopped(race.sounds.user, v->voice);
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    CHECK(drive_audio_offline_open(&race, argv[1], argv[2]));
    drive_audio_load(&banks, "coll_sw.bnk");
    drive_audio_load(&banks, "nsx_sw.bnk");
    for (int i = 0; i < RACE_VOICES; i++) race.voices[i].voice = race.voices[i].sound = -1;
    race.port_stop_replaced = 1, race.port_gear_channel = 1;

    click();
    CHECK(playing(RACE_GEAR_CHANNEL, GEAR_CLICK));

    /* two crashes take both of a crash's channels */
    for (int i = 0; i < RACE_VOICES; i++) race_sound_channel_stop(&race, i);
    crash(), crash();
    const int32_t crash_voice = race.voices[CAR_CHANNEL].voice;
    click();
    CHECK(playing(RACE_GEAR_CHANNEL, GEAR_CLICK));
    CHECK_EQ_INT(race.voices[CAR_CHANNEL].voice, crash_voice);
    CHECK(!race.sounds.voice_stopped(race.sounds.user, crash_voice));   /* and the crash is not cut */

    drive_audio_offline_close();
    return TEST_REPORT();
}

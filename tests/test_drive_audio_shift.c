/* A car piece's own gear click (shift.wav) takes the place of the loaded bank's sample 0x20, the one the cockpit view plays at a gear change, and plays once.
 * The platform is a fake: the mixer's callback is kept and called, the bank and the WAV are constant tones of different levels. */
#include "viewer/drive_audio.h"
#include "platform/platform.h"
#include "game/audio/sound_bank.h"
#include "test.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FRAMES = 1024, CLICK = 0x20, BANK_TONE = 16000, OWN_TONE = 2000, TONE_FRAMES = 4000,
       RECORD_AT = 4 * SOUND_BANK_SOUNDS, HEADER_AT = RECORD_AT + SOUND_BANK_RECORD, DATA_AT = HEADER_AT + SOUND_BANK_HEADER };

static PlatformAudioFill mixer;
static void *mixer_user;

bool platform_audio_open(int rate, PlatformAudioFill fill, void *user)
{
    (void)rate;
    mixer = fill, mixer_user = user;
    return true;
}
void platform_audio_close(void) { mixer = NULL; }
void platform_audio_lock(void) {}
void platform_audio_unlock(void) {}
bool platform_audio_device_added(void) { return false; }
void platform_free_file(uint8_t *data) { free(data); }
void platform_sleep_ms(uint32_t ms) { (void)ms; }
uint32_t platform_ticks_ms(void) { return 0; }

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static void tone(uint8_t *p, int level) { for (size_t i = 0; i < TONE_FRAMES; i++) p[2 * i] = (uint8_t)(level & 0xff), p[2 * i + 1] = (uint8_t)(level >> 8); }

/* a bank whose one sound is the click, 16-bit mono */
static uint8_t *bank_file(size_t *size)
{
    *size = DATA_AT + 2 * TONE_FRAMES;
    uint8_t *file = calloc(1, *size);
    if (file == NULL) return NULL;
    put32(file + 4 * CLICK, RECORD_AT);
    uint8_t *r = file + RECORD_AT, *h = file + HEADER_AT;
    put32(r, 0x10), put32(r + 4, HEADER_AT);   /* the channels it may take */
    r[0x14] = 0x1e, r[0x18] = 0x40, r[0x19] = 0x7f;   /* priority, pan, volume */
    memcpy(h, "EACS", 4), put32(h + 4, 22050);
    h[8] = 2, h[9] = 1, h[0xb] = 0xff;
    put32(h + 0xc, TONE_FRAMES), put32(h + 0x18, DATA_AT);
    tone(file + DATA_AT, BANK_TONE);
    return file;
}

static uint8_t *wav_file(size_t *size)
{
    *size = 44 + 2 * TONE_FRAMES;
    uint8_t *wav = calloc(1, *size);
    if (wav == NULL) return NULL;
    memcpy(wav, "RIFF", 4), put32(wav + 4, (uint32_t)*size - 8), memcpy(wav + 8, "WAVEfmt ", 8), put32(wav + 16, 16);
    wav[20] = 1, wav[22] = 1, put32(wav + 24, 22050), put32(wav + 28, 44100), wav[32] = 2, wav[34] = 16;
    memcpy(wav + 36, "data", 4), put32(wav + 40, 2 * TONE_FRAMES);
    tone(wav + 44, OWN_TONE);
    return wav;
}

uint8_t *platform_read_file(const char *path, size_t *size)
{
    *size = 0;
    if (strstr(path, "SOUNDBNK/") != NULL) return bank_file(size);
    if (strcmp(path, "piece/shift.wav") == 0) return wav_file(size);
    return NULL;
}

/* the loudest sample of the next `blocks` mixes, leaving out the first `skip` */
static int loudest(int blocks, int skip)
{
    static int16_t frames[2 * FRAMES];
    int top = 0;
    for (int b = 0; b < blocks; b++) {
        memset(frames, 0, sizeof frames);
        mixer(mixer_user, frames, FRAMES);
        for (int i = 0; b >= skip && i < 2 * FRAMES; i++) top = abs(frames[i]) > top ? abs(frames[i]) : top;
    }
    return top;
}

static int click(void)
{
    CHECK(drive_audio_sound(CLICK, 0x40, 0x7f, 0x40) >= 0);
    return loudest(3, 0);
}

int main(void)
{
    CHECK_EQ_INT(drive_audio_device_open("data"), 1);
    static RaceSoundBanks loaded;
    drive_audio_load(&loaded, "car.bnk");
    CHECK_EQ_INT(loaded.count, 1);
    const int stock = click();
    CHECK(stock > 0);
    CHECK_EQ_INT(loudest(40, 30), 0);
    CHECK_EQ_INT(drive_audio_shift_own("none"), 0);
    CHECK_EQ_INT(drive_audio_shift_own("piece"), 1);
    const int own = click();
    CHECK(own > 0);
    CHECK(own < stock / 4);
    CHECK_EQ_INT(loudest(40, 30), 0);   /* once, not a loop */
    CHECK(drive_audio_sound(CLICK, 0x40, 0x7f, 0x40) >= 0);
    drive_audio_bank_ops()->free(NULL, 0);   /* the bank goes with the click still sounding */
    (void)loudest(2, 0);
    drive_audio_close();
    return TEST_REPORT();
}

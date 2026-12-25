/* F5 (the race's sound off, RaceState.sound_silent) silences the weather's sounds too: the rain round a stopped and a moving car, the tyre spray, the puddle splashes, the thunder and the roll on
 * snow reach the mix through their own path (drive_audio.c's weather_mix), which the race's mute does not touch; the weather hooks tell it with each frame (drive_audio_weather_wake's `silent`).
 * The platform is a fake here: the mixer's callback is kept and called, and every sound file is a constant tone. */
#include "viewer/drive_audio.h"
#include "platform/platform.h"
#include "test.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MIX_RATE = 0x5622, FRAMES = 1024, TONE = 8000, WAV_FRAMES = 40000 };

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

/* any file under sounds/ is a mono 16-bit WAV at the mixer's rate holding a constant tone; the others are missing */
uint8_t *platform_read_file(const char *path, size_t *size)
{
    *size = 0;
    if (strstr(path, "sounds/") == NULL) return NULL;
    const size_t bytes = 44 + 2 * (size_t)WAV_FRAMES;
    uint8_t *wav = calloc(1, bytes);
    if (wav == NULL) return NULL;
    memcpy(wav, "RIFF", 4), put32(wav + 4, (uint32_t)bytes - 8), memcpy(wav + 8, "WAVEfmt ", 8), put32(wav + 16, 16);
    wav[20] = 1, wav[22] = 1, put32(wav + 24, MIX_RATE), put32(wav + 28, 2 * MIX_RATE), wav[32] = 2, wav[34] = 16;
    memcpy(wav + 36, "data", 4), put32(wav + 40, 2 * WAV_FRAMES);
    for (size_t i = 0; i < WAV_FRAMES; i++) wav[44 + 2 * i] = (uint8_t)(TONE & 0xff), wav[45 + 2 * i] = (uint8_t)(TONE >> 8);
    *size = bytes;
    return wav;
}

/* what the mixer gives for the next FRAMES frames: the largest sample */
static int loudest(void)
{
    static int16_t frames[2 * FRAMES];
    memset(frames, 0, sizeof frames);
    mixer(mixer_user, frames, FRAMES);
    int top = 0;
    for (int i = 0; i < 2 * FRAMES; i++) top = abs(frames[i]) > top ? abs(frames[i]) : top;
    return top;
}

/* a few mixer calls so a sound's level has eased in; the loudest of them */
static int settled(void (*start)(void), int silent, int32_t tick)
{
    int top = 0;
    for (int i = 0; i < 4; i++) {
        drive_audio_weather_wake(tick + i, silent);   /* what each weather hook does first, once a frame */
        start();
        const int now = loudest();
        top = now > top ? now : top;
    }
    return top;
}

static void rain_stopped(void) { drive_audio_rain_roll(100, 100, 0, 0); }
static void rain_moving(void) { drive_audio_rain_roll(0, 0, 100, 100); }
static void spray(void) { drive_audio_rain_spray(0, 100, 1000, 0, 0); }
static void puddle(void) { drive_audio_rain_puddle(0, 100, 1000, 0); }
static void thunder(void) { drive_audio_thunder(0, 100); }
static void snow(void) { drive_audio_snow_roll(100, 1000); }
static void helicopter(void) { drive_audio_helicopter(100, 0x40); }
static void radio(void) { drive_audio_police_radio("sounds/radio_chase_1.wav"); }

static void check_sound(const char *what, void (*start)(void), int warm)
{
    CHECK_EQ_INT(drive_audio_device_open("data"), 1);
    if (warm) drive_audio_rain_puddle_clips();
    const int heard = settled(start, 0, 1000);
    const int muted = settled(start, 1, 2000);
    const int back = settled(start, 0, 3000);
    drive_audio_weather_hush(4000);   /* the pause: the same sounds fall silent (hush.h) while the race stands still */
    int paused = 0;
    for (int i = 0; i < 4; i++) {
        start();
        const int now = loudest();
        if (i > 0) paused = now > paused ? now : paused;   /* the first mixer call is the ease out */
    }
    printf("%-14s heard %5d, F5 off %5d, F5 on again %5d, paused %5d\n", what, heard, muted, back, paused);
    CHECK_EQ_INT(paused, 0);
    CHECK(heard > 0);    /* the test hears the sound at all */
    CHECK_EQ_INT(muted, 0);
    CHECK(back > 0);     /* and F5 on again brings it back */
    drive_audio_close();
}

int main(void)
{
    check_sound("rain, stopped", rain_stopped, 0);
    check_sound("rain, moving", rain_moving, 0);
    check_sound("tyre spray", spray, 0);
    check_sound("puddle splash", puddle, 1);
    check_sound("thunder", thunder, 0);
    check_sound("snow roll", snow, 0);
    check_sound("helicopter", helicopter, 0);
    check_sound("police radio", radio, 0);
    return test_failures != 0;
}

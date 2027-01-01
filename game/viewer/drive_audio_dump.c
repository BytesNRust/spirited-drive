/* port (dev only): what the mixer produced written and measured (TNFS_AUDIO_DUMP), out of drive_audio.c. */
#include "game/viewer/drive_audio_internal.h"

#include "game/sys/port_log.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* port (dev only): TNFS_AUDIO_DUMP=file.wav writes what the mixer produced (16-bit stereo at MIX_RATE), the header kept current as it goes, so a run's
 * sound can be measured without a speaker. */
static FILE *dump_file;
static uint32_t dump_bytes;
static int dump_tried;

void drive_audio_dump_frames(const int16_t *frames, uint32_t count)
{
    if (!dump_tried) {
        dump_tried = 1;
        const char *path = getenv("TNFS_AUDIO_DUMP");
        if (path != NULL && path[0] != '\0') dump_file = fopen(path, "wb");
    }
    if (dump_file == NULL) return;
    const uint32_t rate = MIX_RATE, bytes = (dump_bytes += count * 4), riff = 36 + bytes, byte_rate = rate * 4;
    uint8_t h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a' };
    for (int i = 0; i < 4; i++) {
        h[4 + i] = (uint8_t)(riff >> (8 * i)), h[24 + i] = (uint8_t)(rate >> (8 * i)), h[28 + i] = (uint8_t)(byte_rate >> (8 * i));
    }
    uint8_t size[4] = { (uint8_t)bytes, (uint8_t)(bytes >> 8), (uint8_t)(bytes >> 16), (uint8_t)(bytes >> 24) };
    memcpy(h + 40, size, 4);
    fseek(dump_file, 0, SEEK_SET);
    fwrite(h, 1, sizeof h, dump_file);
    fseek(dump_file, 0, SEEK_END);
    fwrite(frames, 4, count, dump_file);
    fflush(dump_file);
}

/* port (dev only, with TNFS_AUDIO_DUMP): each voice mixed alone from a copy of its record and the mean square kept per slot; every second of the sample
 * clock one line per voice that played: its slot, sample address' low bits, gains (the pan and volume as the mixer has them) and its own RMS. */
static double voice_sq[SOUND_VOICES];
static uint32_t voice_frames, voice_seen[SOUND_VOICES];

void drive_audio_voice_stats(uint32_t count)
{
    if (dump_file == NULL) return;
    for (uint32_t slot = 0; slot < SOUND_VOICES; slot++) {
        const MixVoice *v = driver.mixer.voice[slot];
        if (v == NULL || v->on != 1 || (v->flags & 2) != 0) continue;   /* the plain PCM voices (the packed ones decode into a shared buffer) */
        SoundMixer solo;
        MixVoice copy = *v;
        memset(&solo, 0, sizeof solo);
        solo.voice[slot] = &copy;
        int16_t out[2 * SOUND_MIX_FRAMES];
        if (!sound_mix_frames(&solo, out, (int32_t)count)) continue;
        for (uint32_t i = 0; i < 2 * count; i++) voice_sq[slot] += (double)out[i] * out[i];
        voice_seen[slot] += count;
    }
    voice_frames += count;
    if (voice_frames < MIX_RATE) return;
    for (uint32_t slot = 0; slot < SOUND_VOICES; slot++) {
        if (voice_seen[slot] > 0) {
            const MixVoice *v = driver.mixer.voice[slot];
            port_log("audio: voice %2u rms %6.0f gains %u,%u rate %u\n", slot, sqrt(voice_sq[slot] / (2.0 * voice_seen[slot])), v != NULL ? v->gains.left >> 10 : 0,
                     v != NULL ? v->gains.right >> 10 : 0, v != NULL ? v->rate : 0);
        }
        voice_sq[slot] = 0, voice_seen[slot] = 0;
    }
    port_log("audio: -- second\n");
    voice_frames = 0;
}

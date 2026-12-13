/* port (piece 2): a WAV a car piece brings as a loop of its engine, checked and read for the game and the studio. */
#ifndef TNFS_ENGINE_WAV_H
#define TNFS_ENGINE_WAV_H

#include "formats/wav.h"

/* 8000..48000 Hz, a twentieth of a second to ten seconds; PAD: the zero bytes after the last frame, which the mixer reads past a
 * loop's end (sound_bank.h SOUND_BANK_PAD) */
enum { ENGINE_WAV_RATE_MIN = 8000, ENGINE_WAV_RATE_MAX = 48000, ENGINE_WAV_PER_SECOND = 20, ENGINE_WAV_SECONDS_MAX = 10, ENGINE_WAV_PAD = 4 };

/* NULL and the samples as wav_read gives them, ENGINE_WAV_PAD zero bytes after (free with free()); else why it is no engine loop */
const char *engine_wav_read(const uint8_t *data, size_t len, WavInfo *info, uint8_t **pcm);

#endif

/* The sound driver's banks (the .BNK files): 0048ed30 registers a bank's
 * sounds by number, 0048edfc takes them back. */
#ifndef TNFS_SOUND_BANK_H
#define TNFS_SOUND_BANK_H

#include <stddef.h>
#include <stdint.h>

#include "formats/wav.h"
#include "game/audio/sound_driver.h"

enum {
    SOUND_BANK_SOUNDS = 128,      /* the file's first 0x200 bytes: an offset per number, 0 none */
    SOUND_BANK_RECORD = 0x20,     /* the record (+4 the header's offset) */
    SOUND_BANK_HEADER = 0x20,     /* the EACS header (+0x18 the data's offset) */
    SOUND_BANK_TAKEN = -17,
    SOUND_BANK_NONE = -6,
    SOUND_BANK_NOT_HERE = -18,
    SOUND_BANK_ALL = -1,
    SOUND_BANK_PAD = 4            /* port: zero bytes after the file (sound_bank_register) */
};

/* A registered bank: its records and headers read from the file. */
typedef struct SoundBank {
    SoundBankSound sound[SOUND_BANK_SOUNDS];
    SoundSample sample[SOUND_BANK_SOUNDS];
    uint8_t has[SOUND_BANK_SOUNDS]; /* the numbers whose offset is not 0 */
} SoundBank;

/* 0048ed30 (eax the file in memory): the first free of the 5 bank entries
 * 004c79a0 (none: -17); each number with an offset takes its record (the
 * registry 0052eed4; a number already taken: -17, the numbers before it
 * staying registered) with its header (+4) and data (the header's +0x18),
 * which the original relocates in place by the file's address and the
 * port reads into `bank`; the entry set and returned. A NULL file: -6.
 * The port refuses (-6) a file whose offsets run past `size`, where the
 * original reads past it; no CD bank shares a record or header between
 * numbers, which the original would relocate twice. port: a sample's frames
 * and loop are cut to the bytes there (a number with none stays free), and
 * the file must be followed by SOUND_BANK_PAD zero bytes: a loop that ends
 * at the sample's end (30 of the CD's samples end at their file's end) is
 * read a frame past it, a frame of 16-bit stereo at most. */
int32_t sound_bank_register(SoundDriver *d, SoundBank *bank, const uint8_t *file, size_t size);

/* 0048edfc (eax the entry): -1 takes back the 5 in turn and returns 0;
 * outside 0..4 or empty, -18; else every number the bank's file has is
 * cleared from the registry (whichever bank holds it now) and the entry
 * emptied: 0. */
int32_t sound_bank_unregister(SoundDriver *d, int32_t slot);

/* port (piece 2): the registered sound `number` made to play `pcm`, all of it, looped or once (`info`'s; engine_wav_read's samples, with its
 * zero bytes after), its record and channel kept. `pcm` must outlive the bank. The bank that holds the sound, NULL when none does */
const SoundBank *sound_bank_own(SoundDriver *d, int32_t number, const uint8_t *pcm, const WavInfo *info, int loop);

#endif

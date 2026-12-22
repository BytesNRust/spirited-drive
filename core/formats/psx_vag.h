/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the sound samples of the PlayStation: "VAGp" headers (version, bytes, rate, big-endian; a 16-byte name at +32) each followed by SPU ADPCM, as they sit in a
 * car's Z<CODE>.VB of Over Drivin' Skyline Memorial. Read only. */
#ifndef TNFS_PSX_VAG_H
#define TNFS_PSX_VAG_H

#include <stddef.h>
#include <stdint.h>

enum { PSX_VAG_NAME = 17 };

typedef struct {
    char name[PSX_VAG_NAME];
    int rate;
    const uint8_t *data;   /* the ADPCM blocks, within the bank */
    size_t size;
} PsxVag;

/* The samples of a bank, in its order: up to `cap` into `out`; returns how many were written. A sample that runs past the end is left out. */
int psx_vag_list(const uint8_t *bank, size_t size, PsxVag *out, int cap);

/* SPU ADPCM (16-byte blocks of 28 samples) into mono PCM, up to the mute block that ends a one-shot sample; returns the samples written, whole blocks only, at most `cap`. */
size_t psx_vag_decode(const uint8_t *data, size_t size, int16_t *pcm, size_t cap);

enum { PSX_VAG_FADE = 1024 };   /* 23 ms at 44.1 kHz: a few turns of an engine */

/* Closes `pcm` into a loop with no step where its end meets its start: the loop ends where its last PSX_VAG_FADE samples (a quarter of a shorter one) are most in step
 * with the first ones (at most PSX_VAG_FADE short of `n`), fades from the one into the other, and the first ones are then cut off the front. Returns the samples left, at
 * the start of `pcm`. */
size_t psx_vag_loop(int16_t *pcm, size_t n);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Gran Turismo 2 engine sound (engine/NNNNN_t0.es, "ENGN"), read only: a header with one zone a range of revs, each naming a
 * loop of SPU ADPCM and the pitch it is played at there (0x1000 is 44100 Hz). Everything read is bounded: the files come from outside. */
#ifndef TNFS_GT2_SOUND_H
#define TNFS_GT2_SOUND_H

#include <stddef.h>
#include <stdint.h>

enum { GT2_SOUND_ZONES = 16, GT2_SOUND_MID_RPM = 4000 };

typedef struct {
    int rpm;               /* of the zone taken */
    int rate;              /* the rate its loop is played at there */
    const uint8_t *data;   /* its ADPCM blocks, within the file */
    size_t size;
} Gt2Loop;

/* The loop of the zone nearest GT2_SOUND_MID_RPM into `out`; returns the file's zones, or 0 when it is not an engine sound. */
int gt2_sound_loop(const uint8_t *es, size_t len, Gt2Loop *out);

#endif

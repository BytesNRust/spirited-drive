/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A car's sounds of Need for Speed III (car.bnk in its CAR.VIV) and High Stakes (careng.bnk, ocareng.bnk), EA "BNKl" banks of version 4, as
 * WAV files a car piece brings. */
#ifndef TNFS_NFS3_SOUND_H
#define TNFS_NFS3_SOUND_H

#include <stddef.h>
#include <stdint.h>

/* the bank's patches: what each is in a car's car.bnk; High Stakes' ocareng.bnk has its engine loop at 0, its careng.bnk the gear change at 2 */
enum { NFS3_SOUND_ENGINE = 0, NFS3_SOUND_ENGINE_OFF = 1, NFS3_SOUND_SHIFT = 2 };

/* The first layer of patch `patch` as a WAV (malloc'd): of a looped sound only the loop. NULL on success, *wav NULL when the bank
 * has no such patch; else why the bank cannot be read (only plain 16-bit PCM is). */
const char *nfs3_sound_wav(const uint8_t *bnk, size_t len, int patch, uint8_t **wav, size_t *wav_len);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game's menu "moved" sound (front_mw.bnk, slot 0x47) for the Manager's highlight. It is read from the player's copy of the CD when the Manager runs; with
 * no copy, or no sound device, the Manager is silent. */
#ifndef TNFS_MANAGER_HIGHLIGHT_SOUND_H
#define TNFS_MANAGER_HIGHLIGHT_SOUND_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { HIGHLIGHT_SOUND_SLOT = 0x47 };

typedef struct {
    const uint8_t *data;   /* into the bank */
    size_t bytes;
    int rate, bits, channels;
} HighlightPcm;

/* the sound's samples in the bank `bnk`: 1, or 0 when the bank is not one or has no such sound */
int highlight_sound_pcm(const uint8_t *bnk, size_t size, HighlightPcm *out);

/* reads the sound from the CD's folder `cd` (SIMDATA/SOUNDBNK/FRONT_MW.BNK) and opens the sound device: 1, or 0 and it stays silent. After SDL_Init.
 * A second call replaces the first */
int highlight_sound_open(const char *cd);
void highlight_sound_close(void);

/* this item is highlighted in the frame being drawn (the pointer, the focus or a press is on it) */
void highlight_sound_lit(const char *item);
/* once per frame, after it is drawn: 1 when an item has been highlighted for two frames and was not before, and the sound was played. The first frames after
 * highlight_sound_open are silent: what the window opens with has not moved there */
int highlight_sound_frame(void);

#ifdef __cplusplus
}
#endif

#endif

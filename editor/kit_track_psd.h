/* A whole track's kit, one PSD a texture (stage<n>/art-source/textures/NAME.psd): the layer "texture" is painted by hand and the bank's picture is made from it, in the English and the German day banks; "mask" is the
 * track masks' (editor/track_masks.h; a new PSD takes the marks the kit had in masks-psd or masks). NAME is the mask's: "slot_07" (id * 3 + letter, the near picture, variant 0) or "scenery_02". The road's far variants keep the CD's own pictures and take only what changed in the
 * near one. A PSD nobody changed writes nothing, so the track keeps the CD's bytes. Reads and writes the kit only. */
#ifndef TNFS_EDITOR_KIT_TRACK_PSD_H
#define TNFS_EDITOR_KIT_TRACK_PSD_H

#include "kit_art.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { KIT_TRACK_TEXTURES = 208, KIT_TRACK_FAR = 7, KIT_TRACK_NAME = 16 };

typedef struct {
    char name[KIT_TRACK_NAME];
    char near_picture[KIT_ART_NAME];                 /* below the bank's folder */
    char far_picture[KIT_TRACK_FAR][KIT_ART_NAME];   /* variants 1.. that the track has */
    int far_count;
} KitTrackTexture;

/* The textures of stage `stage` (from 1) in its English day bank: road slots by number, then boards. The count, or -1 with `why`. */
int kit_track_psd_list(const char *kit, int stage, KitTrackTexture *out, int cap, char *why, size_t why_cap);

/* KIT/stage<n>/art-source/textures/NAME.psd. 0 when it does not fit. */
int kit_track_psd_path(const char *kit, int stage, const char *name, char *out, size_t cap);

/* Writes `t`'s PSD from the pictures the kit has now, never over one that is there. 0 with `why`. */
int kit_track_psd_make(const char *kit, int stage, const KitTrackTexture *t, char *why, size_t why_cap);

/* Makes the PSD of every texture that had a mask PSD in stage<n>/masks-psd and has no texture PSD yet, its marks in the "mask" layer; `made` gets how many. The old files stay. 0 with `why`. */
int kit_track_psd_carry_old(const char *kit, int stage, int *made, char *why, size_t why_cap);

/* Makes `t`'s pictures from its PSD; `written` gets how many files changed (0: the PSD says what they hold). 0 with `why`, and nothing written, on a PSD that does not read or is of another size. */
int kit_track_psd_apply(const char *kit, int stage, const KitTrackTexture *t, int *written, char *why, size_t why_cap);

/* What Studio does when a kit is opened or a PSD is saved, every stage: the old mask PSDs carried (kit_track_psd_carry_old), the pictures made from every PSD saved after its picture, and the mask
 * PNGs from the PSDs painted (track_masks_generate). `written` gets how many files changed. 0 with `why` naming the first that failed; the rest is still done. */
int kit_track_psd_sync(const char *kit, int *written, char *why, size_t why_cap);

/* A picture of the near bank was put in or put back (`near_picture` below the bank's folder): its PSD, when there is one, takes it as its "texture" layer and keeps its mask; the PSD before is kept
 * beside it. 1 also when there is nothing to follow; 0 with `why`. */
int kit_track_psd_follow(const char *kit, int stage, const char *near_picture, char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif
#endif

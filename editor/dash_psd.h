/* The dash PSD of a car kit, art-source/masks/dash.psd (docs/originals-workflow.md): the car's own dashboard screen at 640 x 480 (layer "dash", locked) and over it the "mask"
 * layer the game's night lighting is painted in (game/race/dash_mask.h's colours; the Studio converts it back to art-generated/dash_masks/dash_mask.png). */
#ifndef TNFS_TRACK_EDITOR_DASH_PSD_H
#define TNFS_TRACK_EDITOR_DASH_PSD_H

#include <stddef.h>
#include <stdint.h>

/* The PSD made from the dashboard bank `fsh`. The mask layer starts as what the car has today, so an unpainted PSD converts to the same night picture: `mask_png`
 * (the car's dash_mask.png, 640 x 480; NULL or unreadable: none), else the game's own rule for the two dials (lit marks inside, never lit on the rim).
 * free() the result; NULL with `why` in words. */
uint8_t *dash_psd_bytes(const uint8_t *fsh, size_t fsh_len, const uint8_t *mask_png, size_t mask_len, size_t *psd_len, char *why, size_t why_cap);

/* Writes <kit>/art-source/masks/dash.psd, never over a file that is there. The kit's art-generated/dash_masks/dash_mask.png, when it can be read, is the mask's start and is
 * written down in `manifest` as the Studio's own, so that converting the painted PSD replaces it without asking. 1 when written; 0 with `why`. */
int dash_psd_create(const char *kit, const uint8_t *fsh, size_t fsh_len, const char *manifest, char *why, size_t why_cap);

/* The wide dash's PSD, <kit>/art-source/dash_wide/<stem>.psd (1344 x 576): the car's screen in its place under the kit's wide picture, and the "mask" layer, which starts as the
 * kit's <stem>_mask.png, else as the car's screen's mask in the frame's place (so the join is one look). Never over a file that is there. 1 when written; 0 with `why`. */
int dash_psd_wide_create(const char *kit, const char *stem, const uint8_t *fsh, size_t fsh_len, char *why, size_t why_cap);

/* That PSD's mask made art-generated/dash_wide/<stem>_mask.png when it is not there or older than the PSD (one edited since is left). 1 written, 0 nothing to do, -1 with `why`. */
int dash_psd_wide_convert(const char *kit, const char *stem, char *why, size_t why_cap);

#endif

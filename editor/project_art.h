/* A from-scratch track's own pictures: its art= FAM unpacked in the project the way a track kit keeps a stage's day art (formats/track_kit_paths.h):
 * stage1/art/day-english/ (tables and PNGs) over base/1/day-english.fam, so kit_art.h reads and changes them with the project's folder as the kit.
 * `art` is the path of the art= file. While the folder is untouched the art= file is what counts: a newer GENERIC.FAM still arrives. */
#ifndef TNFS_EDITOR_PROJECT_ART_H
#define TNFS_EDITOR_PROJECT_ART_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Unpacks `art` into the project when it is not, or again when the folder is untouched; a changed folder is left as it is. 0 with `why`. */
int project_art_unpack(const char *dir, const char *art, char *why, size_t why_cap);

/* The FAM the project's track takes (malloc'd, `len` bytes): the folder packed when it has a change, `art` otherwise. NULL with `why`. */
uint8_t *project_art_fam(const char *dir, const char *art, size_t *len, char *why, size_t why_cap);

/* project_art_fam without the models of the bits in `removed` (project_models_removed): what Build and the 3D view take. */
uint8_t *project_art_fam_built(const char *dir, const char *art, uint64_t removed, size_t *len, char *why, size_t why_cap);

/* Adds the OBJ (its MTL and PNGs beside it) to the project's own models, kept as stage1/objects/NN.pair like a track kit's: the picture that
 * places it (from TRACK_SCENERY_BITMAPS_MAX up), or -1 with why and nothing written. project_art_fam carries the models. */
int project_art_add_model(const char *dir, const char *art, const char *obj_path, char *why, size_t why_cap);

/* The sky of a from-scratch track: its stage1/info.txt, the file kit_sky.h edits with the project's folder as the kit. */

/* Writes stage1/info.txt when the project has none: the generic INFO with a midday tint that changes nothing. 0 with `why`. */
int project_sky_make(const char *dir, char *why, size_t why_cap);

/* The INFO text the project's track takes into `out`, its length (0 when `cap` is too small): the project's file when it holds an
 * edit, the generic one otherwise, so looking at the sky changes nothing in the build. */
size_t project_sky_info(const char *dir, char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif

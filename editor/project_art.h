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

#ifdef __cplusplus
}
#endif

#endif

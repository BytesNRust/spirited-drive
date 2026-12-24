/* The picture of a project that has no card of its own: a Retouch of one of the game's cars or tracks, made from the game's files. Only for Studio's list: the CD's art goes in no project and
 * in no zip. Reads files and draws: not for the window's thread. */
#ifndef TNFS_TRACK_EDITOR_LIBRARY_PICTURE_H
#define TNFS_TRACK_EDITOR_LIBRARY_PICTURE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "library.h"

/* The row's picture as a PNG (malloc'd): a car's Control Central photo, a track's road from above, from the game's files `cd`. 0 when the row is no Retouch of an original or the files are not there. */
int library_original_picture(const char *cd, const LibraryRow *r, uint8_t **png, size_t *len);

#ifdef __cplusplus
}
#endif

#endif

/* A track kit as a Studio project (formats/track_kit_paths.h): a whole clone of one of the CD's tracks, its flat sources in the workspace's
 * tracks/<id>/. Making one runs `tnfs-studio track kit` (studio/track_kit.h). */
#ifndef TNFS_EDITOR_TRACK_KIT_PROJECT_H
#define TNFS_EDITOR_TRACK_KIT_PROJECT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 1 when `dir` holds a track kit: its card and the first stage's road */
int track_kit_present(const char *dir);

/* 1 when a project of `tracks_dir` (a kit's card or a project.ini) has this stem */
int track_kit_stem_taken(const char *tracks_dir, const char *stem);

/* The stem of a new track kit of `id`, one no project in `tracks_dir` has. 0 when none is free. */
int track_kit_stem(const char *tracks_dir, const char *id, char *stem, size_t cap);

/* Makes <tracks_dir>/<id> from the CD track `from` (AL, CL or CY) in `cd`, with the port's light and masks in `port`; `dir` gets its
 * path. 0 with `why` filled, and nothing left, on failure. */
int track_kit_new(const char *cd, const char *port, const char *tracks_dir, const char *id, const char *name, const char *from, char *dir, size_t dir_cap,
                  char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif

#endif

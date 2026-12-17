/* The open project's own files, for the Files panel: what the author keeps (build/ and studio/ are Studio's own and are left out, as are hidden files). */
#ifndef TNFS_EDITOR_PROJECT_FILES_H
#define TNFS_EDITOR_PROJECT_FILES_H

#include "provenance.h"

#include <stddef.h>

enum { PROJECT_FILES_PATH = 256 };

typedef struct {
    char path[PROJECT_FILES_PATH];   /* relative to the project, '/' between parts */
    int depth;                       /* 0 for what lies in the project's folder itself */
    int is_dir;
} ProjectFile;

/* At most `cap` entries into `out`, depth first, each folder before what it holds, names in byte order. Returns how many there are in all (more than `cap` when the list was cut), -1 when
 * `dir` cannot be read. */
int project_files_list(const char *dir, ProjectFile *out, int cap);

/* 1 when the file may be handed to the system's program for it: pictures, sounds, texts and data by their ending. A project can be someone else's, and opening a program or a script runs it. */
int project_files_may_open(const char *path);

/* What the last Compare (app.h) says of the file at `path` of the project: `rows` its files that are the author's or changed, `cd` the paths of the CD's unchanged ones. NONE when it does not
 * name it (a file that is not in the mod, or no Compare). */
enum { PROJECT_ORIGIN_NONE, PROJECT_ORIGIN_YOURS, PROJECT_ORIGIN_CHANGED, PROJECT_ORIGIN_CD };
int project_files_origin(const ProvenanceRow *rows, size_t n, char (*const cd)[PROVENANCE_PATH], size_t cds, const char *path);

/* Puts the game's file `game` in place of `mine`, keeping what was there in `backup` (its folders are made; if a copy is
 * there already, in name.2.ext, name.3.ext...). 1, or 0 with `why` and `mine` as it was. */
int project_files_revert(const char *mine, const char *game, const char *backup, char *why, size_t why_cap);

#endif

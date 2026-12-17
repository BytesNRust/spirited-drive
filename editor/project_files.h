/* The open project's own files, for the Files panel: what the author keeps (build/ and studio/ are Studio's own and are left out, as are hidden files). */
#ifndef TNFS_EDITOR_PROJECT_FILES_H
#define TNFS_EDITOR_PROJECT_FILES_H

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

#endif

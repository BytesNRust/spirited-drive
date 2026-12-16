/* What project.c (the folder and project.ini) and project_trace.c (trace.json) share; nothing else includes it. */
#ifndef TNFS_TRACK_EDITOR_PROJECT_INTERNAL_H
#define TNFS_TRACK_EDITOR_PROJECT_INTERNAL_H
#include "project.h"

enum {
    DEFAULT_WIDTH = 40,
    PATH_MAX_LEN = 4096
};

char *project_read_text(const char *path, size_t *size, char *why, size_t why_cap);
/* `text` into `path` through a temporary file, then renamed: a write that fails leaves the old file as it was, not a short one */
int project_write_atomic(const char *path, const void *bytes, size_t size, char *why, size_t why_cap);
int project_parse_ini(const char *text, Project *p, char *why, size_t why_cap);
int project_write_text(const char *path, const char *text, char *why, size_t why_cap);

#endif

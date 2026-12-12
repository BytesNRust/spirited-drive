/* The zip of a kit car as a format 2 mod (Studio M4; docs/modding/mod-format.md): no file of the CD goes in it. A file the CD has as it is is only named in
 * files.ini, a changed one is named with the patch that makes it, and the player's own are in the zip whole. */
#ifndef TNFS_EDITOR_FORMAT2_H
#define TNFS_EDITOR_FORMAT2_H

#include "provenance.h"

enum { FORMAT2_NOTES_MAX = 200 };   /* the release notes, one line, in bytes */

/* The zip of `files` (mod.ini among them), by the table `t` of those files against the CD at `cd`: malloc'd into `*zip`. mod.ini is written with format=2,
 * `version` in place of its own (NULL keeps it) and `notes` (NULL or "" for none). 1, or 0 with `why`. */
int format2_zip(const FileSet *files, const ProvenanceTable *t, const char *cd, const char *version, const char *notes, uint8_t **zip, size_t *size, char *why,
                size_t why_cap);

/* 1 when `name`, a .zip in `build_dir`, is the zip to share of a package there: <id>-<version>.zip beside <id>.zip. */
int format2_is_shared(const char *build_dir, const char *name);

#endif

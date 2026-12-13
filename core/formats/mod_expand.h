/* A format 2 mod's zip made whole (docs/modding/mod-format.md): the files its files.ini lists are copied or patched from the player's CD, and the result is
 * a zip the installer checks and installs as it does a format 1 one (mod_check.h). Pure C: the CD is read through the caller. */
#ifndef TNFS_MOD_EXPAND_H
#define TNFS_MOD_EXPAND_H

#include "formats/cd_files.h"
#include "formats/mod_ini.h"

#include <stddef.h>
#include <stdint.h>

/* The file of the player's CD at `path` (relative, '/', any case), malloc'd, its size in `size`; NULL when the CD has no such file. */
typedef uint8_t *(*ModCdRead)(void *ctx, const char *path, size_t *size);

/* 1 and *out NULL when there is nothing to make (not a format 2 mod that lists files: install the zip as it is); 1 and *out a new zip (malloc'd, `out_size`)
 * with mod.ini at its root, the zip's own files and the listed ones; 0 with `why` for the player when the mod cannot be made. `read` NULL: there is no CD. */
int mod_expand(const uint8_t *zip, size_t size, ModCdRead read, void *ctx, uint8_t **out, size_t *out_size, char *why, size_t why_cap);

/* The check with no CD, for the catalogue's intake: everything that needs no byte of the CD. A format 2 mod's files.ini names only files of `table` with
 * their hashes, its patches are sound against them, and its own files pass the install's check; a format 1 mod gets the whole check. 1 with the card in
 * `info` and the number of files taken from the CD in `cd_files` (not 0: the check of the made mod is still to come), or 0 with `why`. */
int mod_check_no_cd(const uint8_t *zip, size_t size, const CdFile *table, int count, ModInfo *info, size_t *cd_files, char *why, size_t why_cap);

#endif

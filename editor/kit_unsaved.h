/* A whole track's unsaved changes, so that Save means on a clone what it means on a track made from scratch: the Studio writes the kit's files as it
 * edits them (the build and Drive read them), and keeps in <kit>/.unsaved/ what each held when last saved. Save drops the copies, Discard puts them
 * back. Changes made by other programs are not recorded. Pure C. */
#ifndef TNFS_EDITOR_KIT_UNSAVED_H
#define TNFS_EDITOR_KIT_UNSAVED_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIT_UNSAVED_DIR ".unsaved"

/* Called before the Studio writes or removes `path`, a file of a kit (the nearest folder above it with a mod.ini): keeps what it holds, or that there
 * was none, once until Save. 1 done, also for a path in no kit; 0 when the copy cannot be written. */
int kit_unsaved_keep(const char *path);

/* kit_unsaved_keep, then fsio_write_file (forced), fsio_write_atomic or fsio_remove */
int kit_unsaved_write(const char *path, const uint8_t *data, size_t size, int force, ExchangeError *err);
int kit_unsaved_write_atomic(const char *path, const uint8_t *data, size_t size, ExchangeError *err);
int kit_unsaved_remove(const char *path);
/* every file under the folder `dir` kept, then the folder removed */
int kit_unsaved_remove_tree(const char *dir);

/* grows with every write through this module (and a Discard): a reader of the kit's files asks again when it moved */
unsigned kit_unsaved_changes(void);

/* kit_unsaved_any read again only after a change through this module: cheap enough to ask every frame */
int kit_unsaved_pending(const char *kit);

/* 1 when a file of the kit differs from what was last saved */
int kit_unsaved_any(const char *kit);

/* Save: the files as they are now are the saved ones. */
void kit_unsaved_save(const char *kit);

/* Discard: the files as last saved. 0 when one cannot be written (its copy stays). */
int kit_unsaved_discard(const char *kit);

#ifdef __cplusplus
}
#endif

#endif

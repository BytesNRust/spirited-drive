/* A Studio project made from one track of the player's Need for Speed III disc: the disc's road as a circuit over the CD track `donor`, which gives its
 * ground and roadside. Laid out as an imported project (aw6_import.h) with source=nfs3, so My projects opens and builds it the same way. */
#ifndef TNFS_EDITOR_NFS3_IMPORT_H
#define TNFS_EDITOR_NFS3_IMPORT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Makes <tracks_dir>/nfs3-trk<number> from `disc`; `cd` is the folder of the CD's files. 0 with `why`, and nothing left, on failure (a project already
 * there is one). */
int nfs3_project_import(const char *disc, int number, const char *donor, const char *cd, const char *tracks_dir, char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif

#endif

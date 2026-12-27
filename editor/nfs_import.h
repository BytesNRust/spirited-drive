/* A Studio project made from one track of the player's Need for Speed III or II SE disc: the disc's road as a circuit over the CD track `donor`, which gives
 * its ground and roadside. Laid out as an imported project (aw6_import.h) with source=nfs3 or nfs2, so My projects opens and builds it the same way. */
#ifndef TNFS_EDITOR_NFS_IMPORT_H
#define TNFS_EDITOR_NFS_IMPORT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The disc's games: the number in "Need for Speed II / III", and High Stakes, its own disc given as the III folder. */
enum { NFS_II = 2, NFS_III = 3, NFS_HS = 4 };

/* The project's folder name: nfs3-trk002, nfs2-tr02, hs-park (`number`: a place in hs_disc_tracks' list). */
void nfs_project_id(int game, int number, char *id, size_t cap);

/* Makes <tracks_dir>/<id> from track `number` of `disc`; `cd` is the folder of the CD's files. 0 with `why`, and nothing left, on failure (a project
 * already there is one). `over` (NULL: not wanted) is 1 when the track came in and goes over itself. */
int nfs_project_import(int game, const char *disc, int number, const char *donor, const char *cd, const char *tracks_dir, int *over, char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif

#endif

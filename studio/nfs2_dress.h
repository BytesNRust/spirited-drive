/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ground of an NFS II or III track in its own pictures: the generated TRI's strips numbered (formats/track_dress.h) and the donor's FAMs rebuilt with the pictures
 * the .TRK's or .FRD's polygons show (formats/nfs2_art.h, read from the player's disc), under the donor's horizon, and what stands beside the road (formats/nfs2_objects.h): flat upright shapes
 * as scenery pictures, the others as scenery objects, as many as the game holds and the file takes. */
#ifndef TNFS_STUDIO_NFS2_DRESS_H
#define TNFS_STUDIO_NFS2_DRESS_H

#include "formats/nfs2_art.h"
#include "formats/nfs3_frd.h"
#include "formats/nfs3_surface.h"
#include "studio/track_new.h"

typedef struct Nfs2Dress Nfs2Dress;

/* a track's land, looked up in the nodes' axes */
typedef struct {
    Nfs3Frd quads;
    Nfs3Surface *surface;   /* NULL: the disc has no land */
    const double *start;    /* the nodes' origin, in the disc's metres */
} DiscLand;

/* TrackGenGround's height over a DiscLand */
int disc_land_height(void *context, double x, double z, double near_y, double *y);

/* The dressing for track `number` of the disc, over its land (`quads`, `surface`; `start`: the nodes' origin in the disc's metres; all kept, not owned).
 * NULL with *absent 1 when the disc has no pictures for the track, NULL with err otherwise. */
Nfs2Dress *nfs2_dress_new(const char *disc, int number, const Nfs3Frd *quads, const Nfs3Surface *surface, const double *start, int *absent, ExchangeError *err);
/* The same for an NFS III track: the pictures are those of its .QFS the .FRD's textures name, the objects the .FRD's (formats/nfs3_objects.h). */
Nfs2Dress *nfs3_dress_new(const char *disc, int number, const Nfs3Frd *quads, const Nfs3Surface *surface, const double *start, int *absent, ExchangeError *err);
/* for each of the first `count` textures, `solid` 1 when its picture has no gaps (rock, ground: not a forest's wall) and `unseen` 1 when it is all but
 * gaps (a decal: not ground). All 0 without the pictures. */
void hs_dress_solid(const char *disc, const char *track, uint8_t *solid, uint8_t *unseen, int count);
/* The same for a High Stakes track (`track`: its folder): the pictures are those of its TR0.QFS, a quad's texture being its picture's name. No objects. */
Nfs2Dress *hs_dress_new(const char *disc, const char *track, const Nfs3Frd *quads, const Nfs3Surface *surface, const double *start, int *absent, ExchangeError *err);
/* the callbacks for track_new_ring; valid while `d` is */
TrackNewDress nfs2_dress_callbacks(Nfs2Dress *d);
void nfs2_dress_free(Nfs2Dress *d);

#endif

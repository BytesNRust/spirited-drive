/* tnfs-studio track new: a track described in text, built from the files of an existing one.
 *
 *   tnfs-studio track new LAYOUT --template SLOT --out DIR [--stem NAME] [--data DIR] [--force]
 *
 * LAYOUT is the text of formats/track_gen.h. The files of the track SLOT in the data root (default "original")
 * are the template: the TRI is rebuilt from the layout, the INFO and the FAMs (road textures, scenery objects)
 * are copied. DIR gets them laid out like the CD with the stem NAME (default: the slot's), ready for
 * `tnfs-studio slot replace track SLOT DIR --stem NAME --mods MODS`. Nothing is overwritten without --force. */
#ifndef TNFS_STUDIO_TRACK_NEW_H
#define TNFS_STUDIO_TRACK_NEW_H

#include "formats/exchange.h"
#include "formats/track_gen.h"

/* argv[0] is "track". 0 with `err` filled on failure. */
int track_command(int argc, char **argv, ExchangeError *err);

/* The donor's art replaced by another: `tri` rewrites the generated TRI in place (its texture numbers), then `fam` gives the file (malloc'd) for each FAM of the
 * donor, under the same name, and last `place` (NULL: nothing) writes what stands beside the road, knowing what the art holds. 0 with err stops the piece. */
typedef struct {
    int (*tri)(void *context, uint8_t *tri, size_t size, ExchangeError *err);
    int (*fam)(void *context, const uint8_t *donor, size_t donor_size, uint8_t **out, size_t *out_size, ExchangeError *err);
    int (*place)(void *context, uint8_t **tri, size_t *size, ExchangeError *err);   /* may widen the file (track_scenery_room) */
    void *context;
    /* NULL: none; else the track's light file (malloc'd text, NULL: nothing to say) from the finished TRI, written into a piece */
    char *(*light)(void *context, const uint8_t *tri, size_t size, const char *stem);
    /* NULL: the donor's sky; else the donor's <stem>INFO file as `fam` does a FAM */
    int (*info)(void *context, const uint8_t *donor, size_t donor_size, uint8_t **out, size_t *out_size, ExchangeError *err);
} TrackNewDress;

/* A circuit piece from nodes (formats/track_gen.h's ring) over the track SLOT of the data root: `track new --piece` without a layout.
 * `speeds`: 3 bytes a segment for the computer drivers, over the donor's. `ground`: the land beside the road, in the nodes' axes (NULL: the donor's).
 * `dress`: the art in place of the donor's (NULL: the donor's). */
int track_new_ring(const TrackGenNode *nodes, int count, const uint8_t *speeds, const TrackGenGround *ground, const TrackNewDress *dress, const char *slot, const char *data, const char *stem, const char *id, const char *name,
                   const char *out, int force, ExchangeError *err);

#endif

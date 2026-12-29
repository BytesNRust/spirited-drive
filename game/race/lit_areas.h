/* port (lit areas): the green marks of a track mask (track_mask.h): those texels keep their light at night. Their colours go to palette entries of their own (emissive: neither
 * darkened nor fogged), few for the whole track, and the texels are repainted to show them. */
#ifndef TNFS_LIT_AREAS_H
#define TNFS_LIT_AREAS_H

#include <stddef.h>
#include <stdint.h>

#include "game/race/track_art.h"

/* The most entries a track's lit areas take. */
enum { LIT_AREA_ENTRIES = 4 };

/* Adds to `count` (256 cells, one a palette index) the colours the marked texels of `pixels` show (`lit`: n bytes, 0 / 1). The see-through and shadow indices (0xFE, 0xFF) are none. */
void lit_areas_count(const uint8_t *pixels, const uint8_t *lit, size_t n, unsigned count[256]);

/* At most `max` of the counted colours to keep, into `picked`: the most shown first, then the one that is shown most and is furthest from those already picked (in `palette`, 768 bytes of RGB),
 * so two colours that read apart keep apart. Every counted colour gets in `nearest` the place in `picked` of the closest one. Returns how many were picked. */
int lit_areas_pick(const unsigned count[256], const uint8_t palette[768], int max, uint8_t picked[], uint8_t nearest[256]);

/* The marked texels of a counted colour are repainted `entry[nearest[colour]]`. Returns how many. */
size_t lit_areas_paint(uint8_t *pixels, const uint8_t *lit, size_t n, const unsigned count[256], const uint8_t nearest[256], const uint8_t entry[]);

/* The lit areas of the track's masks (track_mask.h: track_lit_for) over `art`: their colours, read from `palette`, go to at most LIT_AREA_ENTRIES of `entry` (the caller's, which it
 * keeps from darkening), `palette` gets the colours there, and the marked texels of every variant of a slot and of the scenery boards are repainted. Returns the texels painted;
 * `*used` (may be NULL) how many entries took a colour, the first ones of `entry`. */
size_t lit_areas_apply(TrackArt *art, uint8_t palette[768], const uint8_t entry[LIT_AREA_ENTRIES], int *used);

#endif

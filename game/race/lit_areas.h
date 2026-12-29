/* port (lit areas): the green marks of a track mask (track_mask.h): those texels keep their light at night. Their colours go to palette entries of their own (emissive: neither
 * darkened nor fogged), few for the whole track, and the texels are repainted to show them. */
#ifndef TNFS_LIT_AREAS_H
#define TNFS_LIT_AREAS_H

#include <stddef.h>
#include <stdint.h>

#include "game/race/track_art.h"

/* The most entries a track's lit areas take. */
enum { LIT_AREA_ENTRIES = 4 };

/* A lit texel's colour is a key: 0 to 0xFD its palette index, 256 and on one of the colour layer's (LitColours). */
enum { LIT_EXTRA = 64, LIT_KEYS = 256 + LIT_EXTRA };

/* Every key's RGB: the track's palette in the first 768 bytes, then the colour layers' `extra` colours. */
typedef struct {
    uint8_t rgb[LIT_KEYS * 3];
    int extra;
} LitColours;

/* The key of a texel showing `pixel`, `colour` its 4 bytes of the colour layer or NULL: an opaque one is added to `c` unless one near it is there (with LIT_EXTRA taken, the nearest).
 * -1 for the see-through and shadow indices (0xFE, 0xFF), which are never lit. */
int lit_areas_key(LitColours *c, uint8_t pixel, const uint8_t *colour);

/* Adds to `count` (one cell a key) the colours the marked texels of `pixels` show (`lit`: n bytes, 0 / 1; `colour`: n x 4, may be NULL). */
void lit_areas_count(const uint8_t *pixels, const uint8_t *lit, const uint8_t *colour, size_t n, LitColours *c, unsigned count[LIT_KEYS]);

/* At most `max` of the counted keys to keep, into `picked`: the most shown first, then the one that is shown most and is furthest from those already picked,
 * so two colours that read apart keep apart. Every counted key gets in `nearest` the place in `picked` of the closest one. Returns how many were picked. */
int lit_areas_pick(const unsigned count[LIT_KEYS], const LitColours *c, int max, uint16_t picked[], uint8_t nearest[LIT_KEYS]);

/* The marked texels of a counted key are repainted `entry[nearest[key]]`. Returns how many. */
size_t lit_areas_paint(uint8_t *pixels, const uint8_t *lit, const uint8_t *colour, size_t n, LitColours *c, const unsigned count[LIT_KEYS], const uint8_t nearest[LIT_KEYS], const uint8_t entry[]);

/* The lit areas of the track's masks (track_mask.h: track_lit_for) over `art`: their colours, read from `palette`, go to at most LIT_AREA_ENTRIES of `entry` (the caller's, which it
 * keeps from darkening), `palette` gets the colours there, and the marked texels of every variant of a slot and of the scenery boards are repainted. Returns the texels painted;
 * `*used` (may be NULL) how many entries took a colour, the first ones of `entry`. */
size_t lit_areas_apply(TrackArt *art, uint8_t palette[768], const uint8_t entry[LIT_AREA_ENTRIES], int *used);

#endif

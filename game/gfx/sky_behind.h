/* port (generated sky): the generated sky is not in the 8-bit frame: its pixels hold a marker index and the sky's 32-bit words are shown there (gen_sky_under).
 * A draw that reads the pixel below (smoke, dust, a lamp's halo, a shadow) would turn the marker into a colour and leave a black box; this is the one place
 * that says where the sky is, so such a draw acts on the sky's word and keeps the marker. */
#ifndef TNFS_SKY_BEHIND_H
#define TNFS_SKY_BEHIND_H

#include <stdint.h>

typedef struct {
    uint32_t *sky;            /* 0xRRGGBB, `width` words a row, the frame's own pixel places */
    int width;
    const uint8_t *palette;   /* the frame's 256 RGB, 8 bits */
    int marker;               /* the frame's */
    int mirror_marker;        /* the rear-view mirror's, its sky painted later: kept as it is; -1 none */
    int door_marker;          /* the door mirror's, the same */
    uint8_t black, white;     /* the darkest and the lightest colour: what a table makes of them is what it makes of the sky */
    const uint8_t *shown;     /* the 256 RGB as the screen has them: a halo's result is rounded to one of them (the markers' never), a mix (smoke, shadow) is not; NULL: the sum itself */
} SkyBehind;

/* The frame's sky, copied (the words, the palette and the shown colours are not); NULL: none, every draw as the original's. */
void sky_behind_set(const SkyBehind *under);
const SkyBehind *sky_behind(void);   /* NULL: none */

/* a mirror's marker: a draw leaves it as it is */
static inline int sky_behind_kept(const SkyBehind *under, int index) { return index == under->mirror_marker || index == under->door_marker; }

/* A light added to a word of the sky: the palette's colour `lit` less its black, each channel held at 255. */
void sky_behind_add(uint32_t *word, int lit);
/* A blend table's effect on a word of the sky, from the table's entries for black and for white. */
void sky_behind_mix(uint32_t *word, int on_black, int on_white);

#endif

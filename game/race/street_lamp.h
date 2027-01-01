/* port (night, headlight_beams): the street lamps. A lamp post is one scenery board (a sprite of a post with its arm), placed many times along the track; its lens is
 * what is painted yellow in the board's mask (lamp_boards.h). At night the lens is
 * drawn in an entry of its own the tint leaves alone, and a flare (a warm halo of dithered texels under the lens, on the sprite's transparent texels) is
 * painted round it. The entries are the lamp pool's (drive_light.c); no console data is used. */
#ifndef TNFS_STREET_LAMP_H
#define TNFS_STREET_LAMP_H

#include "formats/tri.h"

#include <stddef.h>
#include <stdint.h>

enum { STREET_LAMP_ENTRIES = 3 };   /* palette entries it needs: the lens, the halo's core and its outer rim */

typedef struct {
    int scenery;                          /* the board: TrackArt.scenery[scenery]; a descriptor's resource_id / 4 names it, so the placements of the board are the lamps */
    int width, height;                    /* its size, to be sure it is the one */
    int lens_rect[4];                     /* x0, y0, x1, y1 inclusive: every opaque texel in it is the lens (the board's colours are its own palette's, matched to the race's) */
    int halo_x, halo_y;                   /* the halo's centre */
    int core, rim;                        /* its radii, in texels */
    uint8_t transparent;                  /* the board's transparent entry */
    int halo_around;                      /* 1: the halo goes round the lens (a bulb hanging at the board's foot), 0 only under it */
    const uint8_t *lens;                  /* NULL: every opaque texel of lens_rect; else width x height bytes, only its marked ones (lamp_boards.h) */
    int day;                              /* 1: lit by day too, with the light effects */
} StreetLamp;

enum { STREET_LAMPS_MAX = 8 };   /* the lamps a track may have */

/* The nodes of the lamp posts among `scenery` (the track's placements, `descriptors` the descriptors they index): those whose descriptor is a bitmap (type 4 or 6)
 * of the lamp's board (the descriptor's resource id / 4 is `scenery`), in the file's order (a node may repeat). Up to `max`, their count; the made night's pools (terrain_light_make_lit) go there. */
size_t street_lamp_nodes(const StreetLamp *lamp, const TriDescriptor *descriptors, uint32_t descriptor_count, const TriScenery *scenery, uint32_t scenery_count, uint32_t *out,
                         size_t max);

/* The nodes of all of a track's lamp boards (`lamps`, `lamp_count` of them, as track_board_lamps gives): a board named by two entries (TR7's truss has two
 * bulbs on the one board) counts once, so its placements are not doubled. Up to `max`, their count. */
size_t street_lamps_nodes(const StreetLamp *lamps, int lamp_count, const TriDescriptor *descriptors, uint32_t descriptor_count, const TriScenery *scenery,
                          uint32_t scenery_count, uint32_t *out, size_t max);

/* Keeps the lamps lit by day too, in their order; returns how many. */
int street_lamps_by_day(StreetLamp *lamps, int count);

typedef struct {
    size_t lens;   /* texels turned to the lens entry */
    size_t halo;   /* transparent texels turned to a halo entry */
} StreetLampPaint;

/* Paints the board's `pixels` (width x height palette indices) for the night: the lens texels in entry[0], the transparent texels within the core in entry[1]
 * (a checker, half of them) and within the rim in entry[2] (every fourth). Nothing else changes; painting again changes nothing. Zero counts when the
 * board is not the lamp's size. */
StreetLampPaint street_lamp_paint(const StreetLamp *lamp, uint8_t *pixels, int width, int height, const uint8_t entry[STREET_LAMP_ENTRIES]);

/* The same by day: the lens, and the glow's core only (the checker round it), no outer rim: a bulb on in the daylight, not a halo in the dark. */
StreetLampPaint street_lamp_paint_day(const StreetLamp *lamp, uint8_t *pixels, int width, int height, const uint8_t entry[STREET_LAMP_ENTRIES]);

#endif

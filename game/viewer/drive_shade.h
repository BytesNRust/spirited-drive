/* port (tunnel texture gain): the race's side of track_shade.h: the lines of the track light file, applied to the art and the track once the light is made. */
#ifndef DRIVE_SHADE_H
#define DRIVE_SHADE_H

#include "core/formats/tri.h"
#include "race/track_art.h"
#include "race/track_light_file.h"
#include "race/track_node_light.h"

/* the light just made: its file's lines (engine 2's own file), or NULL */
void drive_shade_set_lines(const TrackLightArt *lines);
/* once the light is made and the race's palette is built: repoints the tunnels' segments of `tri` (its bytes are written) to lighter copies in `art`.
 * Again for the same art: the copies there are freed and made from the painted textures; the view must forget the track after it, its caches hold their bitmaps */
void drive_shade_apply(TrackArt *art, const Tri *tri, const TrackNodeLight *made, const uint8_t keep[256], const char *track);
/* the file's light is being made again: the track's own texture bytes while it reads them (1), the copies' again after (0) */
void drive_shade_suspend(int suspend);
/* other bytes are in the track now (the live view's edited one): the painted textures kept are not its own. The copies stay in the art until drive_shade_apply makes them again */
void drive_shade_track_replaced(void);
/* the track is being freed */
void drive_shade_forget(void);
/* the gain of the road at a node: a car there takes its light times this */
float drive_shade_gain(uint32_t node);

#endif

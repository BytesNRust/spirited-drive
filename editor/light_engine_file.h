/* The second light engine's own light file (track_light/<TRACK>.engine2.txt, game/race/track_light_track.h): made once from the track's file, then the player's to tune. The engine draws the tunnels'
 * textures lighter, so their Light and lamps fall by the same ratio and the inside keeps its look. Pure C, no window, no file access. */
#ifndef TNFS_EDITOR_LIGHT_ENGINE_FILE_H
#define TNFS_EDITOR_LIGHT_ENGINE_FILE_H

#include "light_track.h"

#include <stddef.h>

/* Lowers the tunnels of `f` by their ratio, in every time that has a block. Returns the tunnels lowered (0: nothing changed), -1 with `why` when a line is refused (`f` is then as it was). */
int light_engine_file_convert(LightTrack *f, char *why, size_t cap);

#endif

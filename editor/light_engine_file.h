/* The second light engine's own light file (track_light/<TRACK>.engine2.txt, game/race/track_light_track.h): made once from the track's file, then the player's to tune. The engine draws the tunnels'
 * textures lighter, so their Light and lamps fall by the same ratio and the inside keeps its look; the textures still
 * too dark get a `texture_gain` line, and the open galleries stay `as_painted`. Pure C, no window, no file access. */
#ifndef TNFS_EDITOR_LIGHT_ENGINE_FILE_H
#define TNFS_EDITOR_LIGHT_ENGINE_FILE_H

#include "light_track.h"

#include <stddef.h>

/* Writes the track's `texture_gain` and `as_painted` lines that `f` does not have, then lowers its tunnels (not the painted ones) by their ratio,
 * in every time that has a block. Returns the tunnels lowered (0: nothing changed), -1 with `why` when a line is refused (`f` is then as it was). */
int light_engine_file_convert(LightTrack *f, char *why, size_t cap);

/* The engine Studio's Live view, Drive and photo are told (TNFS_LIGHT_ENGINE): 1 or 2, 0 to say nothing (the switch is not shown). Kept for the session. */
void light_engine_pref_set(int engine);
int light_engine_pref(void);
/* "TNFS_LIGHT_ENGINE=N" for the engine chosen, NULL with none */
char *light_engine_pref_env(void);

#endif

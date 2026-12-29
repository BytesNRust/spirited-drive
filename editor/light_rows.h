/* The light rows of a track in the Track light window (light_track.h's `rows FROM TO p0..p10` lines): the hand override of the rows the game makes, a node's cell at a time, and the rows the
 * game made, read from the file it dumps (TNFS_LIGHT_ROWS_BEFORE, game/viewer/drive_light.c). Pure C, no window. */
#ifndef TNFS_EDITOR_LIGHT_ROWS_H
#define TNFS_EDITOR_LIGHT_ROWS_H

#include "light_track.h"

#include <stddef.h>

/* The index of the `rows` line in force at `node` in `time` (the last one that writes it), -1 when none. */
int light_rows_line(const LightTrack *f, int time, unsigned node);

/* Writes `value` in point `point` (0..LT_POINTS-1) of the node: the node's own `rows N N` line is changed when it is the one in force, else one is added with all the values: those of the
 * line in force, or `made` (LT_POINTS values, NULL when not known: then only a covered node can be edited). 1, or 0 with `why`, the file as it was. */
int light_rows_set_value(LightTrack *f, int time, unsigned node, int point, unsigned value, const unsigned char *made, char *why, size_t cap);

/* Takes off every `rows` line of `time` that writes the node (a range goes whole). The number of lines removed, -1 with `why` when a removal was refused. */
int light_rows_revert(LightTrack *f, int time, unsigned node, char *why, size_t cap);

/* The game's dump (`node N p0 .. p10 T` a line) into `out` (nodes * LT_POINTS bytes). 1 when every node of the track is there, else 0 and `out` is not to be used. A first line `time L`
 * says the rows' time of day: 0 when it is not `letter`'s (a dump of the time before, the light not yet made again). */
int light_rows_read_dump(const char *path, unsigned nodes, char letter, unsigned char *out);

#endif

/* The race's sky: 0043a370 on SIMDATA/MISC/<name>INFO under the data root, and the time of day's tint. */
#ifndef TNFS_TRACK_SKY_H
#define TNFS_TRACK_SKY_H

#include "game/race/race_palette.h"
#include "game/race/track_info.h"

/* `info` and `tint` for the track `name` at the time of day (004fa0ec), 640 x 480. */
void track_sky_load(TrackInfo *info, RacePaletteTint *tint, const char *data_root, const char *name, int time_of_day);

#endif

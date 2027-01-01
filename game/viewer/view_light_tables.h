/* the light's tables made again when the palette or tint moved (view_light_tables.c); ported_view.c calls these */
#ifndef TNFS_VIEW_LIGHT_TABLES_H
#define TNFS_VIEW_LIGHT_TABLES_H

#include "viewer/view_shared.h"

#include <stdint.h>

void light_tables_time(void);   /* the hour's tint, for what sums or takes back its light: before the nodes are lit again */
void light_tables_prepare(const TrackArt *art);
/* race load: make the first frames' tables now (base, tones, lamps) so the first draw does not pay for them; draws nothing */
void light_tables_prime(const TrackArt *art);
/* at the race's load: the sky's smoothing tables for the storm's 16 flash levels, made now (horizon_smooth_prime) so the first flashes' frames do not search them. Nothing unless the race is a storm with the console version sky */
void storm_flash_prime(const TrackArt *art);
#endif

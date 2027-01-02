/* port (engine 2): the shade tables of what lies on the world (the cars' shadows, the skid marks, the objects' shadow texels) matched as the light's tables are (modern_tables_as_shown): with the exe's table, made by plain
 * distance, a grey road's shade could be a violet or a teal of the cars'. All NULL while that matching is off (engine 1): the exe's table is then the one to use. */
#ifndef TNFS_SHADE_SHOWN_H
#define TNFS_SHADE_SHOWN_H

#include <stdint.h>

/* each entry of `palette` at the exe's shade (hud_colours.h's HUD_SHADE_SCALE). Kept until the palette, the tint or the usable entries change. */
const uint8_t *shade_shown(const uint8_t palette[768]);

/* half way from each entry to its shade in `full`. `seen`: `palette` has the tint in it already (drive_light_palette's), so the colours are compared as they are. */
const uint8_t *shade_shown_half(const uint8_t palette[768], const uint8_t full[256], int seen);

#endif

/* port (added tracks): the pause menu's map (race_menu.c) of a track that has none on the CD, drawn from its TRI: the road as a line, a dot
 * at the start (and at the finish of a stage). The CD's nine tracks keep their picture. */
#ifndef TNFS_PAUSE_MAP_H
#define TNFS_PAUSE_MAP_H

#include "formats/tri.h"
#include "game/race/race_menu.h"

#include <stddef.h>
#include <stdint.h>

/* the map's place on the 640 x 480 menu, where the CD's pictures stand */
enum { PAUSE_MAP_X = 312, PAUSE_MAP_Y = 21, PAUSE_MAP_W = 300, PAUSE_MAP_H = 427 };

/* a point for each segment (node / 4, as race_menu.c places the cars): screen x, and screen y negated, as RaceMenuMap stores them */
typedef struct {
    int16_t points[RACE_MENU_POINTS][2];
    RaceMenuMap map;   /* divisor 1, pointing at `points` */
} PauseMap;

/* the TRI's road fitted to the box (east right, north up; `mirrored`: x turned over); 0 when the TRI has no road to draw */
int pause_map_layout(PauseMap *out, const Tri *tri, int mirrored);

/* the picture as a shape bank of one shape, "0000", placed on the box, in the colours of the menu art's "!pal" (`art`, `art_size`).
 * malloc'd; 0 when the art has no palette or there is no memory */
int pause_map_bank(const PauseMap *map, int circuit, const uint8_t *art, size_t art_size, uint8_t **bank, size_t *size);

#endif

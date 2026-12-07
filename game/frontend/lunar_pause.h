/* port (dep59 Lunar, 0.15.1): the race's pause menu on Lunar Springs. The CD has no map of the moon's track: the menu loads Rusty
 * Springs' (check/LOOP1.QFS), drawn in the pause art's palette (check/PAUSE.FSH), so it showed the desert's oranges. Lunar's map is
 * the same one in greys, its red racing line kept, as Lunar's track screen (lunar_art.h) has it.
 * The pause art and the map share one palette, and the map's colours are also the art's: so the greys go in the palette entries no
 * picture of the pause art uses (a ramp from black to white), and every pixel of the map is made the grey of its brightness, but for
 * the red of the racing line where the art keeps that red. */
#ifndef TNFS_LUNAR_PAUSE_H
#define TNFS_LUNAR_PAUSE_H

#include <stddef.h>
#include <stdint.h>

enum {
    LUNAR_PAUSE_MIN_GREYS = 16   /* fewer free entries than this: nothing changed (a mod's art that uses them all) */
};

/* `pause` (pause.fsh's bank, `pause_size` bytes) and `map` (the track's map bank, `map_size` bytes), both as read (decompressed): the
 * pause art's "!pal" given the ramp of greys in its unused entries and the map's "0000" made grey. 1 when done; 0 with both
 * untouched when either is not a bank the game reads, has no "!pal" / "0000" of 8-bit pixels, or the palette has too few free entries. */
int lunar_pause_grey(uint8_t *pause, size_t pause_size, uint8_t *map, size_t map_size);

#endif

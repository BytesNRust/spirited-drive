/* The wiper lines of a car's wide dash text (dash_wide/<CAR>.txt), for the game and the Studio: "wiper=PX PY RX RY TX TY", one per blade: the pivot, the
 * tip at rest and the tip at the top of the sweep, in the wide art's pixels (formats/wide_dash.h). Pure. */
#ifndef TNFS_WIPER_POINTS_H
#define TNFS_WIPER_POINTS_H

#include <stddef.h>

enum { WIPER_LINES = 2 };

typedef struct { float px, py, rx, ry, tx, ty; } WiperPoints;

/* how many whole lines `text` has, at most WIPER_LINES, into `out` */
int wiper_points_read(const char *text, size_t size, WiperPoints out[WIPER_LINES]);

/* `text` with its wiper lines, whole or not, replaced by those of `points` (count 0: none left): malloc'd, its length into `out_size`; NULL out of memory */
char *wiper_points_write(const char *text, size_t size, const WiperPoints *points, int count, size_t *out_size);

#endif

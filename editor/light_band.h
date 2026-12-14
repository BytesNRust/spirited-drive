/* The light band of the Track light window: the light of every node's 11 points as the track's light file leaves the game's made rows (its `rows` lines, then its `brightness` lines, then its `paint` offsets, in file
 * order, as the game applies them; not the tunnel looks, tones or lamps), and the view over it: which node is at the left edge and how wide a node is. Pure C, no window. */
#ifndef TNFS_EDITOR_LIGHT_BAND_H
#define TNFS_EDITOR_LIGHT_BAND_H

#include "light_track.h"

enum { LIGHT_BAND_ROWS = 1, LIGHT_BAND_BRIGHTNESS = 2, LIGHT_BAND_PAINT = 4 };   /* the marks of a cell: which kind of line wrote it */

/* the band's rows from the top, by point: 10 9 8 7 6 C 1 2 3 4 5, as the road from left to right */
extern const int light_band_row_point[LT_POINTS];

/* `made` is nodes * LT_POINTS bytes (light_photo_made_rows); `out` and `marks` are as big. */
void light_band_cells(const LightTrack *f, int time, const unsigned char *made, unsigned nodes, unsigned char *out, unsigned char *marks);
/* the same without the paint lines: what the paint is added to */
void light_band_base(const LightTrack *f, int time, const unsigned char *made, unsigned nodes, unsigned char *out, unsigned char *marks);

#define LIGHT_BAND_MAX_PX 48.0   /* the widest a node is drawn */

typedef struct {
    double first;   /* the node at the left edge, a fraction of it off the screen */
    double px;      /* the width of a node in pixels */
} LightBandView;

/* the whole track in `width` pixels */
void light_band_whole(LightBandView *v, unsigned nodes, double width);
/* `factor` times wider nodes, the node under `at` (pixels from the left edge) staying there; never narrower than the whole track, never wider than LIGHT_BAND_MAX_PX */
void light_band_zoom(LightBandView *v, double at, double factor, unsigned nodes, double width);
/* the track moved `dx` pixels to the right (a drag), never past either end */
void light_band_pan(LightBandView *v, double dx, unsigned nodes, double width);
/* keeps the view inside the track after the window's width or the road changed */
void light_band_fit(LightBandView *v, unsigned nodes, double width);
/* the node drawn `at` pixels from the left edge */
unsigned light_band_node_at(const LightBandView *v, double at, unsigned nodes);
/* the frame over pixels `left`..`right`, widened about its middle to `min` so that it is seen, and kept within `lo`..`hi` */
void light_band_frame(double left, double right, double min, double lo, double hi, double *a, double *b);
/* the nodes between two numbers of the ruler: 1, 5, 10, 50, 100, 500 or 1000, the first that leaves `room` pixels between them */
unsigned light_band_step(double px, double room);

#endif

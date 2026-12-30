/* EA's flat-colour polygon and line fill (NFS_WIN.EXE 0048434e, 00484377,
 * 00484389 and 00484254), used by the race for 2D overlays and, through
 * 004a3390, for 3D objects drawn with one colour per polygon.
 *
 * Points are int32 pixel coordinates, (x, y) per point. The clip rectangle is
 * the game's: left and top inclusive, right and bottom exclusive (004c78bc,
 * 004c78c0, 004c78c4, 004c78c8), carried by QuadTarget like the quad mapper.
 * Only the low byte of a colour is drawn: these are 8-bit surfaces.
 *
 * The scan converter keeps one left and one right x per row in tables of
 * FLAT_MAX_ROWS rows (the exe: 600), so clip_bottom must be at most that; an invalid target draws nothing.
 *
 * Quirks of the original that are kept: a polygon is not drawn when its
 * leftmost x is the last visible column (clip_right - 1), and its bottom row
 * is drawn (a polygon from y 10 to y 12 fills rows 10, 11 and 12). A polygon
 * with all points on one column is drawn as a line, one with all points on one
 * row is not drawn at all.
 *
 * 004a3390, the dispatcher that picks flat_line / flat_polygon by corner count
 * for 3D objects, is object_sink.c's flat().
 * port: 004a02d8's and its neighbours' 16-bit and 32-bit destination surfaces
 * are not ported: the game always runs at 640 x 480 x 8 (00477980). */
#ifndef TNFS_FLAT_H
#define TNFS_FLAT_H

#include "raster/quad.h"

#include <stdint.h>

enum { FLAT_MAX_ROWS = 1440 };  /* port: lifted from the exe's 600 for the render scale */

/* 0048434e (points through a pointer) and 00484389 (the same points passed
 * inline on the stack, which in C is the same call): fills the polygon through
 * `count` points in the given order. One point draws a one-pixel line. The
 * polygon should be convex; a concave one leaves rows the outline never
 * reaches at 0 (the original leaves whatever the stack held). Where the two
 * edges of a row cross, the original takes the whole run of the first edge
 * that falls outside the other, which is right for convex input only. */
void flat_polygon(const QuadTarget *target, uint32_t colour, int count, const int32_t *points);

/* 00484377: the same, but the second edge chain is merged into each row by
 * comparing every row on its own (a per-row min and max) instead of the
 * convex shortcut, so concave and self-crossing outlines draw their per-row
 * extent. Only the merge differs: the first chain, the clipping and the span
 * filler are shared. */
void flat_polygon_merge(const QuadTarget *target, uint32_t colour, int count,
                        const int32_t *points);

/* port: three indexes flat_polygon_shade leaves as they are, for the generated sky's markers; -1 none. Set between frames' draws, read by the band threads. */
void flat_shade_keep(int a, int b, int c);

/* 004827cf (points inline) and 00482794 (through a pointer), merge 0;
 * 004827b1 and 00482777, merge 1: all through 0048274c, the polygon of
 * flat_polygon / flat_polygon_merge with each pixel inside replaced by
 * remap[pixel] (0049f13c; the original's table is 004c6604) instead of
 * filled, x not clipped. One point, or all on one column, still draw
 * flat_polygon's line, in colour 0. */
void flat_polygon_shade(const QuadTarget *target, const uint8_t *remap, int count, const int32_t *points,
                        int merge);

/* 004829b0 for an 8-bit surface: a clipped w x h rectangle of one colour. */
void flat_fill_rect(const QuadTarget *target, int32_t x, int32_t y, int32_t w, int32_t h,
                    uint32_t colour);

/* 004827f0: the outline of the box with corners (x0, y0) and (x1, y1) in either
 * order, one pixel wide: four flat_fill_rect calls (top row, right column,
 * left column, bottom row). */
void flat_frame_rect(const QuadTarget *target, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                     uint32_t colour);

/* 00484254: a line from (x0, y0) to (x1, y1), both ends drawn. */
void flat_line(const QuadTarget *target, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
               uint32_t colour);

/* port (render bands): the same draws with the target's whole clip deciding every edge and span, and only the stores in
 * rows [top, bottom) kept: the rows a band owns (a clip narrowed to the band would change the arithmetic of the
 * edges, flat.c). Over a band's rows they paint what the plain draws paint there. */
void flat_polygon_rows(const QuadTarget *target, uint32_t colour, int count, const int32_t *points, int32_t top,
                       int32_t bottom);
void flat_polygon_shade_rows(const QuadTarget *target, const uint8_t *remap, int count, const int32_t *points,
                             int merge, int32_t top, int32_t bottom);
void flat_line_rows(const QuadTarget *target, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour,
                    int32_t top, int32_t bottom);

#endif

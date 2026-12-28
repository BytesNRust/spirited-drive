/* port (wipers, BYTES-482 prototype): a wiper made of the car's own drawings, projected onto the raked windscreen. Read from the player's folder alone, so a
 * game without the files keeps its two lines: <user folder>/dash_wide/<car>_wiper_side.png (the arm seen from its side, its right end the tip), <car>_wiper_top.png
 * (seen from above, may be absent) and in <car>.txt one or two lines "wiper=PX PY RX RY TX TY": the pivot, the tip at rest and the tip at the top, in the wide
 * art's pixels (1344 x 576, the original's 640 x 480 at 352, 96). Pure: geometry and raster, no game state. */
#ifndef TNFS_WIPER_ART_H
#define TNFS_WIPER_ART_H

#include "game/race/wiper.h"

#include <stddef.h>
#include <stdint.h>

enum { WIPER_ART_MOST_W = 1024, WIPER_ART_MOST_H = 256 };

typedef struct {
    int w, h;
    uint8_t *rgba;                  /* the file's, NULL: no drawing */
    uint8_t *index;                 /* each pixel's colour of the palette in use */
} WiperPicture;

typedef struct { float px, py, rx, ry, tx, ty; } WiperPoints;

typedef struct WiperArt {
    WiperPicture side, top;
    WiperPoints at[WIPER_BLADES];   /* in the frame's pixels (wiper_art_place) */
    int count;
    float ox, oy;   /* the frame's offset from the 4:3 one: (width - 640) / 2 and the drop */
    uint8_t palette[768];
    int made;                       /* 1: the pictures' `index` is of `palette` */
} WiperArt;

/* The "wiper=" lines with six numbers, up to WIPER_BLADES; their count. */
int wiper_art_points_read(const char *text, size_t size, WiperPoints out[WIPER_BLADES]);
/* A PNG's bytes (RGB or RGBA) into `p`; 0 when it is none, too large or out of memory. */
int wiper_art_picture(WiperPicture *p, const uint8_t *data, size_t size);
void wiper_art_free(WiperArt *a);
/* The points of the art's pixels as the frame `width` wide shows them, `drop` lines low. */
void wiper_art_place(WiperArt *a, const WiperPoints *points, int count, int width, int drop);
/* Blade `i` as the drops and the marks on the lens see it, in the frame's pixels: unseen (never drawn as a line). */
void wiper_art_blade(const WiperArt *a, int i, WiperBlade *out);
/* The blades at `fraction` of the sweep (0 parked .. 1 at the top) over the 3D in the box of `pixels`, on the glass of `w` only. Parked, a pixel takes the drawing's
 * pixel under its middle, with no smoothing; sweeping, two by two samples keep the thin lines whole. `usable` marks the palette's colours it may take. */
void wiper_art_draw(WiperArt *a, uint8_t *pixels, int32_t pitch, const int32_t box[4], const WiperPass *w, float fraction, const uint8_t palette[768], const uint8_t usable[256]);

#endif

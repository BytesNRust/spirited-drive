/* SPIKE (not for release): a wiper made of two flat drawings, projected onto the raked windscreen. Env only: TNFS_WIPER_ART=<folder with top.pgm and profile.pgm>,
 * TNFS_WIPER_POINTS="px,py,rx,ry,tx,ty,f,cy" (pivot, tip at rest, tip at the top, in the frame's 480-line coordinates; focal length and the horizon's row). */
#ifndef TNFS_WIPER_ART_H
#define TNFS_WIPER_ART_H

#include "game/race/wiper.h"

/* 1 when the spike is switched on and its files were read */
int wiper_art_active(void);

/* the arm at the sweep's fraction, on the glass of `w` only, over the 3D in the box */
void wiper_art_draw(uint8_t *pixels, int32_t pitch, const int32_t box[4], const WiperPass *w, uint32_t tick, const uint8_t palette[768]);

#endif

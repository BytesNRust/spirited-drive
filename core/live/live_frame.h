/* port (live view): the block `tnfs --live` and Studio share. Two slots of RGB24 pixels: the game fills the one that does not hold the last frame,
 * then publishes it, so the reader never waits and never sees half a frame. */
#ifndef TNFS_LIVE_FRAME_H
#define TNFS_LIVE_FRAME_H

#include <stddef.h>
#include <stdint.h>

enum { LIVE_FRAME_W = 2048, LIVE_FRAME_H = 1200 };   /* a frame at most */

size_t live_frame_bytes(void);
/* an empty block: no frame yet (its creator's) */
void live_frame_init(void *block);
/* the writer: the free slot's pixels (w * h * 3 bytes, rows top down), NULL when the size is not a frame's; then publish */
uint8_t *live_frame_begin(void *block, int w, int h);
void live_frame_publish(void *block);
/* the reader: 1 with a frame newer than `*seen` copied into rgb and `*seen` moved to it; 0 when there is none, it does not fit in `cap`, or the
 * writer got to it during the copy (the next call has a newer one) */
int live_frame_read(const void *block, uint32_t *seen, uint8_t *rgb, size_t cap, int *w, int *h);

#endif

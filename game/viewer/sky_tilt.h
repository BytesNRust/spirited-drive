/* port (the sky): the sky turned with a banked road. The flat horizon and the generated sky are drawn level on the line of the horizon's point; here their
 * columns are moved up or down to the slope the camera's roll gives that line. */
#ifndef GAME_VIEWER_SKY_TILT_H
#define GAME_VIEWER_SKY_TILT_H

#include <stddef.h>
#include <stdint.h>

#include "game/race/view.h"

/* offs[x], rows the horizon at column x stands below the row of the horizon's point, for x in [0, width); returns the largest |offs|. All 0 without a roll */
int sky_tilt_offsets(const View *view, int world_shift, int32_t yaw, int32_t roll, const int32_t matrix[9], int width, int *offs);
/* moves each column of the box (x0, y0, x1, y1) down by offs[x], in place; the rows that come in from outside the box repeat its edge row */
void sky_tilt_bytes(uint8_t *pixels, int pitch, const int32_t box[4], const int *offs);
/* out(x, y) = level(x, y - offs[x]) for a picture `width` x `height`; `level` points at its row 0 and has `margin` rows more above and below */
void sky_tilt_words(const uint32_t *level, int width, int height, int margin, const int *offs, uint32_t *out);

#endif

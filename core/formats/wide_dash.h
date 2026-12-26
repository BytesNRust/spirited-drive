/* A car's wide dashboard picture, both ends (docs/modding/car-model.md, "A wide dashboard picture"): the template an artist or an
 * image generator starts from, made from the car's own dashboard bank, and the finished picture made ready for the game. */
#ifndef TNFS_WIDE_DASH_H
#define TNFS_WIDE_DASH_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

/* The picture and where the original's 640 x 480 frame sits in it (game/viewer/dash_wide.h) */
enum { WIDE_DASH_W = 1344, WIDE_DASH_H = 576, WIDE_DASH_X = 352, WIDE_DASH_Y = 96 };

/* The car's own dashboard screen of the bank `fsh` in its palette: 640 x 480 RGBA into `rgba`, see-through pixels 0. 1 when the bank has one; 0 with `err`. */
int wide_dash_screen(const uint8_t *fsh, size_t len, uint8_t *rgba, ExchangeError *err);

/* The template of the dashboard bank `fsh` (its `dash` screen, coloured by its `!pal`): a PNG (malloc'd) of the screen in the
 * frame's place, clear where the screen is see-through and all around it. 0 with the reason in `err`. */
int wide_dash_template(const uint8_t *fsh, size_t len, uint8_t **png, size_t *png_len, ExchangeError *err);

/* The mirror's box of the bank `fsh` (the dash's points 0 and 1) with the housing round it, x0, y0, x1, y1 in the frame: what the
 * wide view takes from the screen when it moves the mirror. 0 with none. */
int wide_dash_mirror_box(const uint8_t *fsh, size_t len, int box[4]);

/* The finished picture `png` as the game's art (`*out`, malloc'd): a picture with no clear pixel has its flat green made glass;
 * the frame's place is blanked but for the join at its sides and top (the game shows the car's own screen there); no clear pixel
 * keeps a colour. `behind` (x0, y0, x1, y1 in the 640 x 480 frame, or NULL) is a part of the frame's place the picture keeps as
 * it is: what shows where the wide view takes the mirror from. `mirror` gets the art's `.txt` line for the rear view mirror, "" when the picture has no green glass there.
 * 0 with the reason in `err`: not a PNG, or not 1344 x 576. */
int wide_dash_apply(const uint8_t *png, size_t len, const int behind[4], uint8_t **out, size_t *out_len, char mirror[40], ExchangeError *err);

#endif

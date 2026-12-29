/* port (Restomod, BYTES-505): the Dash view mirrors row and the door mirrors of the wide dash. <art folder>/<STEM>_doors.png (1344 x 576, only the mirror's own
 * pixels) is laid on the car's art; <STEM>_doorglass.png shapes the glass (alpha) and gives its picture without a reflection (colour). A car without
 * them keeps today's dash. */
#ifndef DOOR_MIRROR_H
#define DOOR_MIRROR_H

#include "game/viewer/dash_wide.h"
#include "game/viewer/drive_mirror.h"

#include <stdint.h>

int door_mirror_hidden(void);        /* Mirrors: Hidden, no mirror at all (the row read once a race) */
/* Hidden: the dash's inside mirror (the picture's place x, y, w x h, its frame and stalk) gives way to what was under the dash. keep: before the
 * dash is drawn on `target`; remove: after it. */
void door_mirror_keep(const QuadTarget *target);
void door_mirror_remove_inside(const QuadTarget *target, int32_t x, int32_t y, int32_t w, int32_t h);
void door_mirror_load(DashWide *art, const char *folder, const char *stem);   /* the car's files laid on `art`; none, or the row without door mirrors: nothing */
void door_mirror_render(const DriveMirrorWorld *world, int32_t mirror_count);   /* the reflection's picture, the race's mirror pass */
void door_mirror_draw(uint8_t *canvas, int width, int drop);   /* into the glass, on the composed wide frame */

#endif

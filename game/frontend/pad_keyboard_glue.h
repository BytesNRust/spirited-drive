/* port (pad-only play): what the screens' glue gives the on-screen pad keyboard (the name box's and the chat's): whether a pad was the last input, its
 * buttons, the clock, and the drawing on the original path (a shaded panel, a frame on the cell under the cursor, the box's own text style). */
#ifndef TNFS_PAD_KEYBOARD_GLUE_H
#define TNFS_PAD_KEYBOARD_GLUE_H

#include "game/frontend/pad_keyboard.h"

#include <stdint.h>

int pad_kb_glue_enabled(void);   /* Customize Spirited Drive's On-screen keyboard (port_extras.h's pad_keyboard) */
int pad_kb_glue_active(void *ctx);   /* a pad was the last input and the keyboard is switched on */
uint32_t pad_kb_glue_mask(void *ctx);   /* the first gamepad's, a PADKB_PAD_ mask */
uint32_t pad_kb_glue_now(void *ctx);
void pad_kb_glue_draw(void *ctx, const PadKb *kb);

#endif

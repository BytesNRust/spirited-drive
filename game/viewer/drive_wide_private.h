/* The wide screen's dash, shared by drive_wide.c and what was split from it (drive_wide_dump.c, drive_wide_wipers.c). */
#ifndef TNFS_DRIVE_WIDE_PRIVATE_H
#define TNFS_DRIVE_WIDE_PRIVATE_H

#include "viewer/drive_session.h"
#include "viewer/layer_compose.h"

#include <stdint.h>

extern const uint8_t *lit_palette;   /* drive_wide_set_palette's: the frame's palette, for what is lit */
int in_gauge(const Cockpit *k, int x, int y);
int in_dial(const Cockpit *k, int x, int y);
void dash_dump(const Cockpit *k, const uint8_t *art);
const uint8_t *blades_hidden(const uint8_t *frame);
const uint8_t *nose_classed(const uint8_t *shown);
const uint8_t *dash_art_layer(const Cockpit *k);
const uint8_t *dash_mask_now(void);
/* drive_wide_dash.c: before the frame's compose `c`: the wide dash art for it when there is one (screen_dash_extend), and its hook */
void drive_wide_dash_update(int in_car);
void drive_wide_dash_grab(uint8_t *out, int x, int y, int w, int h);   /* the art over a box of the frame (the map's back) */
int32_t drive_wide_dash_mirror_scale(int picture_w, int32_t scale);   /* `scale`, or the one that draws the picture at the .txt's width */
void drive_wide_dash_mirror(int mirror_w, ScreenPoint *at);           /* the mirror's place from the car's .txt, or `at` as it was */
void drive_wide_dash_frame(int in_car, LayerCompose *c);
void drive_wide_dash_classed(LayerCompose *c);   /* the same hook for the plane of classes */

#endif

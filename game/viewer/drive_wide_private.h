/* The wide screen's dash, shared by drive_wide.c and what was split from it (drive_wide_classes.c, drive_wide_dump.c, drive_wide_wipers.c). */
#ifndef TNFS_DRIVE_WIDE_PRIVATE_H
#define TNFS_DRIVE_WIDE_PRIVATE_H

#include "viewer/drive_session.h"
#include "viewer/layer_compose.h"

#include <stdint.h>

extern const uint8_t *lit_palette;   /* drive_wide_set_palette's: the frame's palette, for what is lit */
int in_gauge(const Cockpit *k, int x, int y);
int in_dial(const Cockpit *k, int x, int y);
void dash_dump(const Cockpit *k, const uint8_t *art);
const uint8_t *blades_hidden(const uint8_t *frame, int nose);   /* `nose`: it too, for the sweeping wipers */
const uint8_t *nose_classed(const uint8_t *shown);
const uint8_t *dash_art_layer(const Cockpit *k);
const uint8_t *dash_mask_now(void);
int drive_wide_lit_pixel(uint8_t v);   /* drive_wide_classes.c: a colour bright enough to be a lit dial mark */
/* drive_wide_dash.c: before the frame's compose `c`: the wide dash art for it when there is one (screen_dash_extend), and its hook */
#include "game/viewer/dash_wide.h"
/* a 1344 x 576 RGBA picture of the art's folder into `d`; 0 with none */
int drive_wide_dash_read_art(DashWide *d, const char *path);
void drive_wide_dash_update(int in_car);
int drive_wide_dash_on(void);   /* the wide art is on the screen now: not at 4:3, whatever the last wide race loaded */
void drive_wide_dash_grab(uint8_t *out, int x, int y, int w, int h);   /* the art over a box of the frame (the map's back) */
int32_t drive_wide_dash_mirror_scale(int picture_w, int32_t scale);   /* `scale`, or the one that draws the picture at the .txt's width */
void drive_wide_dash_mirror(int mirror_w, ScreenPoint *at);           /* the mirror's place from the car's .txt, or `at` as it was */
void drive_wide_dash_frame(int in_car, LayerCompose *c);
void drive_wide_dash_classed(LayerCompose *c);   /* the same hook for the plane of classes */
int drive_wide_dash_hidden(const int **at);   /* the layer pixels not to show under the sweeping art blade, their count */
int drive_dash_from_mod(void);   /* a mod replaces the dash art: only the player's or a mod's wide art and wiper drawings go with it */
int drive_wide_dash_has_blade(void);   /* the art draws the wiper's blade: the CD dash's own is not shown */
int drive_wide_dash_has_hide(void);    /* the art has boxes of the CD dash to hide (hide=) */
/* the blade the art sweeps (it has keys) as the frame's wiper, at 1 x; 0 when the art has none */
int drive_wide_dash_wiper(struct WiperBlade *out);

/* port (render bands): the compose's rows on bands (a band's rows are what the whole gives there) */
typedef struct {
    const LayerCompose *c;
    const uint8_t *frame;
} ComposeJob;
/* drive_wide.c: a box of the 640 dash where it lands on the wide screen, drawn from `art` (`as_class`: as the dash's light class) */
void drive_wide_art_placed(const LayerRect *r, const uint8_t *art, uint8_t *into, int as_class);
/* drive_wide_classes.c: the composed frame's classes, once the baked light is on; `placed`: the box the dash is drawn in where the map was */
void drive_wide_compose_classes(const LayerCompose *c, const uint8_t *frame, int in_car, const LayerRect *placed, int map_on);

#endif

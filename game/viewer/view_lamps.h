/* the tunnel lamps' textures, tables and halos (view_lamps.c); ported_view.c calls these. ported_view_set_tunnel_lamps is defined there too (ported_view.h) */
#ifndef TNFS_VIEW_LAMPS_H
#define TNFS_VIEW_LAMPS_H

#include "formats/fsh.h"
#include "game/gfx/quad.h"
#include "game/race/tunnel_lamp_textures.h"
#include "game/race/view.h"
#include "game/race/track_art.h"
#include "game/viewer/modern_road.h"

#include <stdint.h>

enum { VIEW_LAMPS_MAX = 4 };             /* the lamp textures a track can name */

void view_lamps_set_flares(int on);     /* lamp_flares: the halos round the lit lamps and brake lights */
int view_lamps_flares(void);
int view_lamps_count(void);             /* the lamps the track file names */
int view_lamps_of(const FshEntry *texture);                  /* the lamp `texture` is, or -1 */
uint8_t (*view_lamps_table(int lamp))[256];            /* the lamp's darkening tables */
const uint8_t (*view_lamps_table_over(int lamp, int tone, const uint8_t (*base)[256]))[256];   /* the same over a tunnel's own look's tables `base`; `tone` 0.. */
void view_lamps_table_make(int lamp, const uint8_t (*base)[256], uint8_t (*out)[256]);   /* the same into `out` (MODERN_FOG_LEVELS rows), for a caller that keeps its own */
void view_lamps_frame_start(void);                           /* no halo noted yet */
void view_lamps_note(const FshEntry *texture, const int32_t uv[8], const int32_t screen[8]);   /* a lamp polygon drawn */
void view_lamps_note_full(const FshEntry *texture, const int32_t screen[8]);
void view_lamps_note_cam(const FshEntry *texture, const View *view, const int32_t uv[8], const int32_t *const cam[4]);   /* a lamp polygon drawn from camera space (Modern 3D's draw_camera): projected, then as view_lamps_note; none with a corner behind the near plane */
/* night: the lamp colours (palette entries) the lamp textures' texels were moved out of to entries of their own (drive_light_lamps_night), NULL none: those entries stay with the
 * road signs, the road paint and the rest of the scene, so they are no longer a lamp's (not exempt from the darkening, not read as a lamp's glint) */
void view_lamps_set_remapped(const uint8_t remapped[256]);
void view_lamps_textures(const TrackArt *art);               /* the textures and colours when the light's tables are not made */
void view_lamps_make_tables(const TrackArt *art, const uint8_t (*tunnel_tables)[256]);
void view_lamps_probe(const QuadTarget *t);   /* after a polygon's draw: keeps what it left at the lamps it noted, so view_lamps_draw knows what was drawn over them */
void view_lamps_draw(const QuadTarget *t, const uint8_t palette[768]);   /* the halos noted this frame, over the finished 3D */

#endif

/* the light's tables and the draw hooks of the road (view_tables.c); ported_view.c calls these */
#ifndef TNFS_VIEW_TABLES_H
#define TNFS_VIEW_TABLES_H

#include "formats/fsh.h"
#include "game/race/track_node_light.h"
#include "game/race/track_art.h"
#include "viewer/ported_view.h"
#include "viewer/modern_road.h"

#include <stdint.h>

enum { LAMP_CACHE = 128, LAMP_BUCKETS = 5, LAMP_NEAR = 24, LAMP_KEY_STEPS = 16, LAMP_STEPS = 12 };
enum { POOL_CLASSES = 4 };   /* the lamp pool's classes 1..4 (track_node_light_tunnel_class 2..5): the warmth at class c is c / POOL_CLASSES */
enum { STREET_BOARDS = 3 };

void tone_lamp_tables_prime(int steps);
void tone_lamp_tables_patch(const uint8_t rows[256]);   /* the rows of the tone and lamp tables made so far again (a palette entry the searches cannot pick moved) */
extern const uint8_t *beam_open_light;   /* set by the caller of tunnel_beam for a mouth's outside step: the open road's own light at its corners; NULL otherwise */
int lamp_takes(const uint8_t (*tables)[256]);   /* 1 when the street lamps' light goes over these tables */
int lamp_polygon(float heat[4], const uint8_t (**top)[256]);
int lamp_polygon_tunnel(float heat[4], const uint8_t (**top)[256]);   /* port (tunnel_lamps) */
int hue_polygon(const uint8_t (**lit)[256], const uint8_t (**to)[256], float weight[4]);   /* port (the new light): a tunnel polygon's two colours of light, for modern_road_cell_lit_warm's dither (steps 0) */
void tunnel_polygon(const int32_t *const cam[4]);   /* the polygon tunnel_beam is called for next, or its pieces: its corners in camera space */
void tunnel_beam(const uint8_t (**tables)[256], float dark[4]);   /* port (tunnel beam): the headlights' beam on a tunnel's polygon */
extern int lit_active;
extern uint8_t lit_corner[4];
extern uint8_t lit_tables[MODERN_FOG_LEVELS][256];
extern int modern;
const uint8_t (*lit_tables_for(const FshEntry *texture))[256];
const uint8_t *lit_table(void);
const uint8_t *lit_table_for(const FshEntry *texture);
extern int pool_ready;
extern uint8_t pool_tables[4][MODERN_FOG_LEVELS][256];
int reflect_level_here(void);
int reflect_thin_here(void);   /* reflector_thin of the polygon reflect_level_here saw last */
extern const FshEntry *street_bitmap[STREET_BOARDS];
extern int street_scenery[STREET_BOARDS], street_count;
extern uint8_t street_entry[3];
extern uint8_t unlit_tables[MODERN_FOG_LEVELS][256];
extern uint8_t tunnel_tables[MODERN_FOG_LEVELS][256];
extern int lamp_cache_used, lamp_cache_next, tunnel_lamp_cache_used, tunnel_lamp_cache_next;
void street_halo_sync(void);
extern uint8_t street_tables[MODERN_FOG_LEVELS][256];
extern uint8_t tone_made[TRACK_NODE_LIGHT_TONES][3];
extern const FshEntry *window_bitmap[WINDOW_BOARDS_MAX];
extern int window_scenery[WINDOW_BOARDS_MAX], window_count;
extern uint8_t window_entry;
extern uint8_t window_tables[MODERN_FOG_LEVELS][256];
extern const float NO_CAST[3];
extern float tone_lit_tint[3], tone_tunnel_tint[3], tone_cast[3];
extern int tone_have_cast;
extern float tone_min_light;
extern uint8_t tone_palette[768];
void draw_uv(void *user, const FshEntry *texture, const int32_t uv[8], const int32_t screen[8]);
void light_hook(const uint8_t corners[4]);
extern int lit_level;
void reflect_frame(const TrackArt *art);
extern int tables_made;
extern const TrackNodeLight *table_light;
extern float tone_shown[3];
extern float tone_mean;

void hue_tables_forget(void);   /* port (the new light): the tunnel colours' tables are made again */
void hue_tables_race_end(void);   /* and the race's log line: how full their cache was and how many sets were replaced; nothing when none was made */

#endif

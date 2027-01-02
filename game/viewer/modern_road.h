/* port (spike): the near road without the console version-era artefacts (modern_road.c). */
#ifndef TNFS_MODERN_ROAD_H
#define TNFS_MODERN_ROAD_H

#include "formats/fsh.h"
#include "game/gfx/quad.h"
#include "game/race/view.h"

#include <stdint.h>

/* A cell of `texture` (uv 16.16, corners in cam's order) from its four camera-space corners into q's clip box. */
void modern_road_cell(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                      const int32_t *const cam[4], int transparent);

/* port (baked light): the same cell with a darkness at each corner (0 light .. MODERN_FOG_LEVELS - 1, in cam's order), a
 * pixel's, interpolated perspective-correct, picking between two of `tables` (MODERN_FOG_LEVELS of them, level 0 the
 * colours themselves, kept by pointer) by a 4x4 ordered dither, after the fog */
void modern_road_cell_lit(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                          const int32_t *const cam[4], int transparent, const uint8_t (*tables)[256], const float dark[4]);

/* port (lamp_pool_tint): the same with a warmth (0..1) at each corner and `warm`, the tables of a lamp's full warmth (MODERN_FOG_LEVELS of them, kept by pointer): a pixel takes
 * the warm tables where its interpolated warmth and the ordered dither say, the lit ones elsewhere. warm NULL, or no warmth at any corner: modern_road_cell_lit's.
 * With steps > 0 `warm` holds that many blocks of MODERN_FOG_LEVELS tables (block s the warmth s / steps): no dither, a pixel takes the block its warmth rounds to (the lit tables below half a step). */
void modern_road_cell_lit_warm(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                               const int32_t *const cam[4], int transparent, const uint8_t (*tables)[256], const float dark[4],
                               const uint8_t (*warm)[256], const float heat[4], int steps);

/* port (engine 2, a tunnel mouth's asphalt): the same with a weight (0..1) at each corner, in cam's order: a pixel is drawn where its interpolated weight and a blue noise fixed to the screen say, and what was there stays
 * elsewhere, so a cell drawn over another mixes the two */
void modern_road_cell_lit_mix(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                              const int32_t *const cam[4], int transparent, const uint8_t (*tables)[256], const float dark[4],
                              const uint8_t (*warm)[256], const float heat[4], int steps, const float mix[4]);

/* port: the 3D object engine's textured polygon (3 or 4 corners) the same way: uv 16.16 per corner, the mapper's
 * mode (a MAP_SHADE texel 0xfe takes shade[] of the pixel under it, `shade` 256 bytes then) */
void modern_polygon(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                    const int32_t *const cam[4], int corners, MapMode mode, const uint8_t *shade);

/* port: a flat polygon (3 or 4 corners) of one palette colour, clipped the same way */
void modern_flat(const QuadTarget *q, const View *view, uint8_t colour, const int32_t *const cam[4], int corners);

/* port: EXTRAS' Texture Filter and Fog on the polygons above. */
enum { MODERN_FOG_LEVELS = 16 };
typedef struct {
    int filter;                     /* 1: where a texel spans more than a pixel, an ordered 2x2 sub-texel offset per
                                     * pixel (a dithered stand-in for bilinear filtering in 256 colours); 0 nearest */
    const uint8_t (*fog)[256];      /* MODERN_FOG_LEVELS tables (modern_fog_tables), level 0 each colour itself; NULL
                                     * no fog */
    float fog_start, fog_end;       /* camera depths where the fog begins and is whole (between levels a 4x4 ordered
                                     * dither of both) */
    float fog_exp, fog_cap;         /* fog_exp > 0: past fog_start the fog is fog_cap of the way (0..1) times 1 - e^-(z -
                                     * start) / fog_exp, which only approaches fog_cap, instead of the straight line to
                                     * fog_end that is whole there (0 each: the line) */
} ModernStyle;
/* The style for the draws that follow (copied; the fog tables are kept by pointer); NULL none, as Modern 3D was. */
void modern_road_set_style(const ModernStyle *style);
/* port (perf): the depth the fog is drawn at for camera depth z in the style set: the exponential curve from a table where the style has one (within a hundredth of a fog level), else z itself */
float modern_road_fog_depth(float z);
/* the fog levels of the four pixels x .. x + 3 of row y at the depths z, as the drawing takes them (the four together where the build has SIMD) */
void modern_road_fog_levels(const float z[4], int x, int y, int out[4]);
/* port: the fog, light and tunnel tables made again for only the colours with rows[c] set (the other rows of `out` are left as they were); NULL, all of them.
 * An entry the searches cannot pick (the exe's brake lamp) that moved is only its own row: the search it is matched in is the same. Not for a thread. */
void modern_tables_rows_only(const uint8_t rows[256]);
/* Whether tables made from palette `before` with the search set `usable_before` are, but for some rows, the tables of `after` with `usable_now`: the two sets are the same and every entry that moved is
 * one the searches cannot pick. Then rows[e] is set for each entry that moved and the result is 1 (0 when nothing moved or the tables must be made whole). */
int modern_tables_patchable(const uint8_t before[768], const uint8_t after[768], const uint8_t usable_before[256], const uint8_t usable_now[256], uint8_t rows[256]);

/* port (engine 2): from now on the plain light and tunnel tables (and their `add` ones) are matched as the picture is shown, through the tint `shown`, and keep their hue, as modern_tunnel_tables_hue's are:
 * a grey road is not matched to a violet or a teal one of the car's. NULL: by the plain nearest colour. 1 when that is a change: the tables made before it are then to be made again */
int modern_tables_as_shown(const float shown[3]);
/* the tint asked for, NULL when none is */
const float *modern_tables_shown(void);
/* `out`: for each of the 256 colours `want` (the palette's scale) the usable entry of `palette` nearest as shown through `shown`, with the same hue weight */
void modern_match_shown(const uint8_t palette[768], const float want[256][3], const float shown[3], uint8_t out[256]);

/* The fog's tables for a palette (768 bytes, as the art's): level l the colour nearest each colour moved l /
 * (MODERN_FOG_LEVELS - 1) of the way to rgb (the palette's scale); 0xfe and 0xff, the mappers' markers, never chosen. */
void modern_fog_tables(const uint8_t palette[768], const uint8_t rgb[3], uint8_t out[MODERN_FOG_LEVELS][256]);

/* port (baked light): MODERN_FOG_LEVELS tables of the palette's colours seen by light: level l the colour nearest each colour
 * times tint (per channel, 1 neutral) times (1 - l / (MODERN_FOG_LEVELS - 1)); with a neutral tint level 0 is each colour
 * itself. 0xfe and 0xff stay themselves. */
void modern_light_tables(const uint8_t palette[768], const float tint[3], uint8_t out[MODERN_FOG_LEVELS][256]);

/* The same with `cast` (per channel, 1 none) on the darkened levels 1 and up: level 0, the full light, is not cast (a tunnel's lit
 * parts stay as they are while its dim road and walls turn olive). A neutral cast is modern_light_tables. */
void modern_light_tables_cast(const uint8_t palette[768], const float tint[3], const float cast[3], uint8_t out[MODERN_FOG_LEVELS][256]);

/* port (`lamp`): the lit tables with `add` (red, green, blue in 0..255 units) added to each colour after the tint and the darkness: a coloured lamp's light, which brightens toward its colour and never darkens */
/* port (tunnel_lamps): the tunnel's tables (modern_tunnel_tables') with a lamp's colour `add` (0..255 a channel) added to what each level shows: a light over the tunnel's own, not scaled by it. */
void modern_tunnel_tables_add(const uint8_t palette[768], const float tint[3], const float cast[3], float min_light, const float add[3], uint8_t out[MODERN_FOG_LEVELS][256]);
void modern_light_tables_add(const uint8_t palette[768], const float tint[3], const float add[3], uint8_t out[MODERN_FOG_LEVELS][256]);
/* i193: the same two for the tunnel lamps' pools, the nearest colour kept to the wanted colour's hue (modern_road.c's hue_cost: a warm light on a grey is not matched to a mauve) */
void modern_light_tables_add_hue(const uint8_t palette[768], const float tint[3], const float add[3], uint8_t out[MODERN_FOG_LEVELS][256]);
void modern_tunnel_tables_add_hue(const uint8_t palette[768], const float tint[3], const float cast[3], float min_light, const float add[3], uint8_t out[MODERN_FOG_LEVELS][256]);

/* The tunnel's tables: the same cast, but the tint only as its brightness (the mean of its channels, no hue; at least min_light, a
 * tunnel's own lamps keep it lit when the night's tint is darker), the cast on every level the tint darkens: a tunnel is as warm at
 * dusk or night as by day, not the red the dusk tint times the cast makes, nor the black the night's ceiling leaves. */
/* the new light's: the same (no least light), the colour taken at the first level too, which the plain ones keep as the texture when the tint is 1. `shown`: the hour's tint the picture is shown through
 * (drive_light_tint): the nearest colour is the nearest as shown, its hue too */
void modern_tunnel_tables_hue(const uint8_t palette[768], const float tint[3], const float cast[3], const float shown[3], uint8_t out[MODERN_FOG_LEVELS][256]);
void modern_tunnel_tables(const uint8_t palette[768], const float tint[3], const float cast[3], float min_light, uint8_t out[MODERN_FOG_LEVELS][256]);

#endif

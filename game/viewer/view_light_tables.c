/* port (the light's tables made again when the palette or tint moved), taken out of ported_view.c.
 * ported_view.c calls these; what this file takes of the view is in view_shared.h. */

#include "game/platform/frame_stats.h"
#include "game/race/light_field.h"
#include "game/sys/palette.h"
#include "game/sys/port_log.h"
#include "game/viewer/view_lamps.h"
#include "game/viewer/weather_hooks.h"
#include "viewer/drive_light.h"
#include "viewer/sky_art_draw.h"
#include "viewer/view_spray.h"
#include "viewer/view_tables.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* port: the lamps', the street lamps' and the lit windows' tables from the world's tables just made, and the textures they are drawn on */
static void lamp_street_window_tables(const TrackArt *art)
{
    view_lamps_make_tables(art, (const uint8_t (*)[256])tunnel_tables);   /* the lamps' textures and tables */
    if (street_count > 0) {   /* the street lamps' boards: their entries kept */
        uint8_t exempt[256] = { 0 };
        for (int k = 0; k < 3; k++) exempt[street_entry[k]] = 1;
        for (int i = 0; i < street_count; i++)
            street_bitmap[i] = street_scenery[i] >= 0 && street_scenery[i] < TRACK_SCENERY_TEXTURES && art->scenery[street_scenery[i]].present
                                   ? &art->scenery[street_scenery[i]].bitmap : NULL;
        tunnel_lamp_texture_tables(exempt, (const uint8_t (*)[256])lit_tables, MODERN_FOG_LEVELS, street_tables);
        street_halo_sync();
    }
    if (window_count > 0) {   /* the lit windows' boards: their entry kept */
        uint8_t exempt[256] = { 0 };
        exempt[window_entry] = 1;
        tunnel_lamp_texture_tables(exempt, (const uint8_t (*)[256])lit_tables, MODERN_FOG_LEVELS, window_tables);
        for (int i = 0; i < window_count; i++)
            window_bitmap[i] = window_scenery[i] >= 0 && window_scenery[i] < TRACK_SCENERY_TEXTURES && art->scenery[window_scenery[i]].present
                                   ? &art->scenery[window_scenery[i]].bitmap : NULL;
    }
}

/* port (baked light): what the tables in force were made from; they are made again only when one of these moved (a fade changes the palette). One unit: the tone cache below
 * (tone_*) is reset together with it */
static struct {
    uint8_t palette[768], usable[256];   /* and the colours the searches could pick then: a patch is only for the same set */
    float tint[3];
    TrackNodeTunnelLook look;
    int made, pool;
    TrackNodeLightTone tone[TRACK_NODE_LIGHT_TONES];
    int tone_count;
} light_made;

/* port (lamp_pool_tint): the lit tables again with the pool's warm tint, by class */
static void pool_tables_make(const TrackArt *art)
{
    static const float WARM[3] = { 1.0f, 0.9f, 0.55f };
    for (int k = 0; k < 4; k++) {
        float tint[3];
        for (int c = 0; c < 3; c++) tint[c] = lit_tint[c] * (1.0f + (WARM[c] - 1.0f) * (float)(k + 1) / 4.0f);
        modern_light_tables(art->palette, tint, pool_tables[k]);
    }
}

/* port (baked light): the lit, tunnel and pool tables again, and the scene tones' and the lamps' caches reset from the same inputs. `rows`, when not NULL: only those palette entries' rows of
 * every table, the caches kept (the palette moved only in entries the searches cannot pick, so the rest of each table is what it was) */
static void light_tables_make(const TrackArt *art, const TrackNodeTunnelLook *look, int has_pool, const uint8_t rows[256])
{
    const uint64_t t0 = frame_stats_tables_now_ns();
    modern_tables_rows_only(rows);
    modern_light_tables(art->palette, lit_tint, lit_tables);
    memcpy(light_made.tone, light_effects->tone, sizeof light_made.tone), light_made.tone_count = light_effects->tone_count;   /* port (`tone`): the scene tones' tables are made again when asked, from these */
    if (rows == NULL) {
        memset(tone_made, 0, sizeof tone_made);
        lamp_cache_used = lamp_cache_next = 0;   /* port (`lamp`): the lamps' tables are made again from the palette */
        tunnel_lamp_cache_used = tunnel_lamp_cache_next = 0;   /* port (tunnel_lamps): and the tunnel's */
    }
    memcpy(tone_palette, art->palette, sizeof tone_palette);
    hue_tables_forget();
    memcpy(tone_lit_tint, lit_tint, sizeof tone_lit_tint), memcpy(tone_tunnel_tint, look->tint, sizeof tone_tunnel_tint);
    tone_have_cast = look->cast_on, tone_min_light = look->min_light;
    memcpy(tone_cast, look->cast, sizeof tone_cast);
    if (look->cast_on) modern_tunnel_tables(art->palette, look->tint, look->cast, look->min_light, tunnel_tables);
    else modern_light_tables_cast(art->palette, lit_tint, NO_CAST, tunnel_tables);
    if (look->cast_on) {   /* port (tunnel_pool): the same colour at the full light (the look's percent and the wall gain are in the polygons' light there), made as a tunnel's own look's (tone_get_unlit) */
        const float gain = tone_mean > 0.05f ? 1.0f / tone_mean : 1.0f, full[3] = { gain, gain, gain };
        modern_tunnel_tables(art->palette, full, look->cast, look->min_light, unlit_tables);
    } else modern_light_tables_cast(art->palette, lit_tint, NO_CAST, unlit_tables);
    if (has_pool) pool_tables_make(art);
    pool_ready = has_pool;
    modern_tables_rows_only(NULL);
    if (rows != NULL) tone_lamp_tables_patch(rows);
    frame_stats_tables_note(TABLES_BASE, t0);
}

/* port (baked light): the tables of this frame's light (the lit, tunnel, pool, tone, lamp, street and window tables), made again only when the palette or the tint moved (a fade changes the palette), and the polygon hook set */
/* TNFS_FRAME_STATS: which entries of the palette moved (the first and the last, the colours before and after, how many), so a `reset: palette` frame names whose colours they are */
static void palette_change_log(const uint8_t before[768], const uint8_t after[768])
{
    int first = -1, last = -1, count = 0;
    for (int i = 0; i < 256; i++)
        if (memcmp(before + 3 * i, after + 3 * i, 3) != 0) {
            if (first < 0) first = i;
            last = i;
            count++;
        }
    if (first < 0) return;
    port_log("light: palette moved, %d entries, first %d (%d,%d,%d -> %d,%d,%d), last %d (%d,%d,%d -> %d,%d,%d)\n", count,
             first, before[3 * first], before[3 * first + 1], before[3 * first + 2], after[3 * first], after[3 * first + 1], after[3 * first + 2],
             last, before[3 * last], before[3 * last + 1], before[3 * last + 2], after[3 * last], after[3 * last + 1], after[3 * last + 2]);
}

void light_tables_time(void)
{
    float shown[3];
    drive_light_tint(shown);
    track_node_light_set_time_tint(shown, drive_light_night());
    light_field_set_day(drive_light_day());
}

/* engine 2's plain tables keep the road's hue (modern_tables_as_shown). TNFS_ROAD_HUE=0 (dev only, for before / after pictures and tests/light_engine.sh) matches them by the plain nearest colour, as engine 1 */
static int road_hue_on(void)
{
    static int on = -1;
    if (on < 0) {
        const char *env = getenv("TNFS_ROAD_HUE");
        on = env == NULL || atoi(env) != 0;
    }
    return on;
}

void light_tables_prepare(const TrackArt *art)
{
    float shown[3];
    drive_light_tint(shown);
    if (memcmp(tone_shown, shown, sizeof shown) != 0) {
        memcpy(tone_shown, shown, sizeof shown);
        hue_tables_forget();   /* the new light's tables are matched as this tint shows them */
    }
    if (modern_tables_as_shown(light_field_engine() == 2 && road_hue_on() ? shown : NULL)) light_made.made = 0;   /* engine 2: the road's greys keep their hue; another engine or tint: every table made again */
    light_tables_time();   /* port (tunnel hue): before the tables and the car ask */
    TrackNodeTunnelLook look;
    static TrackNodeLight table_view;   /* table_light's, all frame long */
    table_light = light_field_table_view(light_effects, &table_view);
    track_node_light_tunnel_look(table_light, shown, lit_tint, view_lamps_count(), &look);   /* the tunnel's tables: the file's look, else the made light's (track_node_light.h) */
    const int has_pool = light_effects->pool_class != NULL;
    uint8_t rows[256];   /* the entries the palette moved in, when all of them are ones the searches cannot pick (the brake lamp's flip): the tables then change in those rows only */
    const int patch = light_made.made && light_made.pool == has_pool && light_made.tone_count == light_effects->tone_count && memcmp(light_made.tone, light_effects->tone, sizeof light_made.tone) == 0
        && memcmp(light_made.tint, lit_tint, sizeof light_made.tint) == 0 && memcmp(&light_made.look, &look, sizeof look) == 0 && modern_tables_patchable(light_made.palette, art->palette, light_made.usable, palette_world_usable(), rows);
    if (patch) {
        if (frame_stats_tables_enabled()) frame_stats_tables_reset_note("palette rows");
        tone_mean = (shown[0] + shown[1] + shown[2]) / 3.0f;
        memcpy(light_made.palette, art->palette, sizeof light_made.palette);   /* (the usable set is the same) */
        light_tables_make(art, &look, has_pool, rows);
    } else if (!light_made.made || light_made.pool != has_pool || light_made.tone_count != light_effects->tone_count || memcmp(light_made.tone, light_effects->tone, sizeof light_made.tone) != 0
        || memcmp(light_made.palette, art->palette, sizeof light_made.palette) != 0 || memcmp(light_made.tint, lit_tint, sizeof light_made.tint) != 0
        || memcmp(&light_made.look, &look, sizeof look) != 0) {
        if (frame_stats_tables_enabled()) {   /* the field that moved, for the log of the frame that pays for it */
            if (!light_made.made) frame_stats_tables_reset_note("first");
            if (light_made.pool != has_pool) frame_stats_tables_reset_note("pool");
            if (light_made.tone_count != light_effects->tone_count || memcmp(light_made.tone, light_effects->tone, sizeof light_made.tone) != 0) frame_stats_tables_reset_note("tone");
            if (memcmp(light_made.palette, art->palette, sizeof light_made.palette) != 0) {
                frame_stats_tables_reset_note("palette");
                if (light_made.made) palette_change_log(light_made.palette, art->palette);
            }
            if (memcmp(light_made.tint, lit_tint, sizeof light_made.tint) != 0) frame_stats_tables_reset_note("tint");
            if (memcmp(&light_made.look, &look, sizeof look) != 0) frame_stats_tables_reset_note("look");
        }
        light_made.look = look;
        tone_mean = (shown[0] + shown[1] + shown[2]) / 3.0f;
        light_tables_make(art, &look, has_pool, NULL);
        light_made.pool = has_pool;
        memcpy(light_made.usable, palette_world_usable(), sizeof light_made.usable);
        memcpy(light_made.palette, art->palette, sizeof light_made.palette), memcpy(light_made.tint, lit_tint, sizeof light_made.tint), light_made.made = 1;
    }
    const uint64_t t0 = frame_stats_tables_now_ns();   /* the lamps', street lamps' and windows' textures: made with the base tables, whenever they were made again */
    lamp_street_window_tables(art);
    frame_stats_tables_note(TABLES_TEXTURES, t0);
    track_light_hook = light_hook;
    tables_made = 1;
}

void light_tables_prime(const TrackArt *art)
{
    if (light_effects == NULL || getenv("TNFS_NO_LIGHT_PRIME") != NULL) return;   /* (dev, env only: the lazy path, for tests/light_prime_game.sh's before / after pictures) */
    void (*const hook)(const uint8_t corners[4]) = track_light_hook;
    const int made = tables_made;
    light_tables_prepare(art);
    tone_lamp_tables_prime(LAMP_STEPS);
    track_light_hook = hook;
    tables_made = made;
}

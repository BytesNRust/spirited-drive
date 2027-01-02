/* port (the light effects' light on the road): the polygon's darkness level, the street lamps' and windows' boards, the scene tones' and the lamps' tables, the reflectors' shine, taken out of ported_view.c: the draw hooks the track
 * is drawn through (draw_uv). ported_view.c makes the tables (light_tables_prepare) and hands the hooks to the track; what this file takes of the view is in view_shared.h. */

#include "game/platform/frame_stats.h"
#include "game/race/headlight_pool.h"
#include "game/race/light_field.h"
#include "game/race/reflector.h"
#include "game/race/track_mask.h"
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/viewer/reflect_pass.h"
#include "game/viewer/street_halo.h"
#include "game/viewer/view_lamps.h"
#include "game/viewer/view_pick.h"
#include "viewer/drive_lamps.h"
#include "viewer/view_tables.h"
#include "viewer/view_shared.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* port (the light effects' light): the terrain polygon being drawn carries one darkness level, the mean of its corners'
 * intensities in the fog tables' 16 steps (0 = full light, nothing changes); a lit polygon is drawn through the mappers'
 * remap mode with that level's table, which the recorder keeps by pointer (the tables live until the next frame) */
uint8_t lit_tables[MODERN_FOG_LEVELS][256];
uint8_t pool_tables[4][MODERN_FOG_LEVELS][256];   /* port (lamp_pool_tint): the tables of a street lamp's pool, by class: the lit ones with a warm tint, the more the nearer the lamp */
int pool_ready;
uint8_t unlit_tables[MODERN_FOG_LEVELS][256];   /* port (tunnel_pool): the tunnel look's colour at the full light, for a tunnel with no lamps and a beam: the dark is in the polygons' light, the beam lifts it */
uint8_t tunnel_tables[MODERN_FOG_LEVELS][256];   /* the same with the tunnel's cast, for the polygons all in a tunnel's rows */
int lit_level;
int tables_made;          /* the tables above have been made by a render (the mirror's follow pass draws with them) */
int lit_active;           /* a polygon or object of the light's is being drawn (between the hook's two calls) */
int lit_tinted;           /* the ambient colour is not neutral: even full light goes through the tables */
float lit_tint[3] = { 1, 1, 1 };
uint8_t lit_corner[4];   /* the polygon's corners' intensities, for the Modern 3D road's per-pixel gradient */


void light_hook(const uint8_t corners[4])
{
    lit_active = corners != NULL;
    if (corners == NULL) {
        lit_level = 0;
        memset(lit_corner, 255, sizeof lit_corner);
        return;
    }
    memcpy(lit_corner, corners, sizeof lit_corner);
    const int mean = (corners[0] + corners[1] + corners[2] + corners[3] + 2) / 4;
    lit_level = ((255 - mean) * (MODERN_FOG_LEVELS - 1) + 127) / 255;
}

const float NO_CAST[3] = { 1, 1, 1 };   /* (the tunnel's own cast and least light: track_node_light_tunnel_look) */

/* port (night, headlight_beams; street_lamp.h): the street lamp's board, whose entries of its own the light tables leave alone as the lamps' colours are */
const FshEntry *street_bitmap[STREET_BOARDS];
int street_scenery[STREET_BOARDS], street_count;
uint8_t street_entry[3];
uint8_t street_tables[MODERN_FOG_LEVELS][256];

void ported_view_set_street_lamps(const int scenery[], int n, const uint8_t entry[3])
{
    street_count = entry != NULL && scenery != NULL && n > 0 ? (n < STREET_BOARDS ? n : STREET_BOARDS) : 0;
    for (int i = 0; i < STREET_BOARDS; i++) street_bitmap[i] = NULL;
    for (int i = 0; i < street_count; i++) street_scenery[i] = scenery[i];
    if (street_count > 0) memcpy(street_entry, entry, sizeof street_entry);
    street_halo_sync();
}

const FshEntry *window_bitmap[WINDOW_BOARDS_MAX];
int window_scenery[WINDOW_BOARDS_MAX], window_count;
uint8_t window_entry;
uint8_t window_tables[MODERN_FOG_LEVELS][256];

void ported_view_set_window_boards(const int scenery[], int n, uint8_t entry)
{
    window_count = scenery != NULL && n > 0 ? (n < WINDOW_BOARDS_MAX ? n : WINDOW_BOARDS_MAX) : 0;
    for (int i = 0; i < window_count; i++) window_scenery[i] = scenery[i], window_bitmap[i] = NULL;
    window_entry = entry;
    street_halo_sync();
}

/* port (lamp_halos): the halo's module is told of the lamp boards, their entries and the window entry whenever one changes */
void street_halo_sync(void) { street_halo_boards(street_bitmap, street_count, street_entry, window_entry); }


/* port (track light file, `tone`): the tables of a scene tone, one set for the open road and one for a tunnel's polygons, each made when its first polygon asks (a track has TRACK_NODE_LIGHT_TONES at most:
 * 4 KB a set, about 2.5 ms to make) from what the table block below saved (the palette and the tints it was made with); the block drops them all when any of that changes */
static uint8_t tone_tables[TRACK_NODE_LIGHT_TONES][3][MODERN_FOG_LEVELS][256];   /* [2]: the zone look at the full light (tone_get_unlit) */
uint8_t tone_made[TRACK_NODE_LIGHT_TONES][3];
uint8_t tone_palette[768];
float tone_lit_tint[3], tone_tunnel_tint[3], tone_cast[3];
int tone_have_cast;
float tone_min_light;
const TrackNodeLight *table_light;   /* light_effects as the tunnel tables read it (light_field_table_view), set by light_tables_prepare */
float tone_shown[3] = { 1, 1, 1 };   /* the time's tint itself (drive_light_tint) */
float tone_mean;   /* the time's mean tint (drive_light_tint), which a zone's own light is taken over (track_node_light_tunnel_look) */

/* the tint a tone gives: each channel 1 at no strength, the tone's own (0..1) at full */
static void tone_tint_of(const TrackNodeLightTone *tone, float out[3])
{
    const float p = (float)tone->percent / 100.0f;
    for (int k = 0; k < 3; k++) out[k] = 1.0f + ((float)tone->rgb[k] / 255.0f - 1.0f) * p;
}

/* a zone look's (or its gradient step's) gain over the time's own tint and colour, for its tunnel tables and its lamps' pools */
static void zone_look(const TrackNodeLightTone *slot, float grey[3], float cast[3])
{
    float gain = (float)(tone_mean > 0.05f ? (double)slot->light / 100.0 / (double)tone_mean : (double)slot->light / 100.0);
    for (int k = 0; k < 3; k++) cast[k] = slot->cast[k];
    const float wall = track_node_light_wall_gain(light_effects);   /* an open tunnel's bytes are down by it: the look's gain gives it back */
    if (slot->look == 2) {   /* a gradient step of a tunnel mouth: part of the way from the open road (gain 1, no cast) to the tunnel's */
        const float f = (float)slot->blend / 100.0f;
        gain = (1.0f + (gain - 1.0f) * f) * wall;
        const float fc = light_effects->open_tunnel ? f + 0.36f * (1.0f - f) : (f + 0.22f > 1.0f ? 1.0f : f + 0.22f);   /* the colour leads the light: the first steps in are not a pale slab against the amber behind them (a file's tunnel: by 36 % of what is left, 2N + 1 even steps of light, the colour over them evenly) */
        if (!slot->own)   /* the time's colour fades with the light; a tunnel's own colour stays whole on every step */
            for (int k = 0; k < 3; k++) cast[k] = 1.0f + (cast[k] - 1.0f) * fc;
        track_node_light_hue_back(fc, cast);   /* port (tunnel hue): the time's hue goes as the tunnel's comes in */
    } else {
        gain *= wall;
        track_node_light_hue_back(1.0f, cast);
    }
    grey[0] = grey[1] = grey[2] = gain;
}

/* the tone (number plus one, as the polygon's class carries it) when it is a look of a tunnel's own, not the time's `tunnel_look`: what the lamps' textures and pools are made over; else 0 */
static int own_look_tone(int tone)
{
    if (light_effects == NULL || tone <= 0 || tone > light_effects->tone_count) return 0;
    const TrackNodeLightTone *const slot = &table_light->tone[tone - 1];
    return slot->look && (slot->own || slot->light != (float)table_light->look_light || memcmp(slot->cast, table_light->look_cast, sizeof slot->cast) != 0) ? tone : 0;
}

/* a gradient step's light over the open road's own on a file's tunnel, what its tables hold (1 elsewhere): the look's own part of the way (a step of the mouth's own node has the walls' gain, as the tunnel's) */
static float step_gain(const TrackNodeLightTone *slot)
{
    if (!light_effects->open_tunnel) return 1.0f;
    const float look = (float)(tone_mean > 0.05f ? (double)slot->light / 100.0 / (double)tone_mean : (double)slot->light / 100.0);
    return (1.0f + (look - 1.0f) * (float)slot->blend / 100.0f) * (slot->look == 2 ? track_node_light_wall_gain(light_effects) : 1.0f);
}

/* the tint of a gradient step's polygon that is not in the tunnel: the open road's, the tunnel's colour in by the step's blend and, on a file's tunnel, its light (step_gain) */
static void step_lit(const TrackNodeLightTone *slot, float lit[3])
{
    const float f = (float)slot->blend / 100.0f;
    float cast[3];
    memcpy(cast, slot->cast, sizeof cast);
    track_node_light_hue_back(1.0f, cast);
    for (int k = 0; k < 3; k++) lit[k] = tone_lit_tint[k] * (1.0f + (cast[k] - 1.0f) * f);
    const float y = lit[0] + lit[1] + lit[2], y0 = tone_lit_tint[0] + tone_lit_tint[1] + tone_lit_tint[2];   /* the mean of the channels, as a picture's mean brightness reads it */
    if (y > 0.01f) for (int k = 0; k < 3; k++) lit[k] *= y0 / y;   /* the hue comes in, not a darkening: the road's light is the step's own (and the pool's) */
    for (int k = 0; k < 3; k++) lit[k] *= step_gain(slot);   /* a file's tunnel: its gradient interpolates the look only, the open road's row and no cap */
}

static uint8_t (*tone_get(int id, int in_tunnel))[256]
{
    if (light_effects == NULL || id < 0 || id >= light_effects->tone_count) return NULL;
    const TrackNodeLightTone *const slot = &table_light->tone[id];
    if (slot->look >= 2 && !in_tunnel) {   /* a gradient step's open-ended polygon (the open road's outside step, the half-open piece at the first node): the road's tables with the tunnel's colour in by the step's blend, so there is no edge of hue where the tunnel starts */
        uint8_t (*o)[256] = tone_tables[id][0];
        if (tone_made[id][0]) return o;
        float lit[3];
        step_lit(slot, lit);
        const uint64_t t0 = frame_stats_tables_now_ns();
        modern_light_tables(tone_palette, lit, o);
        frame_stats_tables_note(TABLES_TONE, t0);
        tone_made[id][0] = 1;
        return o;
    }
    if (slot->look && !in_tunnel) return NULL;   /* port (tunnel zone looks): a zone's look is a tunnel's tables; a polygon that is not in a tunnel has the road's */
    uint8_t (*t)[256] = tone_tables[id][in_tunnel != 0];
    if (tone_made[id][in_tunnel != 0]) return t;
    if (slot->look) {   /* the zone's own light and colour, as the time's look is made (track_node_light_tunnel_look): the light over the time's own tint, the colour as the cast */
        float grey[3], cast[3];
        zone_look(slot, grey, cast);
        const uint64_t t0 = frame_stats_tables_now_ns();
        modern_tunnel_tables(tone_palette, grey, cast, 0.0f, t);
        frame_stats_tables_note(TABLES_TONE, t0);
        tone_made[id][1] = 1;
        return t;
    }
    float tint[3];
    tone_tint_of(&table_light->tone[id], tint);
    const uint64_t t0 = frame_stats_tables_now_ns();
    if (in_tunnel && tone_have_cast) {   /* a tunnel's polygon: its own cast through the tone */
        const float cast[3] = { tone_cast[0] * tint[0], tone_cast[1] * tint[1], tone_cast[2] * tint[2] };
        modern_tunnel_tables(tone_palette, tone_tunnel_tint, cast, tone_min_light, t);
    } else {
        const float lit[3] = { tone_lit_tint[0] * tint[0], tone_lit_tint[1] * tint[1], tone_lit_tint[2] * tint[2] };
        modern_light_tables(tone_palette, lit, t);
    }
    frame_stats_tables_note(TABLES_TONE, t0);
    tone_made[id][in_tunnel != 0] = 1;
    return t;
}

/* port (tunnel_pool): a zone look's colour at the full light (the dark is in the polygons' light), for a tunnel with no lamps and a beam; NULL when the tone has no look */
static uint8_t (*tone_get_unlit(int id))[256]
{
    if (light_effects == NULL || id < 0 || id >= light_effects->tone_count || !table_light->tone[id].look) return NULL;
    uint8_t (*t)[256] = tone_tables[id][2];
    if (tone_made[id][2]) return t;
    const float gain = tone_mean > 0.05f ? 1.0f / tone_mean : 1.0f;   /* the full light, as the default's unlit_tables: the wall gain, and an open tunnel's step, are in the polygons' light */
    const float grey[3] = { gain, gain, gain };
    const uint64_t t0 = frame_stats_tables_now_ns();
    float unused[3], cast[3];
    zone_look(&table_light->tone[id], unused, cast);   /* a mouth's step: its colour is part of the way, as its own tables' */
    modern_tunnel_tables(tone_palette, grey, cast, 0.0f, t);
    frame_stats_tables_note(TABLES_TONE, t0);
    tone_made[id][2] = 1;
    return t;
}

/* port (track light file, `lamp`): the tables a street lamp's light is: the lit tables with the lamp's colour ADDED (a light, not a tint: nothing is darkened), for a colour (to 1/LAMP_KEY_STEPS a channel, its strongest
 * channel 1) and a strength bucket (the most the lamps give there, in lamps at 100 percent). Made when a polygon asks (2 ms each), from what the table block saved for the tones (the palette and the lit tint), and kept
 * in a ring of LAMP_CACHE: plain lamps all give one colour, so a handful serve, but neons of other colours mixed in make every polygon's mean colour another one (a stretch of them wants some 60: at 12 every polygon
 * rebuilt a table, 45 ms a frame); the block drops them when it makes its own again. */
static const float LAMP_BUCKET[LAMP_BUCKETS] = { 1.0f, 2.0f, 3.0f, 5.0f, 10.0f };
/* port (`lamp`): no dither between the lit tables and the lamp's: the pool is graded in LAMP_STEPS even steps of the colour added (step s: s / LAMP_STEPS of it), a pixel taking the step its heat rounds to, as the
 * headlights' pool grades (cone_cells: levels, not a random choice). A slot holds a block per step, each made the first time a polygon needs it (`made` is a bit a step). */
typedef struct { uint8_t key[5]; uint32_t made; uint8_t tables[LAMP_STEPS][MODERN_FOG_LEVELS][256]; } LampSlot;
static LampSlot lamp_cache[LAMP_CACHE];
int lamp_cache_used, lamp_cache_next;
/* port (tunnel_lamps): the same for a tunnel's polygons, whose lamp tables are the tunnel's own with the colour added (a few colours: all one, or one a tunnel when the file has tunnel_lamp lines) */
enum { TUNNEL_LAMP_CACHE = 96 };   /* a colour of its own for a tunnel (tunnel_lamp lines): each colour is up to 5 keys (the strength buckets), once more for each own look it hangs in */
static LampSlot tunnel_lamp_cache[TUNNEL_LAMP_CACHE];
int tunnel_lamp_cache_used, tunnel_lamp_cache_next;

/* i193: the lamps' pools keep the light's hue, on the open road as in a tunnel. TNFS_LAMP_HUE=0 (dev only, an A/B override for before / after pictures) matches them by the plain nearest colour, as before */
static int lamp_hue_on(void)
{
    static int on = -1;
    if (on < 0) {
        const char *env = getenv("TNFS_LAMP_HUE");
        on = env == NULL || atoi(env) != 0;
    }
    return on;
}

/* port (tunnel beam): the gain of a table at full light (the time's own tint taken back), and the bit of a lamp slot's tone that asks for the lamps over such a table */
static float full_gain(void) { return tone_mean > 0.05f ? 1.0f / tone_mean : 1.0f; }
enum { LAMP_FULL = 0x80 };
static int beam_full;   /* the polygon being drawn is under the beam: its lamps' tables are over full light */

/* step s of a slot's tables (s / LAMP_STEPS of its colour added), from the palette and tints the table block saved */
static void lamp_step_make(LampSlot *slot, int s, int tunnel)
{
    const int bucket = slot->key[3];
    float add[3];
    for (int k = 0; k < 3; k++) add[k] = 255.0f * LAMP_ADD * LAMP_BUCKET[bucket] * (float)slot->key[k] / LAMP_KEY_STEPS * (float)s / LAMP_STEPS;
    const int hue = lamp_hue_on();
    if (tunnel && light_effects != NULL && (slot->key[4] != 0 || light_effects->look_set)) {   /* port (tunnel hue): in a file's tunnel the lamp's own colour is what shows, not the time's over it */
        track_node_light_hue_back(1.0f, add);
    }
    const int tone = slot->key[4] & ~LAMP_FULL;
    if (tunnel && (slot->key[4] & LAMP_FULL) != 0) {   /* under the headlights' beam: the lamp's light over the look's colour at full light */
        float grey[3], cast[3];
        if (tone != 0) zone_look(&table_light->tone[tone - 1], grey, cast);
        else memcpy(cast, tone_cast, sizeof cast);
        grey[0] = grey[1] = grey[2] = full_gain();
        (hue ? modern_tunnel_tables_add_hue : modern_tunnel_tables_add)(tone_palette, grey, cast, 0.0f, add, slot->tables[s - 1]);
    } else if (tunnel && tone != 0) {   /* a tunnel of its own look: the lamp's light over that look, not the time's */
        float grey[3], cast[3];
        zone_look(&table_light->tone[tone - 1], grey, cast);
        (hue ? modern_tunnel_tables_add_hue : modern_tunnel_tables_add)(tone_palette, grey, cast, 0.0f, add, slot->tables[s - 1]);
    } else if (!tunnel && tone != 0) {   /* an open polygon with a tone of its own (a mouth's gradient step, a `tone` line): the lamp's light over that */
        const TrackNodeLightTone *const over = &light_effects->tone[tone - 1];
        float lit[3], grade[3];
        if (over->look >= 2) step_lit(over, lit);
        else {
            tone_tint_of(over, grade);
            for (int k = 0; k < 3; k++) lit[k] = tone_lit_tint[k] * grade[k];
        }
        (hue ? modern_light_tables_add_hue : modern_light_tables_add)(tone_palette, lit, add, slot->tables[s - 1]);
    } else if (tunnel && tone_have_cast) (hue ? modern_tunnel_tables_add_hue : modern_tunnel_tables_add)(tone_palette, tone_tunnel_tint, tone_cast, tone_min_light, add, slot->tables[s - 1]);
    else (hue ? modern_light_tables_add_hue : modern_light_tables_add)(tone_palette, tone_lit_tint, add, slot->tables[s - 1]);
}

/* the blocks of steps 1 .. steps for a colour and bucket, in one run (block s - 1 the step s); NULL when steps is 0. `tunnel`: the tunnel's tables with the colour added, not the open road's */
static const uint8_t (*lamp_add_get(const float rgb[3], int bucket, int steps, int tunnel, int tone))[256]
{
    LampSlot *const cache = tunnel ? tunnel_lamp_cache : lamp_cache;
    int *const used = tunnel ? &tunnel_lamp_cache_used : &lamp_cache_used, *const next = tunnel ? &tunnel_lamp_cache_next : &lamp_cache_next;
    const int size = tunnel ? TUNNEL_LAMP_CACHE : LAMP_CACHE;
    uint8_t key[5];
    for (int k = 0; k < 3; k++) key[k] = (uint8_t)(rgb[k] * LAMP_KEY_STEPS + 0.5f);
    key[3] = (uint8_t)bucket, key[4] = (uint8_t)tone;
    int slot = -1;
    for (int i = 0; i < *used && slot < 0; i++)
        if (memcmp(cache[i].key, key, sizeof key) == 0) slot = i;
    if (slot < 0) {
        slot = *used < size ? (*used)++ : *next;
        if (slot == *next && *used == size) *next = (*next + 1) % size;
        memcpy(cache[slot].key, key, sizeof key);
        cache[slot].made = 0;
    }
    for (int s = 1; s <= steps; s++) {
        if (cache[slot].made >> s & 1) continue;
        const uint64_t t0 = frame_stats_tables_now_ns();
        lamp_step_make(&cache[slot], s, tunnel);
        frame_stats_tables_note(tunnel ? TABLES_TUNNEL_LAMP : TABLES_LAMP, t0);
        cache[slot].made |= 1u << s;
    }
    return cache[slot].tables[0];
}

/* port (the new light, phase 3): in a tunnel engine 2's tables are a look of the light's own colour at the polygon, not a tone's: one set a colour (to 1/HUE_STEPS a channel), made when a polygon asks and kept until
 * the table block is made again */
enum { HUE_CACHE = 64, HUE_STEPS = 12 };
typedef struct { uint8_t key[3], lamp_made; float gain; uint8_t tables[MODERN_FOG_LEVELS][256], lamp[VIEW_LAMPS_MAX][MODERN_FOG_LEVELS][256]; } HueSlot;
static HueSlot hue_cache[HUE_CACHE];
static int hue_used, hue_next;
static int hue_most, hue_replaced;   /* of the race so far: the most sets kept at once, and the sets put out for another colour (a colour that comes back is then made again) */

void hue_tables_forget(void) { hue_used = hue_next = 0; }

void hue_tables_race_end(void)
{
    if (hue_most > 0) port_log("light hue: %d of %d table sets used, %d replaced\n", hue_most, HUE_CACHE, hue_replaced);
    hue_most = hue_replaced = 0;
}

static const HueSlot *hue_of(const uint8_t (*tables)[256])
{
    for (int i = 0; i < hue_used; i++)
        if (tables == (const uint8_t (*)[256])hue_cache[i].tables) return &hue_cache[i];
    return NULL;
}

static void hue_make(HueSlot *slot)
{
    TrackNodeLightTone look = { .look = 1, .own = 1, .light = (float)table_light->look_light };
    for (int k = 0; k < 3; k++) look.cast[k] = (float)slot->key[k] / HUE_STEPS;
    float grey[3], cast[3];
    zone_look(&look, grey, cast);
    const uint64_t t0 = frame_stats_tables_now_ns();
    modern_tunnel_tables_hue(tone_palette, grey, cast, tone_shown, slot->tables);
    slot->gain = grey[0];
    frame_stats_tables_note(TABLES_TONE, t0);
}

static HueSlot *hue_slot(const float hue[3])
{
    uint8_t key[3];
    for (int k = 0; k < 3; k++) key[k] = (uint8_t)(hue[k] * HUE_STEPS + 0.5f);
    for (int i = 0; i < hue_used; i++)
        if (memcmp(hue_cache[i].key, key, sizeof key) == 0) return &hue_cache[i];
    if (hue_used == HUE_CACHE) hue_replaced++;
    HueSlot *const slot = &hue_cache[hue_used < HUE_CACHE ? hue_used++ : (hue_next++ % HUE_CACHE)];
    if (hue_used > hue_most) hue_most = hue_used;
    memcpy(slot->key, key, sizeof key);
    slot->lamp_made = 0;
    hue_make(slot);
    static int said;
    if (!said) port_log("light hue: tables made\n"), said = 1;
    return slot;
}

/* a lamp texture's tables of that colour: the fixtures' dim parts take it as the walls do */
static const uint8_t (*hue_lamp_tables(const float hue[3], int lamp))[256]
{
    HueSlot *const slot = hue_slot(hue);
    if (!((slot->lamp_made >> lamp) & 1)) {
        view_lamps_table_make(lamp, (const uint8_t (*)[256])slot->tables, slot->lamp[lamp]);
        slot->lamp_made |= (uint8_t)(1u << lamp);
        static int said;
        if (!said) port_log("light hue: lamp tables made\n"), said = 1;
    }
    return (const uint8_t (*)[256])slot->lamp[lamp];
}

/* the palette moved only in entries the searches cannot pick (view_light_tables.c): the rows of `rows` of every table made so far again, the builders and inputs the lazy path has (the
 * tone_palette already the new one), so each table is what a full rebuild and a new request make. Each set is made again where it is. */
void tone_lamp_tables_patch(const uint8_t rows[256])
{
    modern_tables_rows_only(rows);
    for (int id = 0; light_effects != NULL && id < light_effects->tone_count && id < TRACK_NODE_LIGHT_TONES; id++) {
        const uint8_t made[3] = { tone_made[id][0], tone_made[id][1], tone_made[id][2] };
        tone_made[id][0] = tone_made[id][1] = tone_made[id][2] = 0;
        if (made[0]) (void)tone_get(id, 0);
        if (made[1]) (void)tone_get(id, 1);
        if (made[2]) (void)tone_get_unlit(id);
    }
    for (int tunnel = 0; tunnel < 2; tunnel++) {
        LampSlot *const cache = tunnel ? tunnel_lamp_cache : lamp_cache;
        const int used = tunnel ? tunnel_lamp_cache_used : lamp_cache_used;
        for (int i = 0; i < used; i++)
            for (int s = 1; s <= LAMP_STEPS; s++)
                if (cache[i].made >> s & 1) lamp_step_make(&cache[i], s, tunnel);
    }
    for (int i = 0; i < hue_used; i++) hue_make(&hue_cache[i]), hue_cache[i].lamp_made = 0;
    modern_tables_rows_only(NULL);
}

/* a node with tunnel on both sides of it (a mouth's own node is not one: its road polygons are the open road's) */
static int inside_tunnel(uint32_t n)
{
    const uint32_t nodes = light_effects->nodes;
    const uint8_t *const t = light_effects->tunnel;
    return t != NULL && t[n] && t[(n + 1) % nodes] && t[(n + nodes - 1) % nodes];
}

/* an open lamp beside a mouth also lights the gradient's steps outside it, whose tables are over the step's tone: those too, for every tone of the open road the lamp stands by. Up to the strength of two
 * such lamps on one polygon; more is made when asked */
static void prime_stepped_lamp(const TrackNodeLightLamp *l, int steps)
{
    float top = l->rgb[0] > l->rgb[1] ? l->rgb[0] : l->rgb[1];
    top = top > l->rgb[2] ? top : l->rgb[2];
    if (top <= 0.0f || light_effects->tone_id == NULL || light_effects->nodes == 0) return;
    const float mean[3] = { l->rgb[0] / top, l->rgb[1] / top, l->rgb[2] / top };
    const uint32_t nodes = light_effects->nodes;
    uint32_t seen = 0;   /* a bit a tone */
    const int reach = (int)light_effects->lamp_reach_nodes + 2;   /* as far as lamps_near takes the lamp */
    for (int d = -reach; d <= reach; d++) {
        const uint32_t n = (l->node + nodes + (uint32_t)d) % nodes;
        const int id = light_effects->tone_id[n];
        if (id <= 0 || id > light_effects->tone_count || (seen >> id & 1) || light_effects->tone[id - 1].look == 1 || inside_tunnel(n)) continue;
        seen |= 1u << id;
        for (int b = 0; b < LAMP_BUCKETS && lamp_cache_used < LAMP_CACHE; b++) {
            (void)lamp_add_get(mean, b, steps, 0, id);
            if (LAMP_BUCKET[b] >= 2.0f * top) break;
        }
    }
}

/* at race load (light_tables_prime): the tables the first frames ask for, made now so no frame pays for them. The same builders with the same inputs as the lazy path, so the pictures are the same:
 * every tone's road, tunnel and unlit sets, and each lamp colour (as a polygon under only that lamp reads it) at every strength bucket, as many steps as `steps` */
void tone_lamp_tables_prime(int steps)
{
    if (light_effects == NULL) return;
    for (int id = 0; id < light_effects->tone_count; id++) {
        (void)tone_get(id, 0);
        (void)tone_get(id, 1);
        (void)tone_get_unlit(id);
    }
    int open_done = 0, tunnel_done = 0;
    for (int i = 0; i < light_effects->lamp_n; i++) {
        const TrackNodeLightLamp *const l = &light_effects->lamps[i];
        float top = l->rgb[0] > l->rgb[1] ? l->rgb[0] : l->rgb[1];
        top = top > l->rgb[2] ? top : l->rgb[2];
        if (top <= 0.0f) continue;
        const float mean[3] = { l->rgb[0] / top, l->rgb[1] / top, l->rgb[2] / top };
        for (int b = 0; b < LAMP_BUCKETS; b++) {
            if (l->tunnel ? tunnel_done >= TUNNEL_LAMP_CACHE : open_done >= LAMP_CACHE) break;
            const int id = l->tunnel && light_effects->tone_id != NULL && light_effects->nodes > 0 ? light_effects->tone_id[l->node % light_effects->nodes] : 0;
            (void)lamp_add_get(mean, b, steps, l->tunnel != 0, own_look_tone(id));
            if (l->tunnel) tunnel_done++; else open_done++;
        }
    }
    for (int i = 0; i < light_effects->lamp_n; i++)
        if (!light_effects->lamps[i].tunnel) prime_stepped_lamp(&light_effects->lamps[i], steps);
}

/* the colour of the light over the tunnel polygon being drawn (its corners' nodes and places); 0 the old light's tables draw it */
static int polygon_hue(float hue[3])
{
    return track_light_xz_ok && tables_made && light_field_polygon_hue(light_effects, track_light_tunnel >> 3, track_light_node, (const double(*)[2])track_light_xz, hue);
}

/* port (the new light): the two tables a tunnel's polygon is drawn through and each corner's weight between them, in place of `lit`, its mean colour's: a pixel takes one or the other by the dither, so where two
 * colours of light meet no polygon's edge shows. 0 when `lit` is not a light colour's (a lamp texture's, a mouth step's, the old light's) */
int hue_polygon(const uint8_t (**lit)[256], const uint8_t (**to)[256], float weight[4])
{
    LightFieldHues h;
    if (hue_of(*lit) == NULL || (track_light_tunnel & 7) != 1 || !track_light_xz_ok || !tables_made
        || !light_field_polygon_hues(light_effects, track_light_tunnel >> 3, track_light_node, (const double(*)[2])track_light_xz, &h)) return 0;
    const HueSlot *const from = hue_slot(h.from);
    uint8_t key[3];
    memcpy(key, from->key, sizeof key);
    const HueSlot *const end = hue_slot(h.to);
    const int kept = memcmp(key, from->key, sizeof key) == 0;   /* a full cache may have made `to` in from's place */
    *lit = (const uint8_t (*)[256])(kept ? from : end)->tables;
    *to = (const uint8_t (*)[256])end->tables;
    for (int k = 0; k < 4; k++) weight[k] = end == from ? 0.0f : h.weight[k];
    return 1;
}

/* port (`lamp`): the heat of the lamps at the polygon being drawn's four corners (the sum of their falloffs at each corner's place in the world, 0 none; a bucket's share of 1), and the step tables of the lamps'
 * colour at the strength the polygon's strongest corner takes (as many as its hottest corner reaches). 0 when no lamp reaches it, or it is a tunnel's or a tone's: those keep their own tables. The light then
 * grades per pixel through the steps as the heat does between the corners. */
static int lamp_polygon_in(int tunnel, float heat[4], const uint8_t (**top)[256])
{
    if (light_effects == NULL || light_effects->lamp_n <= 0 || !track_light_xz_ok || ((track_light_tunnel & 7) == 1) != (tunnel != 0) || !tables_made) return 0;
    float hue[3];
    if (tunnel && polygon_hue(hue)) return 0;   /* port (the new light): the lamps are in the sum and its colour, no pool over it */
    int idx[LAMP_NEAR];
    int n = light_field_lamps_near(light_effects, track_light_node, idx, LAMP_NEAR);
    if (tunnel) {   /* port (tunnel_lamps): a tunnel's polygons take the tunnel's lamps only (the street lamps' light stays out of it) */
        int kept = 0;
        for (int i = 0; i < n; i++)
            if (light_effects->lamps[idx[i]].tunnel) idx[kept++] = idx[i];
        n = kept;
    }
    if (n == 0) return 0;
    float rgb[4][3], strongest = 0.0f, mean[3] = { 0, 0, 0 };
    for (int k = 0; k < 4; k++) {
        heat[k] = light_field_lamp_at(light_effects, idx, n, track_light_xz[k][0], track_light_xz[k][1], rgb[k]);
        strongest = heat[k] > strongest ? heat[k] : strongest;
        for (int c = 0; c < 3; c++) mean[c] += rgb[k][c] * heat[k];
    }
    if (strongest < 0.02f) return 0;   /* a pool's last sliver is not worth the warm path */
    float top_channel = 0.0f;
    for (int c = 0; c < 3; c++) top_channel = mean[c] > top_channel ? mean[c] : top_channel;
    for (int c = 0; c < 3; c++) mean[c] /= top_channel;
    int bucket = 0;
    while (bucket < LAMP_BUCKETS - 1 && LAMP_BUCKET[bucket] < strongest) bucket++;
    float hottest = 0.0f;
    for (int k = 0; k < 4; k++) {
        heat[k] = heat[k] / LAMP_BUCKET[bucket] < 1.0f ? heat[k] / LAMP_BUCKET[bucket] : 1.0f;
        hottest = heat[k] > hottest ? heat[k] : hottest;
    }
    const int steps = (int)(hottest * LAMP_STEPS + 0.5f);
    if (steps < 1) return 0;   /* under half a step everywhere: the lit tables, as the pixels would take them */
    const int open_tone = track_light_tunnel >> 3;   /* a zone's look (look 1) is a tunnel's only: the open road under it has the lit tables */
    const int over = open_tone > 0 && open_tone <= light_effects->tone_count && light_effects->tone[open_tone - 1].look != 1 ? open_tone : 0;
    *top = lamp_add_get(mean, bucket, steps, tunnel, tunnel ? own_look_tone(open_tone) | (beam_full ? LAMP_FULL : 0) : over);
    return 1;
}

/* port (tunnel beam): the headlights' beam on a polygon of a file's tunnel, at its corners' places: out = L + (1 - L) x beam, L the surfaces' light (the table's share times the corner's byte). Where the beam
 * reaches, `tables` become the look's at full light and `dark` carries all of L and the beam; where it does not, nothing changes. A tunnel lit at full or more takes none. Sets whether the lamps' tables
 * that follow are over full light too */
static int wall_polygon;   /* the polygon being drawn is a wall or a ceiling, not the road's surface */
const uint8_t *beam_open_light;   /* the open road's own light (bytes) at the four corners of a mouth's outside step, NULL when not known */

/* a polygon is the road's surface when it lies flat under the eye (camera space: y up); everything else of a tunnel is its walls, the ceiling too */
void tunnel_polygon(const int32_t *const cam[4])
{
    double a[3], b[3];
    for (int k = 0; k < 3; k++) a[k] = (double)cam[2][k] - cam[0][k], b[k] = (double)cam[3][k] - cam[1][k];
    const double n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    const double height = (double)cam[0][1] + cam[1][1] + cam[2][1] + cam[3][1];
    const int by_world = track_light_xz_ok ? light_field_road(light_effects, (const int32_t (*)[3])track_light_world, cam) : -1;   /* port (the new light): by the place in the world, so a camera that looks down takes no road for a wall */
    wall_polygon = by_world >= 0 ? !by_world : !(height < 0.0 && n[1] * n[1] > 0.5 * (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]));
}

/* port (walls word): the walls' light as a share of the road's, coming in over a mouth's gradient step by the step's blend */
static void tunnel_walls(float dark[4])
{
    const int id = track_light_tunnel >> 3;
    const int blend = id > 0 && id <= light_effects->tone_count && light_effects->tone[id - 1].look == 2 ? light_effects->tone[id - 1].blend : 100;
    const float share = 1.0f + (float)((track_node_light_wall_percent_at(light_effects, track_light_node[0]) - 100) * blend) / 10000.0f;
    for (int k = 0; k < 4; k++) {
        const float wall = MODERN_FOG_LEVELS - 1 - (MODERN_FOG_LEVELS - 1 - dark[k]) * share;
        dark[k] = wall > 0.0f ? wall : 0.0f;
    }
}

/* the open road by a mouth takes no light from the glow behind a car: the road behind it would turn light just as it goes in */
static int ahead_of_a_car(const HeadlightPool *pool, double x, double z)
{
    for (int i = 0; pool->cone && i < pool->count && i < HEADLIGHT_MAX; i++)
        if ((x - pool->cone_x[i]) * pool->cone_hx[i] + (z - pool->cone_z[i]) * pool->cone_hz[i] > 0.0) return 1;
    return !pool->cone;
}

void tunnel_beam(const uint8_t (**tables)[256], float dark[4])
{
    beam_full = 0;
    if (light_effects == NULL || !light_effects->open_tunnel || !light_effects->look_set || !tables_made) return;
    const int step = track_light_tunnel >> 3;   /* the polygon's tone, plus one: a tunnel's own look, or a mouth's gradient step */
    const int tone = step > 0 && step <= light_effects->tone_count && light_effects->tone[step - 1].look ? step : 0;
    const int base = track_light_tunnel & 7;
    /* a tunnel's polygon; and by day the open road's darkened steps at a mouth, so it is not darker just outside than inside (at night the open road's bytes hold the beam already) */
    const int mouth_step = base == 0 && light_effects->pool == NULL && tone > 0 && light_effects->tone[tone - 1].look >= 2;
    if (base != 1 && !mouth_step) return;
    if (base == 1 && wall_polygon) tunnel_walls(dark);
    if (base == 1 && light_field_beam_in_points(light_effects)) return;   /* port (the new light, phase 4): the headlights are in the corners' light already */
    if (!track_light_xz_ok) return;
    const HeadlightPool *const pool = light_effects->pool != NULL ? light_effects->pool : light_effects->tunnel_pool;
    if (pool == NULL || pool->count <= 0) return;
    float share;
    const uint8_t (*full)[256];
    if (mouth_step && light_effects->tone[tone - 1].look == 3) {
        share = 1.0f, full = *tables;   /* the road's own tables: a dim row or the mouth's darkening is all in the corners' bytes */
    } else if (*tables == (const uint8_t (*)[256])tunnel_tables) {
        share = tone_tunnel_tint[0] / full_gain(), full = (const uint8_t (*)[256])unlit_tables;
    } else if (tone > 0 && *tables == (const uint8_t (*)[256])tone_get(tone - 1, base == 1)) {
        float grey[3], cast[3];
        zone_look(&table_light->tone[tone - 1], grey, cast);
        share = grey[0] / full_gain(), full = (const uint8_t (*)[256])tone_get_unlit(tone - 1);
    } else if (hue_of(*tables) != NULL) {   /* port (the new light): the tables of the light's own colour are at full light or over it */
        share = fmaxf(hue_of(*tables)->gain / full_gain(), 1.0f), full = *tables;
    } else {
        return;   /* a texture of its own (a lamp, a window): it keeps its tables */
    }
    if (full == NULL) return;
    /* out = L + (1 - L) x beam on the surface's light L. A tunnel darker than full light is drawn over the full-light tables; one brighter keeps its own, which hold its share */
    const float unit = share < 1.0f ? 1.0f : share;
    /* the open road's own light in the units of `full` (a look-3 step's tables hold the step's gain; the others are full light): it takes no pool by day, dawn or dusk, so the beam on a mouth's outside step
     * only gives that back, never more */
    const float open_road = mouth_step ? 1.0f / (full == *tables ? step_gain(&light_effects->tone[tone - 1]) : full_gain()) : 0.0f;
    float beam[4], most = 0.0f;
    for (int k = 0; k < 4; k++) {
        const int lift = pool->cone ? headlight_pool_lift_xz(pool, track_light_xz[k][0], track_light_xz[k][1]) : headlight_pool_beam(pool, track_light_node[k]);
        beam[k] = mouth_step && !ahead_of_a_car(pool, track_light_xz[k][0], track_light_xz[k][1]) ? 0.0f : (float)lift / 256.0f;
        most = beam[k] > most ? beam[k] : most;
    }
    if (most <= 0.0f) return;
    for (int k = 0; k < 4; k++) {
        const float surface = share * (1.0f - dark[k] / (MODERN_FOG_LEVELS - 1));
        float out = surface < 1.0f ? surface + (1.0f - surface) * beam[k] : surface;
        const float open = open_road * (beam_open_light != NULL ? (float)beam_open_light[k] / 255.0f : 1.0f);
        if (mouth_step && out > open) out = surface > open ? surface : open;
        dark[k] = (1.0f - out / unit) * (MODERN_FOG_LEVELS - 1);
    }
    if (share < 1.0f) *tables = full, beam_full = 1;
}

int lamp_polygon(float heat[4], const uint8_t (**top)[256]) { return lamp_polygon_in(0, heat, top); }

/* the street lamps' light goes over `tables`: the plain lit ones, or the tone's of an open polygon that has one (not a texture's own, not a lamp pool's) */
int lamp_takes(const uint8_t (*tables)[256])
{
    const int tone = track_light_tunnel >> 3;
    if (tables == (const uint8_t (*)[256])lit_tables) return 1;
    return (track_light_tunnel & 7) == 0 && tone > 0 && tables == (const uint8_t (*)[256])tone_get(tone - 1, 0);
}

/* port (tunnel_lamps): the same for a polygon of a tunnel (track_light_tunnel 1, no scene tone): the tunnel's lamps' pools, ADDED over the tunnel's own light */
int lamp_polygon_tunnel(float heat[4], const uint8_t (**top)[256]) { return lamp_polygon_in(1, heat, top); }

/* the tables of the polygon being drawn: its scene tone's (`tone`, above the class's 3 bits), a tunnel's (track_light_tunnel 1), a lamp pool's (2..5), the road's */
static uint8_t (*light_tables(void))[256]
{
    const int base = track_light_tunnel & 7, tone = track_light_tunnel >> 3;
    float hue[3];
    if (base == 1 && polygon_hue(hue)) return hue_slot(hue)->tables;
    if (tone > 0) {
        uint8_t (*t)[256] = tone_get(tone - 1, base == 1);
        if (t != NULL) return t;
    }
    if (base == 1) return tunnel_tables;
    if (base >= 2 && pool_ready) return pool_tables[(base - 2) & 3];
    return base ? tunnel_tables : lit_tables;
}

const uint8_t (*lit_tables_for(const FshEntry *texture))[256]
{
    const int lamp = view_lamps_of(texture);
    for (int i = 0; i < street_count; i++)
        if (street_bitmap[i] != NULL && texture == street_bitmap[i]) return street_tables;
    for (int i = 0; i < window_count; i++)
        if (window_bitmap[i] != NULL && texture == window_bitmap[i]) return window_tables;
    if (lamp < 0) return light_tables();
    float hue[3];
    if ((track_light_tunnel & 7) == 1 && polygon_hue(hue)) return hue_lamp_tables(hue, lamp);
    const int base = track_light_tunnel & 7, tone = base == 1 ? own_look_tone(track_light_tunnel >> 3) : 0;
    return tone > 0 ? view_lamps_table_over(lamp, tone - 1, (const uint8_t (*)[256])tone_get(tone - 1, 1)) : (const uint8_t (*)[256])view_lamps_table(lamp);
}

const uint8_t *lit_table_for(const FshEntry *texture)
{
    return lit_active && (lit_level > 0 || lit_tinted) ? lit_tables_for(texture)[lit_level] : NULL;
}

const uint8_t *lit_table(void) { return lit_active && (lit_level > 0 || lit_tinted) ? light_tables()[lit_level] : NULL; }

/* port (reflectors): the masks come from the track (track_mask.h's track_mask_for, which the loader fills); the textures are registered once per loaded art, the lamps' state each frame */
static const uint8_t *(*reflect_mask_for)(const TrackTexture *t) = track_mask_for;
int reflect_lamps_on, reflect_dark;
double reflect_x, reflect_z, reflect_hx, reflect_hz;

void ported_view_set_reflect_masks(const uint8_t *(*mask_for)(const TrackTexture *t))
{
    reflect_mask_for = mask_for;
    reflect_pass_forget_art();
}

static void reflect_register(const TrackArt *art)
{
    const int count = reflect_pass_register_art(art, reflect_mask_for);
    if (count >= 0) port_log_detail("reflectors: %d textures with a mask\n", count);
}

/* the frame's state, before the track is drawn */
void reflect_frame(const TrackArt *art)
{
    if (!port_reflectors() || art == NULL) {
        reflect_pass_forget_art();
        reflect_pass_frame(0, 0, 0, 1, 0, 0, NULL);
        return;
    }
    reflect_register(art);
    const LampEntries lamps = drive_lamps_get_entries();
    reflect_pass_set_entries(street_count > 0 ? street_entry : NULL, window_count > 0 ? window_entry : 0, lamps.brake_lit, lamps.position, lamps.headlight, lamps.reverse);
    reflect_pass_frame(reflect_lamps_on, reflect_x, reflect_z, reflect_hx, reflect_hz, reflect_dark, art->palette);
}

static int reflect_thin_now;   /* the thinning of the polygon reflect_level_here saw last */

/* port (reflectors, reflect_pass.h): the step of shine (0 none) of the polygon being drawn: an object at its own place, a road polygon at the mean of its corners' ground places */
int reflect_level_here(void)
{
    if (!reflect_pass_active()) return 0;
    double x, z, height = 0.0;
    if (track_port_object_at != NULL) {
        x = track_port_object_at[0] / 65536.0, z = track_port_object_at[2] / 65536.0;
        height = 1.0;   /* a sign's face is about this far over the foot the object is placed by */
    } else if (track_light_xz_ok) {
        x = (track_light_xz[0][0] + track_light_xz[1][0] + track_light_xz[2][0] + track_light_xz[3][0]) / 4.0;
        z = (track_light_xz[0][1] + track_light_xz[1][1] + track_light_xz[2][1] + track_light_xz[3][1]) / 4.0;
    } else return 0;
    const int gain = reflect_pass_gain(x, z, height);
    reflect_thin_now = reflector_thin(gain);
    return reflector_level(gain);
}

int reflect_thin_here(void) { return reflect_thin_now; }

/* 004f9e94 = 004254e8 -> 00425210: 00486950 / 00487180 */
static void draw_uv_base(void *user, const FshEntry *texture, const int32_t uv[8], const int32_t screen[8])
{
    view_lamps_note(texture, uv, screen);
    view_pick_note(texture, screen);   /* port (light_edit): the aim */
    street_halo_note(texture, screen);
    const uint8_t *lit = lit_table_for(texture);
    if (lit != NULL) quad_draw_mode(user, texture, uv, screen, transparent(texture) ? MAP_REMAP_TRANSPARENT : MAP_REMAP, lit);
    else quad_draw(user, texture, uv, screen, transparent(texture));
}

static void draw_uv_polygon(void *user, const FshEntry *texture, const int32_t uv[8], const int32_t screen[8])
{
    draw_uv_base(user, texture, uv, screen);
    if (!reflect_pass_active()) return;
    const FshEntry *copy = reflect_pass_copy(texture);
    const int level = copy != NULL ? reflect_level_here() : 0;
    if (level > 0) street_halo_note_lit(texture, screen);
    if (level > 0) quad_draw_mode(user, reflect_pass_thin_copy(copy, reflect_thin_here()), uv, screen, MAP_REMAP_TRANSPARENT, reflect_pass_table(level));   /* port (reflectors) */
}

void draw_uv(void *user, const FshEntry *texture, const int32_t uv[8], const int32_t screen[8])
{
    draw_uv_polygon(user, texture, uv, screen);
    view_lamps_probe(user);   /* port (lamp_flares): once the whole polygon is drawn, its reflectors too */
}

int modern;  /* port: EXTRAS' Modern 3D (ported_view_set_modern) */

void ported_view_set_modern(int on) { modern = on != 0; }

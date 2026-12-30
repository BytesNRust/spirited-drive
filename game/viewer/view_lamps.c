/* port (the tunnel lamps, tunnel_lamp_textures.h; lamp_flares): the lamp textures of the frame, their tables and the halos drawn round them, moved out of
 * ported_view.c. The state is the lamps the track file names, the bitmaps they are drawn on and the halos noted while the frame was drawn. */
#include "game/viewer/view_lamps.h"
#include "game/race/track_node_light.h"

#include "game/gfx/quad.h"
#include "game/gfx/raster_record.h"
#include "game/race/lamp_flare.h"
#include "game/sys/palette.h"
#include "game/sys/port_log.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* port (the tunnel lamps, tunnel_lamp_textures.h): the lamp textures of the frame, by their bitmaps, and the darkening tables that let their fitting's
 * colours through; remade with `lit_tables` */
enum { LAMPS_MAX = VIEW_LAMPS_MAX, LAMP_VARIANTS = 2 * TRACK_TEXTURE_VARIANTS };   /* the slot's, then those of its lighter copy (track_shade.h) */
static TunnelLampTexture lamp_spec[LAMPS_MAX];
static int lamp_count;
static const FshEntry *lamp_bitmap[LAMPS_MAX][LAMP_VARIANTS];
static uint8_t lamp_tables[LAMPS_MAX][MODERN_FOG_LEVELS][256];
/* the same over a tunnel's own look (view_tables.c), a tone's each, made when first drawn and dropped with the tables */
static uint8_t zone_lamp_tables[TRACK_NODE_LIGHT_TONES][LAMPS_MAX][MODERN_FOG_LEVELS][256];
static uint8_t zone_lamp_made[TRACK_NODE_LIGHT_TONES][LAMPS_MAX];

void ported_view_set_tunnel_lamps(const TunnelLampTexture *lamps, int count)
{
    lamp_count = lamps != NULL && count > 0 ? (count < LAMPS_MAX ? count : LAMPS_MAX) : 0;
    for (int i = 0; i < lamp_count; i++) lamp_spec[i] = lamps[i];
}

/* port (lamp_flares): the tunnel lamps' glow. Each lamp texture's polygon drawn notes where the lamp's rectangle lies on the screen (the rectangle's centre
 * across the polygon's corners); once the 3D is done a halo is drawn at each that nothing nearer covers and that shows one of the lamp's own colours at that pixel
 * (the colours stay unchanged through the lamp tables, shared entries or not), by day and by night. */
static int flare_on;   /* port (lamp_flares): a soft halo round a lit brake light and the tunnel lamps (lamp_flare.h) */
/* A halo's strength follows how much of the lamp's own light shows at its centre (lamp_flare.h's lamp_fade_*): the lamp's texels are 60..137 % of its glow from one frame to the next as it moves,
 * the road's asphalt and paint that share its colours are 46 %, and a small far lamp (4..20 px) shows a bright texel in one frame and none in the next. A halo climbs to its target and falls from it
 * by steps, and is the same halo as the last frame's when it is within lamp_fade_match_px of it, so no lamp blinks. */
enum { TUNNEL_FLARES_MAX = 128 };
typedef struct { int lamp, x, y, level, miss, vx, vy, id; } ShownFlare;   /* vx, vy: the pixels it moved in the frame it was matched: a lamp near the edge moves several a frame */
static ShownFlare shown_prev[TUNNEL_FLARES_MAX];   /* the halos drawn in the frame before, with their strength */
static int shown_prev_count, halo_ids;
/* A halo is of a lamp nothing was drawn over: right after its polygon the pixels in a cross at the halo's centre are kept (view_lamps_probe), and when the 3D is done they must still be there (two may
 * differ: the next polygon's edge). A test by the lamp's colours alone found hidden lamps "showing" on the mountain or the road in front of them, which share their palette entries. Nothing is
 * written to the picture for it, so smoke, shadows and the cars' halos over a lamp blend with the picture as before. */
enum { FLARE_PROBES = 5, FLARE_PROBES_MAY_DIFFER = 2 };
static const int PROBE_DX[FLARE_PROBES] = { 0, -1, 1, 0, 0 }, PROBE_DY[FLARE_PROBES] = { 0, 0, 0, -1, 1 };
typedef struct { int lamp, x, y, size, kept; uint8_t under[FLARE_PROBES]; } TunnelFlare;   /* kept: a bit per probe inside the clip */
static TunnelFlare tunnel_flares[TUNNEL_FLARES_MAX];
static int tunnel_flare_count;
static int probed_count;     /* the flares of this frame whose pixels are kept */
static int frame_open;       /* between the frame's start and its halos: the mirror's later pass draws lamps too, on another picture */
static uint8_t lamp_exempt_set[LAMPS_MAX][256];
static uint8_t lamp_remapped[256];   /* view_lamps_set_remapped */
static uint8_t lamp_glow[LAMPS_MAX];   /* each lamp's brightest colour: the halo's */

void view_lamps_set_remapped(const uint8_t remapped[256])
{
    if (remapped != NULL) memcpy(lamp_remapped, remapped, sizeof lamp_remapped);
    else memset(lamp_remapped, 0, sizeof lamp_remapped);
}

/* the colours the lamp's texels show: its texture's, less those the night moved out of it (the lamp's texels are in the entries of their own now, which are the lamp's alone) */
static void exempt_colours(const TunnelLampTexture *lamp, const FshEntry *t, uint8_t exempt[256])
{
    tunnel_lamp_texture_exempt(lamp, t != NULL ? t->payload : NULL, t != NULL ? t->width : 0, t != NULL ? t->height : 0, exempt);
    for (int c = 0; c < 256; c++)
        if (lamp_remapped[c]) exempt[c] = 0;
}

void view_lamps_note(const FshEntry *texture, const int32_t uv[8], const int32_t screen[8])
{
    if (!flare_on || tunnel_flare_count >= TUNNEL_FLARES_MAX) return;
    const int lamp = view_lamps_of(texture);
    if (lamp < 0) return;
    const TunnelLampTexture *const l = &lamp_spec[lamp];
    const int tw = (int16_t)texture->width, th = (int16_t)texture->height;
    const int x1 = l->rect[2] < tw ? l->rect[2] + 1 : tw, y1 = l->rect[3] < th ? l->rect[3] + 1 : th;
    const double cu = 65536.0 * (l->rect[0] + x1) / 2, cv = 65536.0 * (l->rect[1] + y1) / 2;
    /* the polygon's uv is affine on the corners 0, 1 and 3 (any rotation or mirroring of the texture): solve uv0 + a (uv1 - uv0) + b (uv3 - uv0) = (cu, cv) */
    const double e1u = (double)uv[2] - uv[0], e1v = (double)uv[3] - uv[1], e2u = (double)uv[6] - uv[0], e2v = (double)uv[7] - uv[1];
    const double det = e1u * e2v - e1v * e2u;
    if (fabs(det) < 1) return;
    const double ru = cu - uv[0], rv = cv - uv[1];
    const double a = (ru * e2v - rv * e2u) / det, b = (e1u * rv - e1v * ru) / det;
    if (a < 0 || a > 1 || b < 0 || b > 1) return;
    double p[2];
    for (int k = 0; k < 2; k++) {
        const double top = screen[k] + (screen[2 + k] - screen[k]) * a, bottom = screen[6 + k] + (screen[4 + k] - screen[6 + k]) * a;
        p[k] = top + (bottom - top) * b;
    }
    const double quad_w = hypot((double)screen[2] - screen[0], (double)screen[3] - screen[1]);
    const double rect_w = (double)(x1 - l->rect[0]) * 65536.0, edge_u = hypot(e1u, e1v);
    tunnel_flares[tunnel_flare_count++] = (TunnelFlare){ lamp, (int)lrint(p[0]), (int)lrint(p[1]), (int)lrint(quad_w * rect_w / edge_u), 0, { 0 } };
}

void view_lamps_note_full(const FshEntry *texture, const int32_t screen[8])
{
    const int32_t right = ((int32_t)(int16_t)texture->width << 16) - 1, bottom = ((int32_t)(int16_t)texture->height << 16) - 1;
    const int32_t uv[8] = { 0, 0, right, 0, right, bottom, 0, bottom };
    view_lamps_note(texture, uv, screen);
}

void view_lamps_note_cam(const FshEntry *texture, const View *view, const int32_t uv[8], const int32_t *const cam[4])
{
    if (!flare_on || view == NULL || view_lamps_of(texture) < 0) return;
    int32_t screen[8];
    for (int i = 0; i < 4; i++) {
        const double z = cam[i][2];
        if (!(z >= view->near_z) || !(z > 0)) return;   /* its screen place is unknown: a lamp this near is off the screen's middle anyway */
        screen[2 * i] = (int32_t)lrint(view->centre_x + (double)cam[i][0] * view->focal_x / z);
        screen[2 * i + 1] = (int32_t)lrint(view->centre_y - (double)cam[i][1] * view->focal_x / z);
    }
    view_lamps_note(texture, uv, screen);
}

/* the lamp `texture` is, or -1 */
int view_lamps_of(const FshEntry *texture)
{
    for (int i = 0; i < lamp_count; i++)
        for (int v = 0; v < LAMP_VARIANTS; v++)
            if (lamp_bitmap[i][v] == texture) return i;
    return -1;
}

/* lamp `i`'s bitmaps: its slot's variants and, when a tunnel draws a lighter copy of it (track_shade.h), the copy's */
static void lamp_bitmaps(const TrackArt *art, int i)
{
    const int slot = lamp_spec[i].slot;
    int copy = 0;
    while (copy < art->shade_count && art->shade_of[copy] != slot) copy++;
    for (int v = 0; v < LAMP_VARIANTS; v++) {
        const TrackTexture *t = NULL;
        if (slot >= 0 && slot < TRACK_TEXTURE_SLOTS) {
            if (v < TRACK_TEXTURE_VARIANTS) t = &art->slots[slot][v];
            else if (copy < art->shade_count) t = &art->shade[copy][v - TRACK_TEXTURE_VARIANTS];
        }
        lamp_bitmap[i][v] = t != NULL && t->present ? &t->bitmap : NULL;
    }
}

/* port (lamp_flares): the lamp textures and their colours when the light's tables are not made (the light is off but the lamps are set) */
void view_lamps_textures(const TrackArt *art)
{
    for (int i = 0; i < lamp_count; i++) {
        lamp_bitmaps(art, i);
        const FshEntry *t = lamp_bitmap[i][0];
        exempt_colours(&lamp_spec[i], t, lamp_exempt_set[i]);
        int best = -1, best_sum = -1;
        for (int c = 0; c < 256; c++) {
            const uint8_t *const q = art->palette + 3 * c;
            const int hi = q[0] > q[1] ? (q[0] > q[2] ? q[0] : q[2]) : (q[1] > q[2] ? q[1] : q[2]), lo = q[0] < q[1] ? (q[0] < q[2] ? q[0] : q[2]) : (q[1] < q[2] ? q[1] : q[2]);
            const int sum = lamp_exempt_set[i][c] ? q[0] + q[1] + q[2] + 3 * (hi - lo) : -1;   /* bright, and the colour rather than the white glare */
            if (sum > best_sum) best = c, best_sum = sum;
        }
        lamp_glow[i] = (uint8_t)(best >= 0 ? best : 0);
    }
}

/* port: the lamps' textures of this track in each of their variants, and their tables from the world's tunnel tables and the colours each shows
 * (cheap: a texture and 16 tables) */
void view_lamps_make_tables(const TrackArt *art, const uint8_t (*tunnel_tables)[256])
{
    memset(zone_lamp_made, 0, sizeof zone_lamp_made);
    for (int i = 0; i < lamp_count; i++) lamp_bitmaps(art, i);   /* the lamp textures of this track, in each of their variants */
    for (int i = 0; i < lamp_count; i++) {   /* the lamps' tables from the world's and the colours each shows (cheap: a texture and 16 tables) */
        const FshEntry *t = lamp_bitmap[i][0];
        uint8_t exempt[256];
        exempt_colours(&lamp_spec[i], t, exempt);
        tunnel_lamp_texture_tables(exempt, (const uint8_t (*)[256])tunnel_tables, MODERN_FOG_LEVELS, lamp_tables[i]);   /* lamps hang in tunnels: their dim parts are cast too */
        memcpy(lamp_exempt_set[i], exempt, sizeof exempt);
        int best = -1, best_sum = -1;
        for (int c = 0; c < 256; c++) {
            const uint8_t *const q = art->palette + 3 * c;
        const int hi = q[0] > q[1] ? (q[0] > q[2] ? q[0] : q[2]) : (q[1] > q[2] ? q[1] : q[2]), lo = q[0] < q[1] ? (q[0] < q[2] ? q[0] : q[2]) : (q[1] < q[2] ? q[1] : q[2]);
        const int sum = exempt[c] ? q[0] + q[1] + q[2] + 3 * (hi - lo) : -1;
            if (sum > best_sum) best = c, best_sum = sum;
        }
        lamp_glow[i] = (uint8_t)(best >= 0 ? best : 0);
    }
}

void view_lamps_probe(const QuadTarget *t)
{
    for (; frame_open && probed_count < tunnel_flare_count; probed_count++) {
        TunnelFlare *const f = &tunnel_flares[probed_count];
        for (int k = 0; k < FLARE_PROBES; k++) {
            const int x = f->x + PROBE_DX[k], y = f->y + PROBE_DY[k];
            if (x < t->clip_left || x >= t->clip_right || y < t->clip_top || y >= t->clip_bottom) continue;
            raster_probe_read(t, x, y, &f->under[k]);
            f->kept |= 1 << k;
        }
    }
}

/* covered[i]: something was drawn over flare i since its polygon */
static void find_covered(const QuadTarget *t, uint8_t covered[TUNNEL_FLARES_MAX])
{
    for (int i = 0; i < tunnel_flare_count; i++) {
        const TunnelFlare *const f = &tunnel_flares[i];
        int differ = 0;
        for (int k = 0; k < FLARE_PROBES; k++)
            if (f->kept & (1 << k)) differ += t->pixels[(size_t)(f->y + PROBE_DY[k]) * (size_t)t->pitch + (size_t)(f->x + PROBE_DX[k])] != f->under[k];
        covered[i] = differ > FLARE_PROBES_MAY_DIFFER;
    }
}

typedef struct { int d, flare, prev; } Pair;

static int pair_nearer(const void *a, const void *b)
{
    const Pair *p = a, *q = b;
    return p->d != q->d ? p->d - q->d : p->flare != q->flare ? p->flare - q->flare : p->prev - q->prev;
}

/* match[i]: which of the last frame's halos (shown_prev) the flare i is the same lamp as: of the pairs of one lamp within lamp_fade_match_px of the flare's size, the nearest first, and each halo and each flare once */
static void match_flares(const uint8_t covered[TUNNEL_FLARES_MAX], int match[TUNNEL_FLARES_MAX])
{
    enum { PAIRS_MAX = 4096, COVERED_LAST = 1 << 20 };
    static Pair pairs[PAIRS_MAX];
    int count = 0;
    uint8_t taken[TUNNEL_FLARES_MAX] = { 0 };
    for (int i = 0; i < tunnel_flare_count; i++) {
        match[i] = -1;
        for (int k = 0; k < shown_prev_count && count < PAIRS_MAX; k++) {
            const TunnelFlare *f = &tunnel_flares[i];
            const int dx = abs(shown_prev[k].x - f->x), dy = abs(shown_prev[k].y - f->y), px = abs(shown_prev[k].x + shown_prev[k].vx - f->x), py = abs(shown_prev[k].y + shown_prev[k].vy - f->y);
            const int still = dx > dy ? dx : dy, moved = px > py ? px : py, d = still < moved ? still : moved;   /* where it was, or where it was going */
            if (shown_prev[k].lamp == f->lamp && d <= lamp_fade_match_px(f->size)) pairs[count++] = (Pair){ d + (covered[i] ? COVERED_LAST : 0), i, k };   /* a covered lamp takes no shown one's halo */
        }
    }
    qsort(pairs, (size_t)count, sizeof pairs[0], pair_nearer);
    for (int n = 0; n < count; n++)
        if (match[pairs[n].flare] < 0 && !taken[pairs[n].prev]) match[pairs[n].flare] = pairs[n].prev, taken[pairs[n].prev] = 1;
}

/* port (lamp_flares): the halos of the tunnel lamps noted this frame (tunnel_flare_note), over the finished 3D */
void view_lamps_draw(const QuadTarget *t, const uint8_t palette[768])
{
    frame_open = 0;
    if (!flare_on || tunnel_flare_count <= 0 || t == NULL || t->pixels == NULL) {
        shown_prev_count = 0;   /* no lamp this frame: nothing lingers into the next */
        return;
    }
    static const int PERCENT[LAMP_FLARE_LEVELS] = { 30, 60, 100 };
    const uint8_t *const usable = palette_usable();
    const uint8_t *const emissive = palette_emissive();   /* at night the lamp's texels are in entries of their own (drive_light_lamps_night), emissive: they are the lamp too */
    /* the halos' colour maps of each lamp: made again only when what they are made from changed (the palette, the usable entries, the lamp's colours or glow) */
    static uint8_t maps[LAMPS_MAX][LAMP_FLARE_LEVELS][256];
    static struct { uint8_t palette[768], usable[256], exempt[256], entry; int valid; } made_from[LAMPS_MAX];
    int made[LAMPS_MAX] = { 0 };
    ShownFlare shown_next[TUNNEL_FLARES_MAX];
    int shown_next_count = 0;
    static int trace = -1, trace_frame;
    if (trace < 0) trace = getenv("TNFS_LAMP_FLARE_TRACE") != NULL;
    trace_frame++;
    uint8_t covered[TUNNEL_FLARES_MAX];
    find_covered(t, covered);
    int match[TUNNEL_FLARES_MAX];   /* the last frame's halo each lamp of this frame is the same one as, -1 none: the nearest pairs first, each halo taken once */
    match_flares(covered, match);
    for (int i = 0; i < tunnel_flare_count; i++) {
        const TunnelFlare *f = &tunnel_flares[i];
        if (f->x < t->clip_left || f->x >= t->clip_right || f->y < t->clip_top || f->y >= t->clip_bottom) continue;
        const uint8_t entry = lamp_glow[f->lamp];
        const uint8_t *const glow = palette + 3 * entry;
        const int glow_sum = glow[0] + glow[1] + glow[2];
        int best = 0;   /* the brightest of the lamp's colours (and the night's emissive entries) within two pixels of its centre, in percent of the glow's: else what is nearer covers it. The colours alone are shared with the road's asphalt and paint, so a lamp in a tunnel behind a crest was found "showing" on the road in front of it */
        for (int dy = -2; dy <= 2; dy++)
            for (int dx = -2; dx <= 2; dx++) {
                const int x = f->x + dx, y = f->y + dy;
                if (x < t->clip_left || x >= t->clip_right || y < t->clip_top || y >= t->clip_bottom) continue;
                const uint8_t px = t->pixels[(size_t)y * (size_t)t->pitch + (size_t)x];
                if (!(lamp_exempt_set[f->lamp][px] || emissive[px]) || glow_sum <= 0) continue;
                const uint8_t *const q = palette + 3 * px;
                const int percent = (q[0] + q[1] + q[2]) * 100 / glow_sum;
                if (percent > best) best = percent;
            }
        int level = 0, miss = 0;
        int vx = 0, vy = 0, id = ++halo_ids;   /* id: a halo's number while it lasts (the trace tells them apart) */
        if (match[i] >= 0) {
            const ShownFlare *const was = &shown_prev[match[i]];
            level = was->level, miss = was->miss, id = was->id, --halo_ids;
            vx = f->x - was->x, vy = f->y - was->y;
            vx = vx > LAMP_FADE_SPEED_MAX_PX ? LAMP_FADE_SPEED_MAX_PX : vx < -LAMP_FADE_SPEED_MAX_PX ? -LAMP_FADE_SPEED_MAX_PX : vx;
            vy = vy > LAMP_FADE_SPEED_MAX_PX ? LAMP_FADE_SPEED_MAX_PX : vy < -LAMP_FADE_SPEED_MAX_PX ? -LAMP_FADE_SPEED_MAX_PX : vy;
        }
        if (covered[i]) level = lamp_fade_covered(level, &miss);   /* what shows at its centre is another thing */
        else level = lamp_fade_step(level, lamp_fade_target(best, level > 0), &miss);
        if (level < LAMP_FADE_MIN_LEVEL) continue;
        if (shown_next_count < TUNNEL_FLARES_MAX) shown_next[shown_next_count++] = (ShownFlare){ f->lamp, f->x, f->y, level, miss, vx, vy, id };
        if (trace) port_log("flare_trace: %d %d %d %d %d\n", trace_frame, f->x, f->y, level, id);   /* port (dev, env only): TNFS_LAMP_FLARE_TRACE=1 logs each halo drawn with the frame's number and strength, for the flicker test */
        if (!made[f->lamp]) {
            made[f->lamp] = 1;
            if (made_from[f->lamp].valid && made_from[f->lamp].entry == entry && memcmp(made_from[f->lamp].palette, palette, 768) == 0
                && memcmp(made_from[f->lamp].usable, usable, 256) == 0 && memcmp(made_from[f->lamp].exempt, lamp_exempt_set[f->lamp], 256) == 0) goto maps_ready;
            for (int l = 0; l < LAMP_FLARE_LEVELS; l++)
                for (int d = 0; d < 256; d++) {
                    int rgb[3];
                    for (int k = 0; k < 3; k++) {
                        rgb[k] = palette[3 * d + k] + palette[3 * entry + k] * PERCENT[l] / 100;
                        if (rgb[k] > 255) rgb[k] = 255;
                    }
                    maps[f->lamp][l][d] = lamp_exempt_set[f->lamp][d] || !usable[d] ? (uint8_t)d : (uint8_t)palette_nearest(palette, usable, rgb[0], rgb[1], rgb[2]);
                }
            memcpy(made_from[f->lamp].palette, palette, 768), memcpy(made_from[f->lamp].usable, usable, 256);
            memcpy(made_from[f->lamp].exempt, lamp_exempt_set[f->lamp], 256);
            made_from[f->lamp].entry = entry, made_from[f->lamp].valid = 1;
        }
    maps_ready:;
        const uint8_t *const map[LAMP_FLARE_LEVELS] = { maps[f->lamp][0], maps[f->lamp][1], maps[f->lamp][2] };
        lamp_halo_draw_pct(t->pixels, t->pitch, t->clip_left, t->clip_top, t->clip_right - 1, t->clip_bottom - 1, f->x, f->y,
                           lamp_flare_radius(f->size * f->size), level, map);
        static int logged;
        if (logged++ < 4) port_log("tunnel_flare: halo at %d,%d size %d (lamp %d, glow entry %d)\n", f->x, f->y, f->size, f->lamp, entry);
    }
    memcpy(shown_prev, shown_next, sizeof(ShownFlare) * (size_t)shown_next_count);
    shown_prev_count = shown_next_count;
}

void view_lamps_set_flares(int on) { flare_on = on != 0; }
int view_lamps_flares(void) { return flare_on; }
int view_lamps_count(void) { return lamp_count; }
uint8_t (*view_lamps_table(int lamp))[256] { return lamp_tables[lamp]; }
const uint8_t (*view_lamps_table_over(int lamp, int tone, const uint8_t (*base)[256]))[256]
{
    if (!zone_lamp_made[tone][lamp]) tunnel_lamp_texture_tables(lamp_exempt_set[lamp], base, MODERN_FOG_LEVELS, zone_lamp_tables[tone][lamp]);
    zone_lamp_made[tone][lamp] = 1;
    return (const uint8_t (*)[256])zone_lamp_tables[tone][lamp];
}
void view_lamps_table_make(int lamp, const uint8_t (*base)[256], uint8_t (*out)[256])
{
    tunnel_lamp_texture_tables(lamp_exempt_set[lamp], base, MODERN_FOG_LEVELS, out);
}
void view_lamps_frame_start(void) { tunnel_flare_count = 0, probed_count = 0, frame_open = 1; }

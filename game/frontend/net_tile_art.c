/* The Multiplayer screen's picture (net_tile_art.h). */
#include "game/frontend/net_tile_art.h"

#include "game/frontend/ui_kit.h"
#include "game/sys/palette.h"

#include <string.h>

enum { SHADOW_PERCENT = 45, SEE_THROUGH = 255, SHAPE_BITMAP = 0x7b, SHAPE_HEADER = 16, COLOURS = 256 };

/* every colour but the pointer's and the see-through one */
static void own_usable(uint8_t usable[COLOURS])
{
    memset(usable, 1, COLOURS);
    usable[COLOURS - 2] = usable[COLOURS - 1] = 0;
}

/* each index of `from` as the nearest of `to` once its colour is scaled by percent */
static void lookup(const uint8_t from[768], const uint8_t to[768], int percent, uint8_t lut[COLOURS])
{
    uint8_t usable[COLOURS];
    own_usable(usable);
    for (int i = 0; i < COLOURS; i++)
        lut[i] = (uint8_t)palette_nearest(to, usable, from[3 * i] * percent / 100, from[3 * i + 1] * percent / 100, from[3 * i + 2] * percent / 100);
}

static void fill(uint8_t *out, int x, int y, int w, int h, uint8_t index)
{
    for (int j = 0; j < h; j++) memset(out + (size_t)(y + j) * NET_ART_W + x, index, (size_t)w);
}

/* the CD picture's top left, w x h of it, through lut */
static void picture(uint8_t *out, int x, int y, int w, int h, const NetTilePicture *p, const uint8_t lut[COLOURS])
{
    const int cw = p->w < w ? p->w : w, ch = p->h < h ? p->h : h;
    for (int j = 0; j < ch; j++)
        for (int i = 0; i < cw; i++) out[(size_t)(y + j) * NET_ART_W + x + i] = lut[p->pixels[(size_t)j * p->w + i]];
}

/* a strip of the shadow: what is under it, through the table, clipped to the picture */
static void darken(uint8_t *out, UiTileRect s, const uint8_t shadow[COLOURS])
{
    for (int j = s.y; j < s.y + s.h && j < NET_ART_H; j++)
        for (int i = s.x; i < s.x + s.w && i < NET_ART_W; i++) out[(size_t)j * NET_ART_W + i] = shadow[out[(size_t)j * NET_ART_W + i]];
}

static void tile(uint8_t *out, const uint8_t palette[768], const NetTilePicture *p, NetTileRect r, int lit, const uint8_t shadow[COLOURS])
{
    uint8_t usable[COLOURS], lut[COLOURS];
    own_usable(usable);
    const uint8_t frame = (uint8_t)(lit ? palette_nearest(palette, usable, 252, 204, 0) : palette_nearest(palette, usable, 0, 0, 0));
    const uint8_t black = (uint8_t)palette_nearest(palette, usable, 0, 0, 0);
    const uint8_t band = (uint8_t)palette_nearest(palette, usable, 18, 14, 10);
    UiTileRect strips[2];
    ui_tile_shadow_rects((UiTileRect){ r.x, r.y, r.w, r.h }, strips);
    for (int k = 0; k < 2; k++) darken(out, strips[k], shadow);
    fill(out, r.x, r.y, r.w, r.h, frame);
    const int in_x = r.x + NET_ART_FRAME, in_y = r.y + NET_ART_FRAME, in_w = r.w - 2 * NET_ART_FRAME;
    const int picture_h = r.h - 2 * NET_ART_FRAME - NET_ART_BAND;
    fill(out, in_x, in_y, in_w, picture_h, black);
    if (p->pixels != NULL) {
        lookup(p->palette, palette, 100, lut);
        picture(out, in_x, in_y, in_w, picture_h, p, lut);
    }
    fill(out, in_x, in_y + picture_h, in_w, NET_ART_BAND, band);
}

void net_tile_art(const uint8_t *ground, const uint8_t palette[768], const NetTilePicture pictures[NET_TILES], NetTile focus,
                  NetTile chosen, uint8_t *out)
{
    uint8_t shadow[COLOURS];
    lookup(palette, palette, SHADOW_PERCENT, shadow);
    memcpy(out, ground, (size_t)NET_ART_W * NET_ART_H);
    if (chosen < NET_TILE_CANCEL) {
        tile(out, palette, &pictures[chosen], net_tile_rect(NET_TILE_HOST), 1, shadow);
        return;
    }
    for (NetTile t = NET_TILE_HOST; t < NET_TILE_CANCEL; t++) tile(out, palette, &pictures[t], net_tile_rect(t), t == focus, shadow);
}

void net_art_remap(uint8_t *shape, const uint8_t from[768], const uint8_t to[768])
{
    if (shape == NULL || shape[0] != SHAPE_BITMAP) return;
    const size_t w = (size_t)(shape[4] | shape[5] << 8), h = (size_t)(shape[6] | shape[7] << 8);
    uint8_t lut[COLOURS];
    lookup(from, to, 100, lut);
    lut[SEE_THROUGH] = SEE_THROUGH;
    for (size_t i = 0; i < w * h; i++) shape[SHAPE_HEADER + i] = lut[shape[SHAPE_HEADER + i]];
}

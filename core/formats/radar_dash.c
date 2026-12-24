/* The dash picture with a car's radar detector (radar_dash.h), placed as game/race/cockpit_load.c and cockpit_draw.c do. */
#include "formats/radar_dash.h"

#include "formats/cockpit_bank.h"
#include "formats/shape_bank.h"

#include <string.h>

enum { HEAD = 16, POINTS = 0x7c, PALETTE_BYTES = 768, PALETTE_8BIT = 0x24, LIGHTS = 6, FIRST_LIGHT = 2, BOX_FILL = 55, BOX_EDGE = 120, SEE_THROUGH = 255 };   /* the dash art's index where the road shows */

typedef struct {
    const uint8_t *pixels;
    int w, h;
} Picture;

static uint32_t le32(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static int s16(const uint8_t *b) { return (int16_t)(b[0] | b[1] << 8); }

static const uint8_t *shape(const uint8_t *bank, const char *name) { return shape_bank_find((uint8_t *)(uintptr_t)bank, (const uint8_t *)name); }

/* the named shape's pixels, all inside the bank and no bigger than the screen */
static int picture(const uint8_t *bank, size_t size, const char *name, Picture *out)
{
    const uint8_t *s = shape(bank, name);
    if (s == NULL || size - (size_t)(s - bank) < HEAD) return 0;
    out->w = s16(s + 4), out->h = s16(s + 6), out->pixels = s + HEAD;
    return out->w > 0 && out->w <= RADAR_SCREEN_W && out->h > 0 && out->h <= RADAR_SCREEN_H && size - (size_t)(s - bank) - HEAD >= (size_t)out->w * (size_t)out->h;
}

/* '!pal', or the block after the dash's pixels; VGA values 0..63 (8-bit ones halved twice, as the load does) */
static int palette(const uint8_t *bank, size_t size, uint8_t rgb[PALETTE_BYTES])
{
    const uint8_t *pal = shape(bank, "!pal"), *dash = shape(bank, "dash");
    const size_t at = pal != NULL ? (size_t)(pal - bank) : (size_t)(dash - bank) + (le32(dash) >> 8);
    if (at > size || size - at < HEAD + PALETTE_BYTES) return 0;
    const int wide = pal != NULL && pal[0] == PALETTE_8BIT;
    for (int i = 0; i < PALETTE_BYTES; i++) {
        const unsigned v = (wide ? bank[at + HEAD + i] >> 2 : bank[at + HEAD + i]) & 63u;
        rgb[i] = (uint8_t)(v << 2);
    }
    return 1;
}

static void pixel(uint8_t *rgba, int x, int y, const uint8_t rgb[3])
{
    if (x < 0 || x >= RADAR_SCREEN_W || y < 0 || y >= RADAR_SCREEN_H) return;
    uint8_t *p = rgba + 4 * ((size_t)y * RADAR_SCREEN_W + (size_t)x);
    memcpy(p, rgb, 3), p[3] = 255;
}

static void draw(uint8_t *rgba, const Picture *p, int left, int top, const uint8_t *pal)
{
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) pixel(rgba, left + x, top + y, pal + 3 * p->pixels[(size_t)y * (size_t)p->w + (size_t)x]);
}

int radar_dash_picture(const uint8_t *bank, size_t size, RadarBox at, uint8_t *rgba, RadarBox *own)
{
    char why[80];
    Picture dash, big, small, big_dark, small_dark;
    uint8_t pal[PALETTE_BYTES];
    if (!cockpit_bank_load_check(bank, size, why, sizeof why) || !picture(bank, size, "dash", &dash) || !picture(bank, size, "bglt", &big) ||
        !picture(bank, size, "smlt", &small) || !picture(bank, size, "bgdk", &big_dark) || !picture(bank, size, "smdk", &small_dark) ||
        !palette(bank, size, pal) || dash.w != RADAR_SCREEN_W || dash.h != RADAR_SCREEN_H)
        return 0;
    const uint8_t *d = shape(bank, "dash");
    size_t rec = (size_t)(d - bank);
    while ((le32(bank + rec) & 0xff) != POINTS) rec += le32(bank + rec) >> 8;   /* the check has found it */
    int x[LIGHTS], y[LIGHTS], left = RADAR_SCREEN_W, top = RADAR_SCREEN_H, right = 0, bottom = 0;
    for (int i = 0; i < LIGHTS; i++) {
        const uint8_t *point = bank + rec + 8 + 8 * (FIRST_LIGHT + i);
        x[i] = (int)le32(point) + s16(d + 8) + s16(d + 0xc), y[i] = (int)le32(point + 4) + s16(d + 0xa) + s16(d + 0xe);
        const Picture *lit = i == 0 ? &big : &small;
        if (x[i] < left) left = x[i];
        if (y[i] < top) top = y[i];
        if (x[i] + lit->w > right) right = x[i] + lit->w;
        if (y[i] + lit->h > bottom) bottom = y[i] + lit->h;
    }
    *own = (RadarBox){ RADAR_AT, (int16_t)(left + (right - left) / 2), (int16_t)(top + (bottom - top) / 2) };
    memset(rgba, 0, (size_t)RADAR_SCREEN_W * RADAR_SCREEN_H * 4);
    draw(rgba, &dash, 0, 0, pal);
    static const uint8_t outside[3] = { 70, 82, 96 };   /* the file's key colour there is loud magenta or green */
    for (int i = 0; i < RADAR_SCREEN_W * RADAR_SCREEN_H; i++)
        if (dash.pixels[i] == SEE_THROUGH) pixel(rgba, i % RADAR_SCREEN_W, i / RADAR_SCREEN_W, outside);
    if (at.kind == RADAR_OFF || at.kind == RADAR_VISOR) return 1;
    int dx = 0, dy = 0;
    if (at.kind == RADAR_AT) {
        radar_box_move(at, left, top, right - left, bottom - top, &dx, &dy);
        static const uint8_t fill[3] = { BOX_FILL, BOX_FILL, BOX_FILL }, edge[3] = { BOX_EDGE, BOX_EDGE, BOX_EDGE };
        const int l = left + dx - RADAR_MARGIN, t = top + dy - RADAR_MARGIN, r = right + dx + RADAR_MARGIN, b = bottom + dy + RADAR_MARGIN;
        for (int row = t; row < b; row++)
            for (int col = l; col < r; col++) pixel(rgba, col, row, col == l || col == r - 1 || row == t || row == b - 1 ? edge : fill);
    }
    for (int i = 0; i < LIGHTS; i++) draw(rgba, i == 0 ? &big_dark : &small_dark, x[i] + dx, y[i] + dy, pal);
    return 1;
}

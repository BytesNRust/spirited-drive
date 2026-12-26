/* port (pedals_hud.h): the wheel is a ring with three spokes (left, right and down) turned by the steering, a quarter turn at full lock;
 * on each side of it the brake (left, red) and the gas (right, green) as bars that fill from the bottom, a pedal's shape and the percentage under
 * each. The panel looks like the map box. */
#include "viewer/pedals_hud.h"

#include "game/sys/palette.h"

#include <math.h>
#include <string.h>

enum {
    BOX_X = 6, BOX_Y = 59,           /* at 480 rows: the left edge, right under the radar detector's light bar */
    GAP = 4,                         /* between the readout and what takes its place above it */
    BOX_W = 76, BOX_H = 66, FRAME = 2,
    WHEEL_X = 38, WHEEL_Y = 23, WHEEL_OUT = 17, WHEEL_IN = 12, HUB = 4, SPOKE_HALF = 2,
    BRAKE_X = 8, GAS_X = 59, BAR_Y = 5, BAR_W = 9, BAR_H = 28,
    ICON_Y = 36, FIGURE_Y = 48, DIGIT_W = 5, DIGIT_H = 7, DIGIT_SCALE = 2,
    BRAKE_FIGURE_X = 20, GAS_FIGURE_X = 56,   /* the middle of each pedal's figure */
    MAX_WIDTH = 3456, MAX_HEIGHT = 1440   /* as the stats overlay's (race_stats_draw.c) */
};

typedef struct {
    uint8_t red, green, cream, dim;
    uint8_t edge_light, edge_dark, grain[3];   /* the map box's: its grey frame and its dark grain */
} Colours;

static uint8_t scratch[MAX_WIDTH * MAX_HEIGHT];
static Colours colours;
static uint8_t matched[768];
static int matched_known;

static int scale_of(int height) { return height >= 960 ? height / 480 : 1; }

void pedals_hud_rect(int width, int height, int below, int *x, int *y, int *w, int *h)
{
    (void)width;
    const int k = scale_of(height);
    *x = BOX_X * k, *y = BOX_Y * k, *w = BOX_W * k, *h = BOX_H * k;
    if (below > 0 && below + GAP > *y) *y = below + GAP;
}

static void match_palette(const uint8_t palette[768])
{
    if (matched_known && memcmp(matched, palette, 768) == 0) return;
    memcpy(matched, palette, 768), matched_known = 1;
    uint8_t usable[256];
    for (int i = 0; i < 256; i++) usable[i] = palette_emissive()[i] == 0;   /* a lamp's entry would light at night */
    colours.edge_light = (uint8_t)palette_nearest(palette, usable, 0x68, 0x68, 0x68);
    colours.edge_dark = (uint8_t)palette_nearest(palette, usable, 0x18, 0x18, 0x18);
    static const uint8_t GRAIN[3][3] = { { 0x20, 0x20, 0x28 }, { 0x38, 0x38, 0x40 }, { 0x18, 0x18, 0x18 } };
    for (int i = 0; i < 3; i++) colours.grain[i] = (uint8_t)palette_nearest(palette, usable, GRAIN[i][0], GRAIN[i][1], GRAIN[i][2]);
    colours.red = (uint8_t)palette_nearest(palette, usable, 0xe8, 0x20, 0x18);
    colours.green = (uint8_t)palette_nearest(palette, usable, 0x20, 0xd8, 0x30);
    colours.cream = (uint8_t)palette_nearest(palette, usable, 0xf0, 0xe8, 0xc0);
    colours.dim = (uint8_t)palette_nearest(palette, usable, 0x48, 0x48, 0x48);
}

/* a rectangle in the box's own units (480 rows' pixels) */
typedef struct {
    int width, x, y, k;
} Box;

static void fill(const Box *b, int x, int y, int w, int h, uint8_t colour)
{
    for (int j = 0; j < h * b->k; j++) memset(scratch + (size_t)(b->y + y * b->k + j) * (size_t)b->width + b->x + x * b->k, colour, (size_t)(w * b->k));
}

/* the map box's look: a grey frame two thick, its bottom and right edges in shadow, over a grain that stays put from frame to frame */
static void panel(const Box *b)
{
    for (int y = 0; y < BOX_H; y++)
        for (int x = 0; x < BOX_W; x++) {
            const uint32_t n = (((uint32_t)x * 374761393u + (uint32_t)y * 668265263u) * 1274126177u) >> 28;   /* 0..15 */
            uint8_t colour = colours.grain[n < 10 ? 0 : n < 13 ? 1 : 2];
            if (x >= BOX_W - 1 || y >= BOX_H - 1) colour = colours.edge_dark;
            else if (x < FRAME || y < FRAME || x >= BOX_W - FRAME || y >= BOX_H - FRAME) colour = colours.edge_light;
            fill(b, x, y, 1, 1, colour);
        }
}

/* the digits 0-9, five wide and seven tall: a row per byte, the top row first, the left column the highest bit */
static const uint8_t DIGITS[10][DIGIT_H] = {
    { 14, 17, 19, 21, 25, 17, 14 }, { 4, 12, 4, 4, 4, 4, 14 },    { 14, 17, 1, 2, 4, 8, 31 },     { 31, 2, 4, 2, 1, 17, 14 },
    { 2, 6, 10, 18, 31, 2, 2 },     { 31, 16, 30, 1, 1, 17, 14 }, { 6, 8, 16, 30, 17, 17, 14 },   { 31, 1, 2, 4, 8, 8, 8 },
    { 14, 17, 17, 14, 17, 17, 14 }, { 14, 17, 17, 15, 1, 2, 12 },
};

/* `value` (0..100) centred on column `middle` */
static void figure(const Box *b, int middle, int value)
{
    const int digits = value >= 100 ? 3 : value >= 10 ? 2 : 1, advance = (DIGIT_W + 1) * DIGIT_SCALE;
    int x = middle - (digits * advance - DIGIT_SCALE) / 2 + (digits - 1) * advance;   /* the last digit first */
    for (int d = 0; d < digits; d++, value /= 10, x -= advance)
        for (int row = 0; row < DIGIT_H; row++)
            for (int col = 0; col < DIGIT_W; col++)
                if (DIGITS[value % 10][row] >> (DIGIT_W - 1 - col) & 1)
                    fill(b, x + col * DIGIT_SCALE, FIGURE_Y + row * DIGIT_SCALE, DIGIT_SCALE, DIGIT_SCALE, colours.cream);
}

static void wheel(const Box *b, int steer)
{
    const double angle = steer * (3.14159265358979 / 2.0) / 100.0, cs = cos(angle), sn = sin(angle);
    const int out = WHEEL_OUT * b->k;
    const int cx = b->x + WHEEL_X * b->k, cy = b->y + WHEEL_Y * b->k;
    for (int j = -out; j < out; j++)
        for (int i = -out; i < out; i++) {
            const double dx = (i + 0.5) / b->k, dy = (j + 0.5) / b->k, r = sqrt(dx * dx + dy * dy);
            if (r > WHEEL_OUT) continue;
            const double u = dx * cs + dy * sn, v = dy * cs - dx * sn;   /* the pixel turned back to the wheel at rest */
            const int ring = r >= WHEEL_IN;
            const int spoke = fabs(v) <= SPOKE_HALF || (v > 0 && fabs(u) <= SPOKE_HALF);
            if (ring || r <= HUB || spoke) scratch[(size_t)(cy + j) * (size_t)b->width + cx + i] = colours.cream;
        }
}

static void bar(const Box *b, int x, int percent, uint8_t colour)
{
    const int lit = (percent * BAR_H + 50) / 100;
    fill(b, x, BAR_Y, BAR_W, BAR_H - lit, colours.dim);
    fill(b, x, BAR_Y + BAR_H - lit, BAR_W, lit, colour);
}

const uint8_t *pedals_hud_compose(int on, const uint8_t *frame, int width, int height, const uint8_t palette[768],
                                  const CarInputShown *in, int below)
{
    int x, y, w, h;
    pedals_hud_rect(width, height, below, &x, &y, &w, &h);
    if (!on || width < x + w || width > MAX_WIDTH || height < y + h || height > MAX_HEIGHT) return frame;
    match_palette(palette);
    if (frame != scratch) memcpy(scratch, frame, (size_t)width * (size_t)height);
    const Box b = { width, x, y, scale_of(height) };
    panel(&b);
    wheel(&b, in->steer);
    bar(&b, BRAKE_X, in->brake, colours.red);
    bar(&b, GAS_X, in->gas, colours.green);
    fill(&b, BRAKE_X - 1, ICON_Y, BAR_W + 2, 5, colours.cream);   /* the brake: a wide pad */
    fill(&b, GAS_X + 2, ICON_Y, BAR_W - 4, 8, colours.cream);     /* the gas: a narrow, tall one */
    figure(&b, BRAKE_FIGURE_X, in->brake);
    figure(&b, GAS_FIGURE_X, in->gas);
    return scratch;
}

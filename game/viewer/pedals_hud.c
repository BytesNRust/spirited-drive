/* port (pedals_hud.h): the wheel is a ring with three spokes (left, right and down) turned by the steering, a quarter turn at full lock;
 * beside it the brake (left, red) and the gas (right, green) as bars that fill from the bottom, a pedal's shape and the percentage under each. */
#include "viewer/pedals_hud.h"

#include "game/sys/palette.h"

#include <math.h>
#include <string.h>

enum {
    BOX_X = 6, BOX_Y = 150,          /* at 480 rows; the left edge, between the HUD's top row and the rev counter */
    BOX_W = 76, BOX_H = 56,
    WHEEL_X = 24, WHEEL_Y = 28, WHEEL_OUT = 18, WHEEL_IN = 13, HUB = 4, SPOKE_HALF = 2,
    BRAKE_X = 48, GAS_X = 62, BAR_Y = 3, BAR_W = 9, BAR_H = 34,
    ICON_Y = 39, FIGURE_Y = 49, DIGIT_W = 3, DIGIT_H = 5,
    MAX_WIDTH = 3456, MAX_HEIGHT = 1440   /* as the stats overlay's (race_stats_draw.c) */
};

typedef struct {
    uint8_t black, red, green, cream, dim;
} Colours;

static uint8_t scratch[MAX_WIDTH * MAX_HEIGHT];
static Colours colours;
static uint8_t matched[768];
static int matched_known;

static int scale_of(int height) { return height >= 960 ? height / 480 : 1; }

void pedals_hud_rect(int width, int height, int *x, int *y, int *w, int *h)
{
    (void)width;
    const int k = scale_of(height);
    *x = BOX_X * k, *y = BOX_Y * k, *w = BOX_W * k, *h = BOX_H * k;
}

static void match_palette(const uint8_t palette[768])
{
    if (matched_known && memcmp(matched, palette, 768) == 0) return;
    memcpy(matched, palette, 768), matched_known = 1;
    uint8_t usable[256];
    for (int i = 0; i < 256; i++) usable[i] = palette_emissive()[i] == 0;   /* a lamp's entry would light at night */
    colours.black = (uint8_t)palette_nearest(palette, usable, 0, 0, 0);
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

/* the digits 0-9, three wide and five tall: a row per 3 bits, the top row highest */
static const uint16_t DIGITS[10] = { 075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717 };

/* `value` (0..100) centred on column `middle` */
static void figure(const Box *b, int middle, int value)
{
    const int digits = value >= 100 ? 3 : value >= 10 ? 2 : 1;
    int x = middle + (digits * (DIGIT_W + 1) - 1) / 2 - DIGIT_W + 1;
    for (int d = 0; d < digits; d++, value /= 10, x -= DIGIT_W + 1)
        for (int row = 0; row < DIGIT_H; row++)
            for (int col = 0; col < DIGIT_W; col++)
                if (DIGITS[value % 10] >> ((DIGIT_H - 1 - row) * DIGIT_W + DIGIT_W - 1 - col) & 1) fill(b, x + col, FIGURE_Y + row, 1, 1, colours.cream);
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
                                  const CarInputShown *in)
{
    int x, y, w, h;
    pedals_hud_rect(width, height, &x, &y, &w, &h);
    if (!on || width < x + w || width > MAX_WIDTH || height < y + h || height > MAX_HEIGHT) return frame;
    match_palette(palette);
    if (frame != scratch) memcpy(scratch, frame, (size_t)width * (size_t)height);
    const Box b = { width, x, y, scale_of(height) };
    fill(&b, 0, 0, BOX_W, BOX_H, colours.black);
    wheel(&b, in->steer);
    bar(&b, BRAKE_X, in->brake, colours.red);
    bar(&b, GAS_X, in->gas, colours.green);
    fill(&b, BRAKE_X - 1, ICON_Y, BAR_W + 2, 5, colours.cream);   /* the brake: a wide pad */
    fill(&b, GAS_X + 2, ICON_Y, BAR_W - 4, 8, colours.cream);     /* the gas: a narrow, tall one */
    figure(&b, BRAKE_X + BAR_W / 2, in->brake);
    figure(&b, GAS_X + BAR_W / 2, in->gas);
    return scratch;
}

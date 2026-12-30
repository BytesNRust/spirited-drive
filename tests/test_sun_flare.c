/* port (BYTES-487): the sun's flare (game/viewer/sun_flare.h). */
#include "game/viewer/sun_flare.h"

#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

enum { W = 320, H = 240, MARKER = 200, KEY = 255 };

static uint8_t pixels[W * H], palette[768], usable[256];
static uint32_t plane[W * H];
static const int32_t BOX[4] = { 0, 0, W, H };

int main(void)
{
    /* how much of the sun shows: all sky, half under land, none, and past the box's edge */
    memset(pixels, MARKER, sizeof pixels);
    CHECK(sun_flare_seen(pixels, W, BOX, 160, 60, 6, MARKER) == 100);
    memset(pixels + 60 * W, 7, sizeof pixels - 60 * W);
    const int half = sun_flare_seen(pixels, W, BOX, 160, 60, 6, MARKER);
    CHECK(half > 25 && half < 75);
    CHECK(sun_flare_seen(pixels, W, BOX, 160, 120, 6, MARKER) == 0);
    CHECK(sun_flare_seen(pixels, W, BOX, -20, 20, 6, MARKER) == 0);

    /* port (BYTES-815): and how much of it the cockpit leaves open: the 2D layer drawn over the 3D, one pixel to the 3D's 2 x 2 */
    static uint8_t layer[W / 2 * H / 2];
    memset(layer, KEY, sizeof layer);
    CHECK(sun_flare_open(layer, W / 2, H / 2, 2, 160, 60, 6, KEY) == 100);
    memset(layer, 3, 30 * (W / 2));   /* a roof down to the sun's middle */
    const int under_roof = sun_flare_open(layer, W / 2, H / 2, 2, 160, 60, 6, KEY);
    CHECK(under_roof > 25 && under_roof < 75);
    CHECK(sun_flare_open(layer, W / 2, H / 2, 2, 160, 30, 6, KEY) == 0);
    CHECK(sun_flare_open(layer, W / 2, H / 2, 2, -40, 30, 6, KEY) == 100);   /* past the layer: nothing of the cockpit there */

    /* the flare: the sky brightens round the sun, the land near it takes a brighter entry of the palette, what is far stays */
    for (int i = 0; i < 256; i++) palette[3 * i] = palette[3 * i + 1] = palette[3 * i + 2] = (uint8_t)i, usable[i] = 1;
    for (int i = 192; i < 256; i++) {   /* a warm ramp among them, for the sun's colour */
        palette[3 * i] = (uint8_t)(100 + (i - 192) * 2), palette[3 * i + 1] = (uint8_t)(90 + (i - 192) * 2), palette[3 * i + 2] = (uint8_t)(74 + (i - 192) * 2);
    }
    usable[MARKER] = 0;
    memset(pixels, MARKER, sizeof pixels);
    memset(pixels + 70 * W, 60, sizeof pixels - 70 * W);
    for (int i = 0; i < W * H; i++) plane[i] = 0x404040;
    const SunFlareFrame f = { pixels, W, plane, W, BOX, MARKER, palette, usable };
    const uint8_t colour[3] = { 255, 224, 184 };
    sun_flare_draw(&f, 80, 60, H, colour, 0);
    CHECK(plane[60 * W + 90] == 0x404040 && pixels[75 * W + 80] == 60);
    sun_flare_draw(&f, 80, 60, H, colour, 100);
    CHECK((plane[60 * W + 90] >> 16 & 255) > 0x40 + 30);
    CHECK((plane[60 * W + 90] >> 16 & 255) > (plane[60 * W + 90] & 255));   /* the sun's warmth */
    CHECK(pixels[75 * W + 80] > 60 && pixels[75 * W + 80] != MARKER);
    CHECK(pixels[60 * W + 80] == MARKER);                                   /* the sky stays the sky */
    int strays = 0;   /* 1996's colours: what the flare lights in the sky is one of the palette's, no colour of its own */
    for (int i = 0; i < W * H; i++) {
        if (plane[i] == 0x404040) continue;   /* (the sky it was given) */
        int found = 0;
        for (int e = 0; e < 256 && !found; e++) found = plane[i] == ((uint32_t)palette[3 * e] << 16 | (uint32_t)palette[3 * e + 1] << 8 | palette[3 * e + 2]);
        strays += !found;
    }
    CHECK(strays == 0);
    CHECK(plane[5 * W + 310] == 0x404040 && pixels[235 * W + 5] == 60);
    /* a ghost past the middle, on the sun's line */
    int ghost = 0;
    for (int y = 130; y < 200; y++)
        for (int x = 170; x < 300; x++) ghost += pixels[y * W + x] > 60;
    CHECK(ghost > 20);
    return 0;
}

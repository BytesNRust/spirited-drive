/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Over Drivin' PS1 pictures made into a car's bank (core/formats/od1_bank.c), on bytes the test builds. */
#include "formats/car_mask_codec.h"
#include "formats/od1_bank.h"
#include "formats/glass_bake.h"
#include "formats/shpi_build.h"
#include "od1_fixtures.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void converts_the_pictures(void)
{
    uint8_t f[512], *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    const size_t size = od1_build_psh(f);
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 1);
    if (bank == NULL) return;
    ShpiDescEntry e[8];
    size_t count = 0;
    CHECK_EQ_INT(shpi_describe(bank, n, e, 8, &count, &err), 1);
    CHECK_EQ_INT(count, 5);
    CHECK(memcmp(e[0].name, "!PAL", 4) == 0);
    CHECK_EQ_INT(e[0].type, 0x24);
    CHECK(memcmp(e[1].name, "!xxx", 4) == 0);   /* the car loader needs it: the same colours, 6 bits */
    CHECK_EQ_INT(e[1].type, 0x22);
    CHECK_EQ_INT(e[1].data[0], 62);
    CHECK(memcmp(e[2].name, "Shad", 4) == 0);
    CHECK_EQ_INT(e[2].width, 4);
    /* red is index 0, green 1; see-through 0xFF */
    CHECK_EQ_INT(e[2].data[0], 0xFF);
    CHECK_EQ_INT(e[2].data[1], 0);
    CHECK_EQ_INT(e[2].data[2], 1);
    CHECK_EQ_INT(e[2].data[3], 0);
    CHECK_EQ_INT(e[3].data[0], 1);   /* the same green as the other picture's */
    CHECK_EQ_INT(e[3].data[1], 2);
    CHECK_EQ_INT(e[0].data[0], 248);
    CHECK_EQ_INT(e[0].data[4], 184);
    CHECK_EQ_INT(e[0].data[8], 248);
    free(bank);
}

/* the windows' picture, which the disc has none of: the car's baked glass in the bank's colours, opaque */
static void the_bank_has_the_glass(void)
{
    uint8_t f[512], *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    const size_t size = od1_build_psh(f);
    static uint8_t baked[GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3];
    for (int i = 0; i < GLASS_BAKE_SIDE * GLASS_BAKE_SIDE; i++)
        memset(baked + 3 * i, i / GLASS_BAKE_SIDE < GLASS_BAKE_SIDE / 2 ? 96 : 48, 3);
    memset(baked, 0, 3);
    CHECK_EQ_INT(od1_bank_pair(f, size, NULL, 0, NULL, NULL, baked, &bank, &n, &err), 1);
    if (bank == NULL) return;
    ShpiDescEntry e[8];
    size_t count = 0;
    CHECK_EQ_INT(shpi_describe(bank, n, e, 8, &count, &err), 1);
    const ShpiDescEntry *g = &e[count - 1];
    CHECK(memcmp(g->name, "glas", 4) == 0);
    CHECK_EQ_INT(g->width, GLASS_BAKE_SIDE);
    CHECK_EQ_INT(g->height, GLASS_BAKE_SIDE);
    if (g->width == GLASS_BAKE_SIDE && g->height == GLASS_BAKE_SIDE) {
        const uint8_t *black = e[0].data + 3 * g->data[0], *top = e[0].data + 3 * g->data[1];
        const uint8_t *bottom = e[0].data + 3 * g->data[(GLASS_BAKE_SIDE - 1) * GLASS_BAKE_SIDE];
        CHECK(black[1] <= 16);   /* a dark texel, not the see-through index that pure black would be */
        CHECK_EQ_INT(top[1], 96);
        CHECK_EQ_INT(bottom[1], 48);
        for (int i = 0; i < GLASS_BAKE_SIDE * GLASS_BAKE_SIDE; i++) CHECK(g->data[i] < 0xFA);
    }
    free(bank);
}

/* one car's middle pillar is a picture one texel wide in shades of pure blue: a blue stripe down the side window of a red car. It is painted dark
 * grey, keeping its shading; a wider picture keeps its blue */
static void a_blue_pillar_is_black(void)
{
    uint8_t f[512] = { 0 }, *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    memcpy(f, "SHPP", 4), od1_put32(f + 8, 2);
    memcpy(f + 16, "J003", 4), memcpy(f + 24, "J004", 4);
    const uint16_t clut[16] = { 0, 9 << 10, 18 << 10 };   /* see-through, two blues */
    const uint8_t pillar[] = { 0x01, 0, 0x02, 0, 0x01, 0 }, wide[] = { 0x21, 0x21 };   /* rows of two bytes, low nibble first */
    size_t at = 32;
    od1_put32(f + 20, (uint32_t)at), at += od1_build_picture(f + at, 1, 3, pillar, clut);
    od1_put32(f + 28, (uint32_t)at), at += od1_build_picture(f + at, 4, 1, wide, clut);
    od1_put32(f + 4, (uint32_t)at);
    CHECK_EQ_INT(od1_bank(f, at, &bank, &n, &err), 1);
    if (bank == NULL) return;
    ShpiDescEntry e[8];
    size_t count = 0;
    CHECK_EQ_INT(shpi_describe(bank, n, e, 8, &count, &err), 1);
    const uint8_t *low = e[0].data + 3 * e[2].data[0], *high = e[0].data + 3 * e[2].data[1];
    CHECK(low[0] == low[1] && low[1] == low[2] && low[2] <= 40);
    CHECK(high[0] == high[2] && high[2] <= 56 && high[2] > low[2]);
    CHECK_EQ_INT(e[3].data[0] == e[2].data[0], 0);
    CHECK(e[0].data[3 * e[3].data[0] + 2] > 60);   /* still blue */
    CHECK_EQ_INT(e[0].data[3 * e[3].data[0]], 0);
    free(bank);
}

/* the disc has an empty picture (0x0) that polygons still name: it becomes one see-through pixel under that name */
static void an_empty_picture_is_see_through(void)
{
    uint8_t f[512] = { 0 }, *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    const uint16_t clut[16] = { 0, 0x001F };
    const uint8_t pixels[] = { 0x11, 0x11 };
    const char *names[3] = { "Shad", "J018", "Circ" };
    memcpy(f, "SHPP", 4);
    od1_put32(f + 8, 3);
    size_t at = 40;
    for (int i = 0; i < 3; i++) {
        memcpy(f + 16 + 8 * i, names[i], 4), od1_put32(f + 20 + 8 * i, (uint32_t)at);
        at += od1_build_picture(f + at, i == 1 ? 0 : 4, i == 1 ? 0 : 1, pixels, clut);
    }
    CHECK_EQ_INT(od1_bank(f, at, &bank, &n, &err), 1);
    if (bank == NULL) return;
    ShpiDescEntry e[8];
    size_t count = 0;
    CHECK_EQ_INT(shpi_describe(bank, n, e, 8, &count, &err), 1);
    CHECK_EQ_INT(count, 6);
    CHECK(memcmp(e[3].name, "J018", 4) == 0);
    CHECK_EQ_INT(e[3].width, 1);
    CHECK_EQ_INT(e[3].height, 1);
    CHECK_EQ_INT(e[3].data[0], 0xFF);
    CHECK_EQ_INT(e[4].data[0], 0);   /* the pictures around it are as ever */
    free(bank);
}

/* the PS1 marks a tail light's lit area with pure green (it recolours it in the race): it becomes a dark red lamp */
static void the_lamp_key_is_a_red_lamp(void)
{
    uint8_t f[512], *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    const size_t size = od1_build_psh(f);
    od1_put16(f + 70, 0x83E0);   /* "Shad"'s third colour, with the semi-transparency bit set */
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 1);
    if (bank == NULL) return;
    ShpiDescEntry e[8];
    size_t count = 0;
    CHECK_EQ_INT(shpi_describe(bank, n, e, 8, &count, &err), 1);
    CHECK_EQ_INT(e[2].data[2], 0xfe);   /* the race's lamp entry, which it lights by day too */
    const uint8_t *lamp = e[0].data + 3 * e[2].data[2];
    CHECK_EQ_INT(lamp[0], 144);
    CHECK_EQ_INT(lamp[1], 16);
    CHECK_EQ_INT(lamp[2], 24);
    free(bank);
}

typedef struct {
    int calls;
    char name[5];
    uint8_t texel[3];
} Second;

static int keep_second(void *ctx, const char name[4], const uint8_t *indexes, int w, int h, const uint8_t palette[768])
{
    Second *s = ctx;
    s->calls++;
    memcpy(s->name, name, 4);
    if (w * h == 4) memcpy(s->texel, palette + 3 * indexes[1], 3);
    return 1;
}

/* the same car in a second colour: the palette takes its colours too, and the pictures that differ are handed out; none when a size differs */
static void a_second_colour_shares_the_palette(void)
{
    uint8_t f[512], other[512], *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    const size_t size = od1_build_psh(f);
    od1_build_psh(other);
    od1_put16(other + 68, 0x7FFF);   /* "Shad"'s red is white */
    Second s = { 0 };
    CHECK_EQ_INT(od1_bank_pair(f, size, other, size, keep_second, &s, NULL, &bank, &n, &err), 1);
    CHECK_EQ_INT(s.calls, 1);
    CHECK(strcmp(s.name, "Shad") == 0);
    CHECK_EQ_INT(s.texel[0], 248);
    CHECK_EQ_INT(s.texel[1], 248);
    free(bank), bank = NULL;
    od1_put16(other + 32 + 6, 2);   /* "Shad" two lines high: not the car's size */
    s.calls = 0;
    CHECK_EQ_INT(od1_bank_pair(f, size, other, size, keep_second, &s, NULL, &bank, &n, &err), 2);
    CHECK_EQ_INT(s.calls, 0);
    CHECK(bank != NULL);
    free(bank);
}

typedef struct {
    int calls;
    char name[5];
    int w, h;
    uint8_t classes[16];
} Lamps;

static int keep_lamps(void *ctx, const char name[4], const uint8_t *classes, int w, int h)
{
    Lamps *l = ctx;
    l->calls++, l->w = w, l->h = h;
    memcpy(l->name, name, 4);
    if (w * h <= 16) memcpy(l->classes, classes, (size_t)(w * h));
    return 1;
}

/* a picture with the lamp key gets a mask: the key's texels brake lights, the rest keeping its colour; one without gets none */
static void the_lamp_key_marks_brake_lights(void)
{
    uint8_t f[512];
    Lamps l = { 0 };
    ExchangeError err = { { 0 } };
    const size_t size = od1_build_psh(f);
    CHECK_EQ_INT(od1_bank_lamps(f, size, keep_lamps, &l, &err), 1);
    CHECK_EQ_INT(l.calls, 0);
    od1_put16(f + 70, 0x83E0);   /* "Shad"'s third colour */
    CHECK_EQ_INT(od1_bank_lamps(f, size, keep_lamps, &l, &err), 1);
    CHECK_EQ_INT(l.calls, 1);
    CHECK(strcmp(l.name, "Shad") == 0);
    CHECK_EQ_INT(l.w, 4);
    CHECK_EQ_INT(l.h, 1);
    CHECK_EQ_INT(l.classes[0], CAR_MASK_BODY);
    CHECK_EQ_INT(l.classes[2], CAR_MASK_BRAKE);
    CHECK_EQ_INT(l.classes[3], CAR_MASK_BODY);
}

static void refuses_what_is_not_a_bank(void)
{
    uint8_t f[512], *bank = NULL;
    size_t n = 0;
    ExchangeError err = { { 0 } };
    size_t size = od1_build_psh(f);
    CHECK_EQ_INT(od1_bank(f, 12, &bank, &n, &err), 0);
    f[0] = 'X';
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    od1_build_psh(f), od1_put32(f + 8, 1000);
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    od1_build_psh(f), od1_put32(f + 20, 9999);
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    od1_build_psh(f), f[32] = 0x41;                          /* 8bpp */
    CHECK_EQ_INT(od1_bank(f, size, &bank, &n, &err), 0);
    od1_build_psh(f);
    CHECK_EQ_INT(od1_bank(f, size - 10, &bank, &n, &err), 0);   /* the last picture's colours are cut */
    CHECK(bank == NULL);
}

/* one of the PS1's cars has 130 pictures in its cockpit's bank */
static void reads_a_bank_of_130_pictures(void)
{
    enum { PICTURES = 130, FIRST = 16 + 8 * PICTURES };
    static uint8_t f[FIRST + 128];
    memcpy(f, "SHPP", 4);
    od1_put32(f + 8, PICTURES);
    const uint16_t clut[16] = { 0, 0x001F };
    const uint8_t pixels[] = { 0x11, 0x00 };
    const size_t size = FIRST + od1_build_picture(f + FIRST, 2, 1, pixels, clut);
    for (int i = 0; i < PICTURES; i++) memcpy(f + 16 + 8 * i, i + 1 < PICTURES ? "sh00" : "last", 4), od1_put32(f + 20 + 8 * i, FIRST);
    Od1Picture p = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(od1_picture(f, size, "last", &p, &err), 1);
    CHECK_EQ_INT(p.w, 2);
    free(p.pixels);
}

/* the loading screen's photo: its clean part only, each line twice */
static void the_loading_photo_is_cut_clean(void)
{
    static uint8_t f[OD1_LOAD_SIZE];
    const size_t size = od1_build_load(f);
    int w = 0, h = 0;
    ExchangeError err = { { 0 } };
    uint8_t *rgb = od1_photo_rgb(f, size, &w, &h, &err);
    CHECK(rgb != NULL);
    if (rgb == NULL) return;
    CHECK_EQ_INT(w, 478);
    CHECK_EQ_INT(h, 274);
    int red = 0;
    for (int i = 0; w == 478 && h == 274 && i < w * h; i++) red += rgb[3 * i] >= 248 && rgb[3 * i + 1] == 0 && rgb[3 * i + 2] == 0;
    CHECK_EQ_INT(red, 478 * 274);
    free(rgb);
    CHECK(od1_photo_rgb(f, size - 2, &w, &h, &err) == NULL);   /* cut short */
    od1_put16(f + 32 + 6, 100);
    CHECK(od1_photo_rgb(f, size, &w, &h, &err) == NULL);       /* too small to hold the photo */
}

int main(void)
{
    a_second_colour_shares_the_palette();
    the_loading_photo_is_cut_clean();
    reads_a_bank_of_130_pictures();
    converts_the_pictures();
    the_bank_has_the_glass();
    a_blue_pillar_is_black();
    the_lamp_key_is_a_red_lamp();
    an_empty_picture_is_see_through();
    the_lamp_key_marks_brake_lights();
    refuses_what_is_not_a_bank();
    return TEST_REPORT();
}

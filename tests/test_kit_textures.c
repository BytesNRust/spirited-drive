/* A kit texture's one PSD (formats/kit_textures.h): the layer "texture" back to the bank's palette indexes, the layer "mask" to the mask's
 * classes, what a paint program can do that is refused, and the round trip through the PSD Studio writes. No CD. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formats/car_mask_codec.h"
#include "formats/kit_textures.h"
#include "formats/psd_mask.h"
#include "formats/psd_read.h"
#include "psd_fixture.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

/* grey i at index i; 7 repeats 3's colour, 252 (a special one) has a colour of its own, 255 repeats 0's */
static void palette(uint8_t pal[768])
{
    for (int i = 0; i < 256; ++i) pal[3 * i] = pal[3 * i + 1] = pal[3 * i + 2] = (uint8_t)i;
    memcpy(pal + 3 * 7, pal + 3 * 3, 3);
    pal[3 * 252] = 200, pal[3 * 252 + 1] = 10, pal[3 * 252 + 2] = 20;
    memcpy(pal + 3 * 255, pal, 3);
}

static void test_indices(void)
{
    uint8_t pal[768];
    palette(pal);
    static const uint8_t rgba[6][4] = {
        { 100, 100, 100, 0 },     /* transparent */
        { 3, 3, 3, 255 },         /* two indexes hold it */
        { 3, 3, 3, 255 },
        { 200, 10, 20, 255 },     /* a special index's own colour */
        { 250, 0, 0, 255 },       /* a colour the palette does not hold */
        { 0, 0, 0, 255 },         /* black is 0, not the transparent 255 */
    };
    static const uint8_t base[6] = { 9, 7, 9, 1, 1, 255 };
    uint8_t got[6];
    kit_texture_indices(&rgba[0][0], 6, pal, NULL, got);
    CHECK(got[0] == 255 && got[1] == 3 && got[2] == 3 && got[3] == 252 && got[5] == 0, "no base: %d %d %d %d %d", got[0], got[1], got[2], got[3], got[5]);
    CHECK(got[4] < 250, "nearest is one of the bank's own colours: %d", got[4]);
    kit_texture_indices(&rgba[0][0], 6, pal, base, got);
    CHECK(got[1] == 7, "the base index of the same colour is kept: %d", got[1]);
    CHECK(got[2] == 3 && got[3] == 252 && got[5] == 0, "a base of another colour, or transparent, is not: %d %d %d", got[2], got[3], got[5]);
}

static void test_needs_base(void)
{
    uint8_t pal[768];
    palette(pal);
    static const uint8_t plain[4] = { 0, 3, 252, 255 }, repeated[2] = { 3, 7 };
    CHECK(!kit_texture_needs_base(plain, 4, pal), "lowest indexes and transparency need none");
    CHECK(kit_texture_needs_base(repeated, 2, pal), "the second of two equal colours needs it");
}

static void test_class_colours(void)
{
    static const int classes[] = { CAR_MASK_PAINT, CAR_MASK_SHINE, CAR_MASK_POLICE_LEFT, CAR_MASK_POLICE_RIGHT, CAR_MASK_POPUP, CAR_MASK_BODY, CAR_MASK_BLACK,
                                   CAR_MASK_BRAKE, CAR_MASK_POSITION, CAR_MASK_HEADLIGHT, CAR_MASK_REVERSE, CAR_MASK_MATTE };
    for (size_t i = 0; i < sizeof classes / sizeof *classes; ++i) {
        uint8_t px[4], *grey = NULL;
        car_mask_class_colour(classes[i], px);
        const FxLayer l = { "mask", NULL, 0, 0, 0, 1, 1, px, 0, 1, 0 };
        FxBuf f = fx_psd(1, 1, &l, 1, 8, 3, 1);
        uint32_t w, h;
        char why[128] = "";
        CHECK(px[3] == 255 && psd_car_mask_bytes(f.p, f.n, &grey, &w, &h, why, sizeof why) && grey[0] == classes[i], "class %d reads as %d %s", classes[i], grey != NULL ? grey[0] : -1, why);
        free(grey), free(f.p);
    }
}

enum { W = 4, H = 2, N = W * H };

static void test_round_trip(void)
{
    uint8_t pal[768];
    palette(pal);
    static const uint8_t indices[N] = { 0, 3, 252, 255, 10, 20, 30, 40 };
    static const uint8_t classes[N] = { CAR_MASK_PAINT, CAR_MASK_SHINE, CAR_MASK_BODY, CAR_MASK_MATTE, CAR_MASK_POPUP, CAR_MASK_BRAKE, CAR_MASK_PAINT, CAR_MASK_BLACK };
    for (int painted = 0; painted < 2; ++painted) {
        size_t len = 0;
        uint8_t *psd = kit_texture_psd(indices, W, H, pal, 1, painted ? classes : NULL, &len);
        KitPsd got;
        char why[160] = "";
        CHECK(psd != NULL && kit_psd_read(psd, len, W, H, &got, why, sizeof why), "our PSD reads back: %s", why);
        if (psd != NULL && got.rgba != NULL) {
            uint8_t back[N];
            kit_texture_indices(got.rgba, N, pal, NULL, back);
            CHECK(memcmp(back, indices, N) == 0, "the indexes come back");
            CHECK(got.rgba[4 * 3 + 3] == 0, "index 255 is written transparent");
            if (painted) CHECK(got.mask != NULL && memcmp(got.mask, classes, N) == 0, "the classes come back");
            else CHECK(got.mask == NULL, "an empty mask layer is no mask");
        }
        kit_psd_free(&got);
        free(psd);
    }
}

/* a "texture" and one more layer over it, with `flags` for the two */
static int read_two(const char *below, const FxLayer *top, const int flags[2], int w, int h, char *why, size_t cap, KitPsd *got)
{
    static uint8_t grey[N * 4];
    memset(grey, 100, sizeof grey);
    for (int i = 0; i < N; ++i) grey[4 * i + 3] = 255;
    FxLayer l[2] = { { below, NULL, 0, 0, 0, W, H, grey, 1, 1, 0 }, *top };
    FxBuf f = fx_psd_flagged(W, H, l, 2, 8, 3, 1, flags);
    const int ok = kit_psd_read(f.p, f.n, (uint32_t)w, (uint32_t)h, got, why, cap);
    free(f.p);
    return ok;
}

static void test_refusals(void)
{
    static uint8_t paint[N * 4];
    memset(paint, 255, sizeof paint);
    const FxLayer extra = { "Layer 1", NULL, 0, 0, 0, W, H, paint, 0, 1, 0 }, empty = { "Layer 1", NULL, 0, 0, 0, 0, 0, NULL, 0, 1, 0 };
    const FxLayer mask = { "mask", NULL, 0, 0, 0, W, H, paint, 0, 1, 0 };
    static const int none[2] = { 0, 0 }, top_hidden[2] = { 0, FX_HIDDEN }, top_masked[2] = { 0, FX_MASKED }, below_masked[2] = { FX_MASKED, 0 };
    const struct { const char *below; const FxLayer *top; const int *flags; int w; const char *words; const char *what; } CASES[] = {
        { "texture", &extra, none, W, "Layer 1", "paint on a third layer" },
        { "texture", &extra, top_hidden, W, NULL, "a hidden reference layer" },
        { "texture", &empty, none, W, NULL, "an empty layer" },
        { "texture", &mask, none, W, NULL, "a painted mask" },
        { "texture", &mask, top_masked, W, "layer mask", "a layer mask on mask" },
        { "texture", &mask, below_masked, W, "layer mask", "a layer mask on texture" },
        { "Background", &mask, none, W, "no layer named \"texture\"", "a flattened file" },
        { "texture", &mask, none, W + 1, "resize", "another size" },
    };
    for (size_t i = 0; i < sizeof CASES / sizeof *CASES; ++i) {
        KitPsd got;
        char why[160] = "";
        const int ok = read_two(CASES[i].below, CASES[i].top, CASES[i].flags, CASES[i].w, H, why, sizeof why, &got);
        if (CASES[i].words == NULL) CHECK(ok, "%s: refused: %s", CASES[i].what, why);
        else CHECK(!ok && got.rgba == NULL && strstr(why, CASES[i].words) != NULL, "%s: \"%s\"", CASES[i].what, why);
        kit_psd_free(&got);
    }
}

/* paint in a group whose eye is off is not showing; in an open one it is */
static void test_groups(void)
{
    static uint8_t paint[N * 4];
    memset(paint, 255, sizeof paint);
    const FxLayer l[4] = {   /* bottom first: the texture, the group's end, its layer, the folder */
        { "texture", NULL, 0, 0, 0, W, H, paint, 0, 1, 0 },
        { "</Layer group>", NULL, PSD_LAYER_DIVIDER, 0, 0, 0, 0, NULL, 0, 0, 0 },
        { "Layer 1", NULL, 0, 0, 0, W, H, paint, 0, 1, 0 },
        { "refs", NULL, PSD_LAYER_OPEN_FOLDER, 0, 0, 0, 0, NULL, 0, 0, 0 },
    };
    for (int off = 0; off < 2; ++off) {
        const int flags[4] = { 0, 0, 0, off ? FX_HIDDEN : 0 };
        FxBuf f = fx_psd_flagged(W, H, l, 4, 8, 3, 1, flags);
        KitPsd got;
        char why[160] = "";
        CHECK(kit_psd_read(f.p, f.n, W, H, &got, why, sizeof why) == off, "a group with its eye %s: \"%s\"", off ? "off" : "on", why);
        kit_psd_free(&got);
        free(f.p);
    }
}

int main(void)
{
    test_indices();
    test_needs_base();
    test_class_colours();
    test_round_trip();
    test_refusals();
    test_groups();
    if (g_fail) fprintf(stderr, "%d failed\n", g_fail);
    else puts("kit_textures: ok");
    return g_fail != 0;
}

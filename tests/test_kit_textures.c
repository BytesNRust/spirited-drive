/* A kit texture's one PSD (formats/kit_textures.h): the layer "texture" back to the bank's palette indexes, the layer "mask" to the mask's
 * classes, what a paint program can do that is refused, and the round trip through the PSD Studio writes. No CD. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formats/car_mask_codec.h"
#include "formats/kit_textures.h"
#include "formats/png.h"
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

/* a kit's art-source/textures over its bank: each PSD becomes the bank's PNG and, when painted, the mask; other files are left alone */
static void test_convert(void)
{
    uint8_t pal[768];
    palette(pal);
    static const uint8_t before[N] = { 1, 1, 1, 1, 1, 1, 1, 1 }, edited[N] = { 0, 7, 252, 255, 10, 20, 30, 40 };
    static const uint8_t classes[N] = { CAR_MASK_SHINE, 0, 0, 0, 0, 0, 0, CAR_MASK_BRAKE };
    FileSet bank, src, masks;
    fileset_init(&bank), fileset_init(&src), fileset_init(&masks);
    uint8_t *old = NULL, *base = NULL;
    size_t old_len = 0, base_len = 0, psd_len = 0, plain_len = 0;
    CHECK(png_write_indexed(before, W, H, pal, &old, &old_len) == PNG_OK && png_write_indexed(edited, W, H, pal, &base, &base_len) == PNG_OK, "fixtures");
    uint8_t *psd = kit_texture_psd(edited, W, H, pal, 1, classes, &psd_len), *plain = kit_texture_psd(edited, W, H, pal, 1, NULL, &plain_len);
    fileset_add(&bank, "0001_body.png", old, old_len), fileset_add(&bank, "0002_tire.png", old, old_len), fileset_add(&bank, "0003_kept.png", old, old_len);
    fileset_add(&src, "0001_body.psd", psd, psd_len), fileset_add(&src, "0001_body.base.png", base, base_len), fileset_add(&src, "0002_tire.psd", plain, plain_len);
    fileset_add(&src, "0002_tire.before-resize.psd", (const uint8_t *)"not a psd", 9);
    ExchangeError err = { "" };
    uint32_t moved = 0;
    CHECK(kit_textures_convert(&bank, pal, &src, "_lo", &masks, &moved, &err), "%s", err.message);
    static const char *const NAMES[3] = { "0001_body.png", "0002_tire.png", "0003_kept.png" };
    static const uint8_t *WANT[3];
    static const uint8_t tire[N] = { 0, 3, 252, 255, 10, 20, 30, 40 };   /* no base: the lowest index of 7's colour */
    WANT[0] = edited, WANT[1] = tire, WANT[2] = before;
    for (int i = 0; i < 3; ++i) {
        const SetFile *f = fileset_find(&bank, NAMES[i]);
        PngImage img = { 0 };
        CHECK(f != NULL && png_read(f->data, f->size, &img) == PNG_OK && img.indexed && memcmp(img.pixels, WANT[i], N) == 0 && memcmp(img.palette, pal, 768) == 0, "%s", NAMES[i]);
        png_free(img.pixels);
    }
    CHECK(masks.count == 1 && fileset_find(&masks, "body_lo_mask.png") != NULL, "one mask, of the painted one, under the game's name: %zu", masks.count);

    fileset_add(&src, "0009_gone.psd", psd, psd_len);
    CHECK(!kit_textures_convert(&bank, pal, &src, "", &masks, NULL, &err) && strstr(err.message, "0009_gone") != NULL, "a PSD with no texture: \"%s\"", err.message);
    png_free(old), png_free(base), free(psd), free(plain);
    fileset_free(&bank), fileset_free(&src), fileset_free(&masks);
}

/* the inverse: a bank and its masks into PSDs, and those PSDs back into the same bank and masks */
static void test_make(void)
{
    uint8_t pal[768];
    palette(pal);
    static const uint8_t pixels[N] = { 0, 7, 252, 255, 10, 20, 30, 40 }, plain[N] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    static const uint8_t classes[N] = { CAR_MASK_SHINE, 0, 0, 0, 0, 0, 0, CAR_MASK_BRAKE };
    FileSet bank, masks, textures, again;
    fileset_init(&bank), fileset_init(&masks), fileset_init(&textures), fileset_init(&again);
    uint8_t *a = NULL, *b = NULL, *m = NULL;
    size_t a_len = 0, b_len = 0, m_len = 0;
    CHECK(png_write_indexed(pixels, W, H, pal, &a, &a_len) == PNG_OK && png_write_indexed(plain, W, H, pal, &b, &b_len) == PNG_OK &&
          car_mask_write_grey(classes, W, H, &m, &m_len), "fixtures");
    fileset_add(&bank, "0001_frnt.png", a, a_len), fileset_add(&bank, "0002_tire.png", b, b_len), fileset_add(&bank, "0003_side.png", b, b_len);
    fileset_add(&bank, "entries.tsv", (const uint8_t *)"x", 1);
    fileset_add(&masks, "frnt_lo_mask.png", m, m_len);
    ExchangeError err = { "" };
    CHECK(kit_textures_make(&textures, &bank, pal, &masks, "_lo", &err), "%s", err.message);
    CHECK(fileset_find(&textures, "0001_frnt.psd") != NULL && fileset_find(&textures, "0002_tire.psd") != NULL && fileset_find(&textures, "0003_side.psd") != NULL, "a PSD a bitmap");
    CHECK(fileset_find(&textures, "0001_frnt.base.png") != NULL, "index 7 has another's colour: its indexes are kept beside");
    CHECK(fileset_find(&textures, "0002_tire.base.png") == NULL && textures.count == 4, "no base where colour is enough: %zu", textures.count);
    static const char *const NAMES[3] = { "0001_frnt.psd", "0002_tire.psd", "0003_side.psd" };
    static const int LAYERS[3] = { 2, 1, 2 };   /* a tyre takes no mask */
    /* (one that has a mask all the same keeps it: below) */
    for (int i = 0; i < 3; ++i) {
        const SetFile *f = fileset_find(&textures, NAMES[i]);
        PsdFile psd = { 0 };
        char why[128] = "";
        CHECK(f != NULL && psd_parse(f->data, f->size, NULL, 0, &psd, why, sizeof why) && psd.count == LAYERS[i], "%s: layers %d %s", NAMES[i], psd.count, why);
        psd_free(&psd);
    }
    FileSet back;
    fileset_init(&back);
    fileset_add(&back, "0001_frnt.png", b, b_len), fileset_add(&back, "0002_tire.png", a, a_len), fileset_add(&back, "0003_side.png", a, a_len);
    CHECK(kit_textures_convert(&back, pal, &textures, "_lo", &again, NULL, &err), "%s", err.message);
    for (int i = 0; i < 3; ++i) {
        const char *name = i == 0 ? "0001_frnt.png" : i == 1 ? "0002_tire.png" : "0003_side.png";
        const SetFile *f = fileset_find(&back, name);
        PngImage img = { 0 };
        CHECK(f != NULL && png_read(f->data, f->size, &img) == PNG_OK && memcmp(img.pixels, i == 0 ? pixels : plain, N) == 0, "%s back", name);
        png_free(img.pixels);
    }
    const SetFile *got = fileset_find(&again, "frnt_lo_mask.png");
    uint8_t parsed[N] = { 0 };
    CHECK(again.count == 1 && got != NULL && car_mask_parse(got->data, got->size, W, H, parsed) && memcmp(parsed, classes, N) == 0, "the mask back");
    FileSet tyre;
    fileset_init(&tyre);
    fileset_add(&masks, "tire_lo_mask.png", m, m_len);
    CHECK(kit_textures_make(&tyre, &bank, pal, &masks, "_lo", &err), "%s", err.message);
    const SetFile *t = fileset_find(&tyre, "0002_tire.psd");
    PsdFile psd = { 0 };
    char why[128] = "";
    CHECK(t != NULL && psd_parse(t->data, t->size, NULL, 0, &psd, why, sizeof why) && psd.count == 2, "a tyre's mask is not dropped");
    psd_free(&psd), fileset_free(&tyre);
    png_free(a), png_free(b), png_free(m);
    fileset_free(&bank), fileset_free(&masks), fileset_free(&textures), fileset_free(&again), fileset_free(&back);
}

int main(void)
{
    test_indices();
    test_needs_base();
    test_class_colours();
    test_round_trip();
    test_refusals();
    test_groups();
    test_convert();
    test_make();
    if (g_fail) fprintf(stderr, "%d failed\n", g_fail);
    else puts("kit_textures: ok");
    return g_fail != 0;
}

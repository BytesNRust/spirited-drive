/* The dash PSD of a car kit (editor/dash_psd.c): the car's screen under the mask layer, the mask starting as the night picture the car has today. Read back by
 * the reader the Studio converts it with (psd_dash_mask_bytes). */
#include "dash_psd.h"
#include "formats/dash_png.h"
#include "formats/png.h"
#include "formats/psd_mask.h"
#include "formats/psd_read.h"
#include "formats/shpi_build.h"
#include "psd_manifest.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

enum { W = 640, H = 480 };
/* the dials' boxes: left, top, width, height */
enum { TACH_X = 100, TACH_Y = 300, TACH_W = 60, TACH_H = 60, SPED_X = 400, SPED_Y = 280, SPED_W = 120, SPED_H = 96 };

/* a palette whose colour 8 is (10, 20, 30) in 6 bits, a screen of it with one see-through pixel, and the two dials */
static uint8_t *bank_of(size_t *len)
{
    static uint8_t pal[768], screen[W * H], dial[SPED_W * SPED_H];
    for (int i = 0; i < 256; i++) pal[3 * i] = 10, pal[3 * i + 1] = 20, pal[3 * i + 2] = 30;
    memset(screen, 8, sizeof screen);
    screen[0] = 0xff;
    ShpiDescEntry e[4];
    memset(e, 0, sizeof e);
    static const char *const names[4] = { "dash", "!pal", "tach", "sped" };
    for (int i = 0; i < 4; i++) {
        memcpy(e[i].name, names[i], 4);
        e[i].dir_index = i, e[i].block_size = SHPI_BLOCK_AUTO, e[i].type = 0x7b, e[i].data = dial;
    }
    e[0].width = W, e[0].height = H, e[0].data = screen, e[0].block_size = 16 + W * H;
    e[1].type = 0x22, e[1].width = 256, e[1].height = 3, e[1].data = pal;
    e[2].width = TACH_W, e[2].height = TACH_H, e[2].misc[2] = TACH_X, e[2].misc[3] = TACH_Y;
    e[3].width = SPED_W, e[3].height = SPED_H, e[3].misc[2] = SPED_X, e[3].misc[3] = SPED_Y;
    uint8_t *bank = NULL;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(shpi_build(e, 4, &bank, len, &err), 1);
    return bank;
}

/* most of the game's banks name no "!pal": the palette is the entry that follows the screen's block */
static void test_palette_after_the_screen(void)
{
    size_t bank_len = 0, len = 0;
    uint8_t *bank = bank_of(&bank_len);
    for (size_t i = 16; i + 4 <= 16 + 8 * 4; i += 8)
        if (memcmp(bank + i, "!pal", 4) == 0) memcpy(bank + i, "xxxx", 4);
    char why[160] = "";
    uint8_t *psd = dash_psd_bytes(bank, bank_len, NULL, 0, &len, why, sizeof why);
    CHECK(psd != NULL);
    if (psd != NULL) {
        static const char *const want[1] = { "dash" };
        PsdFile file;
        CHECK_EQ_INT(psd_parse(psd, len, want, 1, &file, why, sizeof why), 1);
        if (file.count == 2 && file.layers[0].rgba != NULL) CHECK_EQ_INT(file.layers[0].rgba[4 + 2], 120);
        psd_free(&file);
    }
    free(psd), free(bank);
}

static uint8_t *classes_of(const uint8_t *psd, size_t len)
{
    uint8_t *classes = NULL;
    uint32_t w = 0, h = 0;
    char why[160] = "";
    CHECK_EQ_INT(psd_dash_mask_bytes(psd, len, &classes, NULL, &w, &h, why, sizeof why), 1);
    CHECK_EQ_INT(w, W);
    CHECK_EQ_INT(h, H);
    return classes;
}

static void test_dials(void)
{
    size_t bank_len = 0, len = 0;
    uint8_t *bank = bank_of(&bank_len);
    char why[160] = "";
    uint8_t *psd = dash_psd_bytes(bank, bank_len, NULL, 0, &len, why, sizeof why);
    CHECK(psd != NULL);
    if (psd != NULL) {
        uint8_t *c = classes_of(psd, len);
        if (c != NULL) {
            CHECK_EQ_INT(c[(TACH_Y + TACH_H / 2) * W + TACH_X + TACH_W / 2], 128);   /* inside the dial: its bright marks lit */
            CHECK_EQ_INT(c[(SPED_Y + SPED_H / 2) * W + SPED_X + SPED_W / 2], 128);
            CHECK_EQ_INT(c[(TACH_Y + TACH_H / 2) * W + TACH_X + 1], 64);             /* the ellipse's rim: the dash's art */
            CHECK_EQ_INT(c[(TACH_Y + 1) * W + TACH_X + 1], 0);                       /* the box's corner, outside both */
            CHECK_EQ_INT(c[240 * W + 320], 0);
        }
        free(c);
        static const char *const want[2] = { "dash", "mask" };
        PsdFile file;
        char rerr[160];
        CHECK_EQ_INT(psd_parse(psd, len, want, 2, &file, rerr, sizeof rerr), 1);
        CHECK_EQ_INT(file.count, 2);
        if (file.count == 2 && file.layers[0].rgba != NULL) {
            CHECK(strcmp(file.layers[0].name, "dash") == 0);
            CHECK(strcmp(file.layers[1].name, "mask") == 0);
            CHECK_EQ_INT(file.layers[0].rgba[4 + 0], 40);    /* the screen in its palette, 6 bits expanded */
            CHECK_EQ_INT(file.layers[0].rgba[4 + 2], 120);
            CHECK_EQ_INT(file.layers[0].rgba[0], 0);         /* see-through: black, as the windscreen is */
        }
        psd_free(&file);
    }
    free(psd), free(bank);
    psd = dash_psd_bytes((const uint8_t *)"nonsense", 8, NULL, 0, &len, why, sizeof why);
    CHECK(psd == NULL);
    CHECK(why[0] != '\0');
}

/* every class of a mask the car has goes into the layer and comes back */
static void test_mask_kept(void)
{
    static uint8_t given[W * H];
    static const uint8_t kinds[] = { 0, 64, 128, 160, 192, 255 };
    for (int i = 0; i < W * H; i++) given[i] = kinds[(i / W / 80) % 6];
    uint8_t *png = NULL;
    size_t png_len = 0, bank_len = 0, len = 0;
    CHECK_EQ_INT(dash_png_write(given, W, H, &png, &png_len), 1);
    uint8_t *bank = bank_of(&bank_len);
    char why[160] = "";
    uint8_t *psd = dash_psd_bytes(bank, bank_len, png, png_len, &len, why, sizeof why);
    CHECK(psd != NULL);
    if (psd != NULL) {
        uint8_t *c = classes_of(psd, len);
        if (c != NULL) CHECK(memcmp(c + W, given + W, (size_t)W * (H - 1)) == 0);
        free(c);
    }
    free(psd), free(png), free(bank);
}

static void test_create(void)
{
    char root[] = "/tmp/dash_psd_XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    char gen[256], mask[300], manifest[300], psd[300];
    snprintf(gen, sizeof gen, "%s/art-generated", root);
    mkdir(gen, 0755);
    snprintf(gen, sizeof gen, "%s/art-generated/dash_masks", root);
    mkdir(gen, 0755);
    snprintf(mask, sizeof mask, "%s/dash_mask.png", gen);
    snprintf(manifest, sizeof manifest, "%s/art-generated/.generated.tsv", root);
    snprintf(psd, sizeof psd, "%s/art-source/masks/dash.psd", root);
    static uint8_t lit[W * H];
    memset(lit, 255, sizeof lit);
    uint8_t *png = NULL;
    size_t png_len = 0, bank_len = 0;
    CHECK_EQ_INT(dash_png_write(lit, W, H, &png, &png_len), 1);
    FILE *f = fopen(mask, "wb");
    CHECK(f != NULL && fwrite(png, 1, png_len, f) == png_len && fclose(f) == 0);
    uint8_t *bank = bank_of(&bank_len);
    char why[200] = "";
    CHECK_EQ_INT(dash_psd_create(root, bank, bank_len, manifest, why, sizeof why), 1);
    CHECK_EQ_INT(access(psd, F_OK), 0);
    Manifest m;
    CHECK_EQ_INT(manifest_load(manifest, &m), 1);
    CHECK_EQ_INT(manifest_state(&m, gen, "dash_mask.png"), GEN_OK);   /* the Studio's own now: a conversion replaces it without asking */
    CHECK_EQ_INT(dash_psd_create(root, bank, bank_len, manifest, why, sizeof why), 0);
    CHECK(strstr(why, "already") != NULL);
    free(bank), free(png);
    unlink(psd), unlink(mask), unlink(manifest), rmdir(gen);
    char sub[300];
    snprintf(sub, sizeof sub, "%s/art-generated", root), rmdir(sub);
    snprintf(sub, sizeof sub, "%s/art-source/masks", root), rmdir(sub);
    snprintf(sub, sizeof sub, "%s/art-source", root), rmdir(sub);
    rmdir(root);
}

/* a dash_mask.png of the player's at dir/file, then the PSD made over it */
static void create_over(const uint8_t *png, size_t png_len, int sampled)
{
    char root[] = "/tmp/dash_psd_XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    char gen[256], mask[300], manifest[300], psd[300], sub[300];
    snprintf(sub, sizeof sub, "%s/art-generated", root);
    mkdir(sub, 0755);
    snprintf(gen, sizeof gen, "%s/art-generated/dash_masks", root);
    mkdir(gen, 0755);
    snprintf(mask, sizeof mask, "%s/dash_mask.png", gen);
    snprintf(manifest, sizeof manifest, "%s/art-generated/.generated.tsv", root);
    snprintf(psd, sizeof psd, "%s/art-source/masks/dash.psd", root);
    FILE *f = fopen(mask, "wb");
    CHECK(f != NULL && fwrite(png, 1, png_len, f) == png_len && fclose(f) == 0);
    size_t bank_len = 0, len = 0;
    uint8_t *bank = bank_of(&bank_len);
    char why[200] = "";
    CHECK_EQ_INT(dash_psd_create(root, bank, bank_len, manifest, why, sizeof why), 1);
    Manifest m;
    const int loaded = manifest_load(manifest, &m);
    if (sampled) {
        CHECK(loaded && manifest_state(&m, gen, "dash_mask.png") == GEN_OK);
        static uint8_t file[8 * 1024 * 1024];
        f = fopen(psd, "rb");
        len = f != NULL ? fread(file, 1, sizeof file, f) : 0;
        if (f != NULL) fclose(f);
        uint8_t *c = classes_of(file, len);
        if (c != NULL) {   /* left half lit, right half the dash's art; no dials over the player's own */
            CHECK_EQ_INT(c[10 * W + 10], 255);
            CHECK_EQ_INT(c[10 * W + 630], 64);
            CHECK_EQ_INT(c[(TACH_Y + TACH_H / 2) * W + TACH_X + TACH_W / 2], 255);
        }
        free(c);
    } else
        CHECK(!loaded || manifest_state(&m, gen, "dash_mask.png") != GEN_OK);   /* not in the PSD: a conversion must not take it for Studio's own */
    free(bank);
    unlink(psd), unlink(mask), unlink(manifest), rmdir(gen);
    snprintf(sub, sizeof sub, "%s/art-generated", root), rmdir(sub);
    snprintf(sub, sizeof sub, "%s/art-source/masks", root), rmdir(sub);
    snprintf(sub, sizeof sub, "%s/art-source", root), rmdir(sub);
    rmdir(root);
}

/* the game scales a mask of any size: so does the PSD */
static void test_mask_of_another_size(void)
{
    enum { SW = 64, SH = 48 };
    static uint8_t small[SW * SH];
    for (int i = 0; i < SW * SH; i++) small[i] = i % SW < SW / 2 ? 255 : 64;
    uint8_t *png = NULL;
    size_t png_len = 0;
    CHECK_EQ_INT(dash_png_write(small, SW, SH, &png, &png_len), 1);
    create_over(png, png_len, 1);
    free(png);
    create_over((const uint8_t *)"not a picture", 13, 0);
}

/* the wide dash's PSD (art-source/dash_wide): its mask starts as the car's screen's in the frame's place, and converting it makes <STEM>_mask.png */
static void test_wide(void)
{
    enum { WW = 1344, WH = 576, X = 352, Y = 96 };
    char root[] = "/tmp/dash_psd_XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    char psd[300], png[300], sub[300];
    snprintf(psd, sizeof psd, "%s/art-source/dash_wide/SUPRA.psd", root);
    snprintf(png, sizeof png, "%s/art-generated/dash_wide/SUPRA_mask.png", root);
    size_t bank_len = 0;
    uint8_t *bank = bank_of(&bank_len);
    char why[200] = "";
    CHECK_EQ_INT(dash_psd_wide_convert(root, "SUPRA", why, sizeof why), 0);   /* no PSD: nothing to do */
    CHECK_EQ_INT(dash_psd_wide_create(root, "SUPRA", bank, bank_len, why, sizeof why), 1);
    CHECK_EQ_INT(access(psd, F_OK), 0);
    CHECK_EQ_INT(dash_psd_wide_create(root, "SUPRA", bank, bank_len, why, sizeof why), 0);
    CHECK(strstr(why, "already") != NULL);
    CHECK_EQ_INT(dash_psd_wide_convert(root, "SUPRA", why, sizeof why), 1);
    static uint8_t file[2 * 1024 * 1024];
    FILE *f = fopen(png, "rb");
    const size_t n = f != NULL ? fread(file, 1, sizeof file, f) : 0;
    if (f != NULL) fclose(f);
    PngImage img = { 0 };
    CHECK_EQ_INT(png_read(file, n, &img), PNG_OK);
    CHECK_EQ_INT(img.width, WW);
    CHECK_EQ_INT(img.height, WH);
    if (img.pixels != NULL && img.indexed && img.width == WW && img.height == WH) {
        const uint8_t *const inside = img.palette + 3 * img.pixels[(size_t)(Y + TACH_Y + TACH_H / 2) * WW + X + TACH_X + TACH_W / 2];
        CHECK(inside[1] > 192 && inside[0] < 64 && inside[2] < 64);   /* the dial, where the car's screen is: green */
        const uint8_t *const side = img.palette + 3 * img.pixels[(size_t)300 * WW + 100];
        CHECK_EQ_INT(side[0] + side[1] + side[2], 0);   /* the sides: unmarked */
    }
    png_free(img.pixels);
    CHECK_EQ_INT(dash_psd_wide_convert(root, "SUPRA", why, sizeof why), 0);   /* up to date: a hand-edited PNG stays */
    struct utimbuf later = { time(NULL) + 100, time(NULL) + 100 };
    CHECK_EQ_INT(utime(psd, &later), 0);   /* the PSD painted and saved */
    CHECK_EQ_INT(dash_psd_wide_convert(root, "SUPRA", why, sizeof why), 1);
    f = fopen(psd, "wb");
    CHECK(f != NULL && fputs("broken", f) >= 0 && fclose(f) == 0);
    later.actime = later.modtime = time(NULL) + 200;
    utime(psd, &later);
    CHECK_EQ_INT(dash_psd_wide_convert(root, "SUPRA", why, sizeof why), -1);
    CHECK(why[0] != '\0');
    free(bank);
    unlink(psd), unlink(png);
    snprintf(sub, sizeof sub, "%s/art-generated/dash_wide", root), rmdir(sub);
    snprintf(sub, sizeof sub, "%s/art-generated", root), rmdir(sub);
    snprintf(sub, sizeof sub, "%s/art-source/dash_wide", root), rmdir(sub);
    snprintf(sub, sizeof sub, "%s/art-source", root), rmdir(sub);
    rmdir(root);
}

int main(void)
{
    test_wide();
    test_mask_of_another_size();
    test_dials();
    test_mask_kept();
    test_palette_after_the_screen();
    test_create();
    return TEST_REPORT();
}

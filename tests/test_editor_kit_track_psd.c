// A whole track's textures as PSDs (editor/kit_track_psd.h).
// usage: test_editor_kit_track_psd DIR          makes its own small kits under DIR
//        test_editor_kit_track_psd --real KIT   every texture of a kit of the CD: PSD made and applied writes nothing
#include "studio/fsio.h"
#include "formats/kit_textures.h"
#include "formats/png.h"
#include "formats/psd_mask.h"
#include "formats/psd_write.h"
#include "kit_track_psd.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static uint8_t PAL[768];   /* index i is the grey i, but 255 the see-through blue */

static void make_dirs(const char *path)
{
    char at[1024];
    snprintf(at, sizeof at, "%s", path);
    for (char *s = strchr(at + 1, '/'); s != NULL; s = strchr(s + 1, '/')) *s = '\0', mkdir(at, 0755), *s = '/';
    mkdir(at, 0755);
}

static void write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    fwrite(data, 1, n, f);
    fclose(f);
}

static void picture(const char *dir, const char *file, uint32_t w, uint32_t h, const uint8_t *pixels)
{
    char path[1100];
    uint8_t *png = NULL;
    size_t n = 0;
    snprintf(path, sizeof path, "%s/%s", dir, file);
    CHECK(png_write_indexed(pixels, w, h, PAL, &png, &n) == PNG_OK);
    write_file(path, png, n);
    free(png);
}

static void flat(const char *dir, const char *file, uint32_t w, uint32_t h, uint8_t index)
{
    uint8_t pixels[64];
    memset(pixels, index, sizeof pixels);
    picture(dir, file, w, h, pixels);
}

/* the indices of a picture, into `out` (at most 64) */
static void indices_of(const char *path, uint8_t *out, size_t n)
{
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, &err);
    PngImage img = { 0 };
    memset(out, 0, n);
    CHECK(data != NULL && png_read(data, size, &img) == PNG_OK && img.indexed && (size_t)img.width * img.height == n);
    if (img.pixels != NULL && (size_t)img.width * img.height == n) memcpy(out, img.pixels, n);
    png_free(img.pixels);
    free(data);
}

static void table(const char *dir, const char *rows)
{
    char path[1100];
    make_dirs(dir);
    snprintf(path, sizeof path, "%s/entries.tsv", dir);
    char text[1024];
    const int n = snprintf(text, sizeof text, "# index\tname_hex\tlabel\ttype\tblock_size\twidth\theight\tmisc0\tmisc1\tmisc2\tmisc3\tfile\ttail_hex\tpos\n%s", rows);
    write_file(path, text, (size_t)n);
}

#define ROW(label, file) "0\t00\t" label "\t123\tauto\t4\t4\t0\t0\t0\t0\t" file "\t\t0\n"

/* a stage's road: group 2, letter B (slot 7), near 4x4 and a far 2x2 */
static void make_stage_kit(const char *kit)
{
    static const char *const BANKS[] = { "day-english", "day-german" };
    for (int b = 0; b < 2; ++b) {
        char road[1024], board[1024];
        snprintf(road, sizeof road, "%s/stage1/art/%s/c0/c2", kit, BANKS[b]);
        snprintf(board, sizeof board, "%s/stage1/art/%s/c1/c3", kit, BANKS[b]);
        table(road, ROW("B000", "0000_B000.png") ROW("B001", "0001_B001.png"));
        flat(road, "0000_B000.png", 4, 4, 10);
        flat(road, "0001_B001.png", 2, 2, 99);   /* the CD's own far picture, not the near one shrunk */
        table(board, ROW("0000", "0000_0000.png"));
        flat(board, "0000_0000.png", 4, 4, 30);
    }
}

static const KitTrackTexture *named(const KitTrackTexture *all, int n, const char *name)
{
    for (int i = 0; i < n; ++i)
        if (strcmp(all[i].name, name) == 0) return &all[i];
    return NULL;
}

/* the PSD of `name` with `texels` as its 4x4 texture */
static void paint(const char *kit, const char *name, const uint8_t *texels)
{
    char path[1024];
    size_t n = 0;
    uint8_t *psd = kit_texture_psd(texels, 4, 4, PAL, 1, NULL, &n);
    CHECK(psd != NULL && kit_track_psd_path(kit, 1, name, path, sizeof path));
    if (psd != NULL) write_file(path, psd, n);
    free(psd);
}

static void stage_kit(const char *dir)
{
    char kit[1024], why[256] = "", near_en[1100], near_de[1100], far_en[1100], far_de[1100], psd[1024];
    uint8_t px[16], far[4];
    KitTrackTexture *all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    snprintf(kit, sizeof kit, "%s/stage-kit", dir);
    make_stage_kit(kit);
    const int n = kit_track_psd_list(kit, 1, all, KIT_TRACK_TEXTURES, why, sizeof why);
    CHECK_EQ_INT(n, 2);
    const KitTrackTexture *road = named(all, n, "slot_07"), *board = named(all, n, "scenery_03");
    CHECK(road != NULL && board != NULL);
    if (road == NULL || board == NULL) {
        free(all);
        return;
    }
    CHECK_EQ_INT(road->far_count, 1);
    CHECK(strcmp(road->near_picture, "c0/c2/0000_B000.png") == 0);

    CHECK(kit_track_psd_make(kit, 1, road, why, sizeof why));
    CHECK(kit_track_psd_path(kit, 1, "slot_07", psd, sizeof psd));
    CHECK(!kit_track_psd_make(kit, 1, road, why, sizeof why));   /* never over one that is there */

    int written = -1;
    CHECK(kit_track_psd_apply(kit, 1, road, &written, why, sizeof why));
    CHECK_EQ_INT(written, 0);

    /* the lower right quarter painted: both languages, and the far picture there alone */
    memset(px, 10, sizeof px);
    px[10] = px[11] = px[14] = px[15] = 200;
    paint(kit, "slot_07", px);
    CHECK(kit_track_psd_apply(kit, 1, road, &written, why, sizeof why));
    CHECK_EQ_INT(written, 4);
    snprintf(near_en, sizeof near_en, "%s/stage1/art/day-english/c0/c2/0000_B000.png", kit);
    snprintf(near_de, sizeof near_de, "%s/stage1/art/day-german/c0/c2/0000_B000.png", kit);
    snprintf(far_en, sizeof far_en, "%s/stage1/art/day-english/c0/c2/0001_B001.png", kit);
    snprintf(far_de, sizeof far_de, "%s/stage1/art/day-german/c0/c2/0001_B001.png", kit);
    uint8_t got[16];
    indices_of(near_en, got, 16);
    CHECK(memcmp(got, px, 16) == 0);
    indices_of(near_de, got, 16);
    CHECK(memcmp(got, px, 16) == 0);
    for (int i = 0; i < 2; ++i) {
        indices_of(i == 0 ? far_en : far_de, far, 4);
        CHECK_EQ_INT(far[0], 99);
        CHECK_EQ_INT(far[1], 99);
        CHECK_EQ_INT(far[2], 99);
        CHECK_EQ_INT(far[3], 200);
    }

    /* see-through texels stay see-through */
    px[0] = 255;
    paint(kit, "slot_07", px);
    CHECK(kit_track_psd_apply(kit, 1, road, &written, why, sizeof why));
    indices_of(near_en, got, 16);
    CHECK_EQ_INT(got[0], 255);

    /* another size: refused, nothing written */
    size_t size = 0;
    uint8_t *wrong = kit_texture_psd(px, 2, 2, PAL, 1, NULL, &size);
    write_file(psd, wrong, size);
    free(wrong);
    why[0] = '\0';
    CHECK(!kit_track_psd_apply(kit, 1, road, &written, why, sizeof why));
    CHECK(why[0] != '\0');
    indices_of(near_en, got, 16);
    CHECK_EQ_INT(got[15], 200);
    free(all);
}

/* a circuit's banks hold every texture: c0/c0 by "<id><letter><variant>", c1/c0 by "<id>00" */
static void circuit_kit(const char *dir)
{
    char kit[1024], road[1100], board[1100], why[256] = "";
    KitTrackTexture *all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    snprintf(kit, sizeof kit, "%s/circuit-kit", dir);
    snprintf(road, sizeof road, "%s/stage1/art/day-english/c0/c0", kit);
    snprintf(board, sizeof board, "%s/stage1/art/day-english/c1/c0", kit);
    table(road, ROW("02B1", "0001_02B1.png") ROW("02B0", "0000_02B0.png") ROW("00A0", "0002_00A0.png"));
    table(board, ROW("0500", "0000_0500.png"));
    flat(road, "0000_02B0.png", 4, 4, 1), flat(road, "0001_02B1.png", 2, 2, 1), flat(road, "0002_00A0.png", 4, 4, 1);
    flat(board, "0000_0500.png", 4, 4, 1);
    const int n = kit_track_psd_list(kit, 1, all, KIT_TRACK_TEXTURES, why, sizeof why);
    CHECK_EQ_INT(n, 3);
    CHECK(n == 3 && strcmp(all[0].name, "slot_00") == 0 && strcmp(all[1].name, "slot_07") == 0 && strcmp(all[2].name, "scenery_05") == 0);
    CHECK(n == 3 && all[1].far_count == 1);
    free(all);
}

static int marks_of(const char *psd, uint8_t at0, uint8_t at1)
{
    uint8_t *marks = NULL;
    uint32_t w = 0, h = 0;
    int lamp = 0;
    char why[200] = "";
    const int ok = psd_track_mask(psd, &marks, &lamp, &w, &h, why, sizeof why) && w == 4 && h == 4 && marks[0] == at0 && marks[1] == at1;
    free(marks);
    return ok;
}

/* a see-through texel stays see-through in a PSD that takes old marks */
static void see_through(const char *dir)
{
    char kit[1024], png[1100], why[256] = "";
    KitTrackTexture *all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    snprintf(kit, sizeof kit, "%s/clear-kit", dir);
    make_stage_kit(kit);
    uint8_t texels[16] = { 255, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10 };
    snprintf(png, sizeof png, "%s/stage1/art/day-english/c1/c3", kit);
    picture(png, "0000_0000.png", 4, 4, texels);
    snprintf(png, sizeof png, "%s/stage1/masks", kit), make_dirs(png);
    snprintf(png, sizeof png, "%s/stage1/masks/scenery_03.png", kit);
    uint8_t grey[16] = { 0, 255 }, *out = NULL;
    size_t len = 0;
    CHECK(png_write_grey(grey, 4, 4, &out, &len) == PNG_OK);
    write_file(png, out, len);
    free(out);
    const int n = kit_track_psd_list(kit, 1, all, KIT_TRACK_TEXTURES, why, sizeof why);
    const KitTrackTexture *board = named(all, n, "scenery_03");
    int written = -1;
    CHECK(board != NULL && kit_track_psd_make(kit, 1, board, why, sizeof why) && kit_track_psd_apply(kit, 1, board, &written, why, sizeof why));
    CHECK_EQ_INT(written, 0);
    free(all);
}

/* a kit from before: its mask PSDs in masks-psd and its PNGs in masks come into the texture PSDs, and stay where they are */
static void old_masks(const char *dir)
{
    char kit[1024], old[1100], png[1100], psd[1024], why[256] = "";
    snprintf(kit, sizeof kit, "%s/old-kit", dir);
    make_stage_kit(kit);
    snprintf(old, sizeof old, "%s/stage1/masks-psd", kit), make_dirs(old);
    snprintf(old, sizeof old, "%s/stage1/masks-psd/slot_07.psd", kit);
    uint8_t texture[64], mask[64] = { 0 };
    memset(texture, 255, sizeof texture);
    memset(mask, 255, 4);   /* texel 0, white: reflective */
    size_t n = 0;
    uint8_t *bytes = psd_write_masked("texture", texture, mask, 4, 4, &n);
    CHECK(bytes != NULL);
    write_file(old, bytes, n);
    free(bytes);
    snprintf(png, sizeof png, "%s/stage1/masks", kit), make_dirs(png);
    snprintf(png, sizeof png, "%s/stage1/masks/scenery_03.png", kit);
    uint8_t grey[16] = { 0, 255 }, *out = NULL;
    size_t len = 0;
    CHECK(png_write_grey(grey, 4, 4, &out, &len) == PNG_OK);
    write_file(png, out, len);
    free(out);

    int made = -1;
    CHECK(kit_track_psd_carry_old(kit, 1, &made, why, sizeof why));
    CHECK_EQ_INT(made, 1);   /* only what had a mask PSD: a PNG alone is still what the build takes */
    CHECK(kit_track_psd_path(kit, 1, "slot_07", psd, sizeof psd) && marks_of(psd, TRACK_MASK_REFLECTIVE, TRACK_MASK_NONE));
    struct stat st;
    CHECK(stat(old, &st) == 0);
    CHECK(kit_track_psd_carry_old(kit, 1, &made, why, sizeof why));
    CHECK_EQ_INT(made, 0);

    KitTrackTexture *all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    const int count = kit_track_psd_list(kit, 1, all, KIT_TRACK_TEXTURES, why, sizeof why);
    const KitTrackTexture *board = named(all, count, "scenery_03");
    CHECK(board != NULL && kit_track_psd_make(kit, 1, board, why, sizeof why));
    CHECK(kit_track_psd_path(kit, 1, "scenery_03", psd, sizeof psd) && marks_of(psd, TRACK_MASK_NONE, TRACK_MASK_REFLECTIVE));
    free(all);
}

/* what Studio does when a kit is opened or a PSD is saved: the pictures and the mask PNGs follow the PSDs */
static void sync_and_follow(const char *dir)
{
    char kit[1024], why[256] = "", psd[1024], near_en[1100], near_de[1100], png[1100];
    snprintf(kit, sizeof kit, "%s/sync-kit", dir);
    make_stage_kit(kit);
    snprintf(png, sizeof png, "%s/stage1/road", kit), make_dirs(png);   /* what counts as a stage */
    snprintf(png, sizeof png, "%s/studio", kit), make_dirs(png);
    snprintf(png, sizeof png, "%s/studio/origin.ini", kit);
    write_file(png, "origin=clone\n", 13);   /* a whole track's kit: its stages keep their masks in art-source/textures */
    snprintf(near_en, sizeof near_en, "%s/stage1/art/day-english/c0/c2/0000_B000.png", kit);
    snprintf(near_de, sizeof near_de, "%s/stage1/art/day-german/c0/c2/0000_B000.png", kit);
    int written = -1;
    CHECK(kit_track_psd_sync(kit, &written, why, sizeof why));
    CHECK_EQ_INT(written, 0);   /* no PSD: nothing to do */

    uint8_t texture[64], mask[64] = { 0 }, got[16];
    for (int i = 0; i < 16; ++i) texture[4 * i] = texture[4 * i + 1] = texture[4 * i + 2] = 50, texture[4 * i + 3] = 255;
    memset(mask, 255, 4);
    size_t n = 0;
    uint8_t night[64] = { 0 };
    memcpy(night, (const uint8_t[]){ 236, 190, 96, 255 }, 4);
    const PsdOutLayer layers[3] = { { "texture", texture, 1, 255, 0 }, { "color", night, 1, 255, 0 }, { "mask", mask, 1, 128, 0 } };
    uint8_t *bytes = psd_write(layers, 3, 4, 4, &n);
    CHECK(kit_track_psd_path(kit, 1, "slot_07", psd, sizeof psd));
    char folder[1100];
    snprintf(folder, sizeof folder, "%s/stage1/art-source/textures", kit), make_dirs(folder);
    write_file(psd, bytes, n);
    free(bytes);
    CHECK(kit_track_psd_sync(kit, &written, why, sizeof why));
    CHECK(written >= 2);
    indices_of(near_de, got, 16);
    CHECK_EQ_INT(got[0], 50);
    snprintf(png, sizeof png, "%s/stage1/masks/slot_07.png", kit);
    struct stat st;
    CHECK(stat(png, &st) == 0);   /* the build takes the PNG */
    CHECK(kit_track_psd_sync(kit, &written, why, sizeof why));
    CHECK_EQ_INT(written, 0);

    /* a picture put over it (the Look step): the PSD takes it, keeps its mask, and the next sync leaves the picture */
    flat(folder, "unused.png", 4, 4, 0);
    char en[1100], de[1100];
    snprintf(en, sizeof en, "%s/stage1/art/day-english/c0/c2", kit);
    snprintf(de, sizeof de, "%s/stage1/art/day-german/c0/c2", kit);
    flat(en, "0000_B000.png", 4, 4, 77), flat(de, "0000_B000.png", 4, 4, 77);
    CHECK(kit_track_psd_follow(kit, 1, "c0/c2/0000_B000.png", why, sizeof why));
    CHECK(marks_of(psd, TRACK_MASK_REFLECTIVE, TRACK_MASK_NONE));
    uint32_t w = 0, h = 0;
    uint8_t *const kept = psd_track_color(psd, &w, &h);   /* and its colour layer */
    CHECK(kept != NULL && w == 4 && h == 4 && kept[0] == 236 && kept[2] == 96 && kept[3] == 255);
    free(kept);
    CHECK(kit_track_psd_sync(kit, &written, why, sizeof why));
    CHECK_EQ_INT(written, 0);
    indices_of(near_en, got, 16);
    CHECK_EQ_INT(got[0], 77);
    CHECK(kit_track_psd_follow(kit, 1, "c1/c3/0000_0000.png", why, sizeof why));   /* no PSD: nothing to follow */

    /* one that does not read is said, the rest goes on */
    write_file(psd, "junk", 4);
    CHECK(!kit_track_psd_sync(kit, &written, why, sizeof why));
    CHECK(strstr(why, "slot_07") != NULL);
}

static void real_kit(const char *kit)
{
    KitTrackTexture *all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    char why[256] = "";
    int total = 0;
    for (int stage = 1; stage <= kit_art_stages(kit); ++stage) {
        const int n = kit_track_psd_list(kit, stage, all, KIT_TRACK_TEXTURES, why, sizeof why);
        CHECK(n > 0);
        for (int i = 0; i < n; ++i) {
            int written = -1;
            CHECK(kit_track_psd_make(kit, stage, &all[i], why, sizeof why));
            CHECK(kit_track_psd_apply(kit, stage, &all[i], &written, why, sizeof why));
            CHECK_EQ_INT(written, 0);
            ++total;
        }
    }
    printf("%d textures; %s\n", total, why);
    CHECK(total > 20);
    free(all);
}

/* what a person does in their picture program, for the window's test: the first texture PSD of stage 1 painted in one colour. Prints its picture's name below the bank. */
static int repaint(const char *kit)
{
    KitTrackTexture *all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    char why[256] = "", psd[1024], path[1100];
    struct stat st;
    const int n = kit_track_psd_list(kit, 1, all, KIT_TRACK_TEXTURES, why, sizeof why);
    for (int i = 0; i < n; ++i) {
        if (!kit_track_psd_path(kit, 1, all[i].name, psd, sizeof psd) || stat(psd, &st) != 0) continue;
        ExchangeError err = { { 0 } };
        size_t size = 0, len = 0;
        PngImage img = { 0 };
        snprintf(path, sizeof path, "%s/stage1/art/day-english/%s", kit, all[i].near_picture);
        uint8_t *data = fsio_read_file(path, &size, &err);
        if (data == NULL || png_read(data, size, &img) != PNG_OK) return 1;
        uint8_t *texels = malloc((size_t)img.width * img.height);
        memset(texels, img.pixels[0] == 1 ? 2 : 1, (size_t)img.width * img.height);
        uint8_t *out = kit_texture_psd(texels, img.width, img.height, img.palette, 1, NULL, &len);
        write_file(psd, out, len);
        printf("%s\n", all[i].near_picture);
        free(out);
        free(texels);
        png_free(img.pixels);
        free(data);
        free(all);
        return 0;
    }
    free(all);
    return 1;
}

int main(int argc, char **argv)
{
    for (int i = 0; i < 255; ++i) PAL[3 * i] = PAL[3 * i + 1] = PAL[3 * i + 2] = (uint8_t)i;
    PAL[767] = 255;
    if (argc > 2 && strcmp(argv[1], "--repaint") == 0) return repaint(argv[2]);
    if (argc > 2 && strcmp(argv[1], "--real") == 0) real_kit(argv[2]);
    else {
        CHECK(argc > 1);
        if (argc > 1) {   /* a folder of its own each run: a PSD left by the last one is never written over */
            char run[1024];
            make_dirs(argv[1]);
            int i = 0;
            do snprintf(run, sizeof run, "%s/run%d", argv[1], ++i);
            while (mkdir(run, 0755) != 0 && i < 100000);
            stage_kit(run), circuit_kit(run), see_through(run), old_masks(run), sync_and_follow(run);
        }
    }
    return TEST_REPORT();
}

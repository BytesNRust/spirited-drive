// A whole track's textures as PSDs (editor/kit_track_psd.h).
// usage: test_editor_kit_track_psd DIR          makes its own small kits under DIR
//        test_editor_kit_track_psd --real KIT   every texture of a kit of the CD: PSD made and applied writes nothing
#include "studio/fsio.h"
#include "formats/kit_textures.h"
#include "formats/png.h"
#include "kit_track_psd.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(p, m) _mkdir(p)
#endif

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
    if (road == NULL || board == NULL) return free(all);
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

int main(int argc, char **argv)
{
    for (int i = 0; i < 255; ++i) PAL[3 * i] = PAL[3 * i + 1] = PAL[3 * i + 2] = (uint8_t)i;
    PAL[767] = 255;
    if (argc > 2 && strcmp(argv[1], "--real") == 0) real_kit(argv[2]);
    else {
        CHECK(argc > 1);
        if (argc > 1) stage_kit(argv[1]), circuit_kit(argv[1]);
    }
    return TEST_REPORT();
}

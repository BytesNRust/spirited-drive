/* The pictures of a track kit (editor/kit_art.h): the banks of a stage, which pictures differ from the kit's base, and putting one back.
 * usage: test_editor_kit_art KIT RED.png   (a kit as tnfs-studio track kit made it, and any other PNG: tests/editor_kit_art.sh)
 *        test_editor_kit_art --oversize KIT   (stage 1's pictures at the largest size)
 *        test_editor_kit_art --size FAM NAME   (prints the size of a picture of a built FAM)
 *        test_editor_kit_art --paint-psd FILE   (writes a mask PSD with one painted texel, for the script) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formats/png.h"
#include "formats/resource_exchange.h"
#include "kit_art.h"
#include "psd_fixture.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static long size_of(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return -1;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fclose(f);
    return n;
}

static uint8_t *read_all(const char *path, size_t *n)
{
    const long size = size_of(path);
    FILE *f = size >= 0 ? fopen(path, "rb") : NULL;
    uint8_t *data = f != NULL ? malloc((size_t)size + 1) : NULL;
    *n = data != NULL ? fread(data, 1, (size_t)size, f) : 0;
    if (data != NULL) data[*n] = '\0';
    if (f != NULL) fclose(f);
    return data;
}

/* 1 when the PNG `path` is w x h and indexed */
static int picture_is(const char *path, uint32_t w, uint32_t h)
{
    size_t n = 0;
    uint8_t *data = read_all(path, &n);
    PngImage img = { 0 };
    const int ok = data != NULL && png_read(data, n, &img) == PNG_OK && img.indexed && img.width == w && img.height == h;
    png_free(img.pixels);
    free(data);
    return ok;
}

/* 1 when the entries.tsv beside `path` has a row for that file saying w x h and an automatic block size */
static int row_is(const char *path, int w, int h)
{
    char tsv[1024], want[64], file[128];
    const char *slash = strrchr(path, '/');
    snprintf(tsv, sizeof tsv, "%.*s/entries.tsv", (int)(slash - path), path);
    snprintf(want, sizeof want, "\tauto\t%d\t%d\t", w, h);
    snprintf(file, sizeof file, "\t%s\t", slash + 1);
    size_t n = 0;
    char *text = (char *)read_all(tsv, &n);
    int ok = 0;
    for (char *line = text != NULL ? strtok(text, "\n") : NULL; line != NULL; line = strtok(NULL, "\n"))
        if (strstr(line, file) != NULL) ok = strstr(line, want) != NULL;
    free(text);
    return ok;
}

static int same_file(const char *path, const uint8_t *was, size_t was_n)
{
    size_t n = 0;
    uint8_t *data = read_all(path, &n);
    const int ok = data != NULL && n == was_n && memcmp(data, was, n) == 0;
    free(data);
    return ok;
}

/* "WxH" of the picture `name` in the FAM `path`, as its export has it */
static int fam_size(const char *path, const char *name)
{
    size_t n = 0;
    uint8_t *data = read_all(path, &n);
    FileSet files;
    fileset_init(&files);
    ExchangeError err = { { 0 } };
    const int ok = data != NULL && resource_export(data, n, "x.fam", NULL, &files, &err);
    const SetFile *f = ok ? fileset_find(&files, name) : NULL;
    uint32_t w = 0, h = 0;
    if (f != NULL) png_size(f->data, f->size, &w, &h);
    if (f != NULL) printf("%ux%u\n", w, h);
    fileset_free(&files);
    free(data);
    return f != NULL ? 0 : 1;
}

/* every picture but the horizon of stage 1's first bank at the largest size: far past what the game reads of a FAM */
static int oversize(const char *kit)
{
    int parts[KIT_ART_BANKS];
    char why[200] = "";
    KitArt art;
    if (kit_art_banks(kit, 1, parts, KIT_ART_BANKS) == 0 || !kit_art_scan(kit, 1, parts[0], &art, why, sizeof why)) return 1;
    int ok = art.count > 1;
    for (int i = 0; ok && i < art.count; ++i)
        if (strstr(art.item[i].name, "horz") == NULL) ok = kit_art_set(kit, 1, parts[0], art.item[i].name, NULL, KIT_ART_SIDE, KIT_ART_SIDE, why, sizeof why);
    if (!ok) fprintf(stderr, "oversize: %s\n", why);
    kit_art_free(&art);
    return ok ? 0 : 1;
}

/* Resize and Replace (kit_art_set): the picture and its row in entries.tsv, then Revert */
static void sizes(const char *kit, int part, const char *name, const char *red)
{
    char why[200] = "", path[1024], tsv[1024];
    if (!kit_art_path(kit, 1, part, name, path, sizeof path)) { CHECK(0, "path of %s", name); return; }
    snprintf(tsv, sizeof tsv, "%.*s/entries.tsv", (int)(strrchr(path, '/') - path), path);
    size_t png_n = 0, tsv_n = 0, n = 0;
    uint8_t *png = read_all(path, &png_n), *table = read_all(tsv, &tsv_n);
    uint32_t w = 0, h = 0;
    CHECK(png != NULL && table != NULL && png_size(png, png_n, &w, &h) == PNG_OK, "%s as made", path);

    CHECK(kit_art_set(kit, 1, part, name, NULL, 64, 48, why, sizeof why), "resize: %s", why);
    CHECK(picture_is(path, 64, 48) && row_is(path, 64, 48), "64 x 48, picture and table");
    KitArt art;
    CHECK(kit_art_scan(kit, 1, part, &art, why, sizeof why) && art.changed == 1, "a resized picture is changed: %d %s", art.changed, why);
    kit_art_free(&art);

    CHECK(kit_art_set(kit, 1, part, name, red, 0, 0, why, sizeof why), "replace: %s", why);
    CHECK(picture_is(path, 64, 48), "replacing keeps the entry's size");
    CHECK(kit_art_set(kit, 1, part, name, red, 40, 40, why, sizeof why), "resize with a picture: %s", why);
    CHECK(picture_is(path, 40, 40) && row_is(path, 40, 40), "40 x 40");

    uint8_t *edited = read_all(path, &n);
    why[0] = '\0';
    CHECK(!kit_art_set(kit, 1, part, name, NULL, 0, 16, why, sizeof why) && why[0] != '\0', "a height alone is refused");
    CHECK(!kit_art_set(kit, 1, part, name, NULL, KIT_ART_SIDE + 1, 16, why, sizeof why), "a side past the limit");
    CHECK(!kit_art_set(kit, 1, part, name, tsv, 0, 0, why, sizeof why), "a file that is no PNG");
    CHECK(!kit_art_set(kit, 1, part, "no/such.png", NULL, 8, 8, why, sizeof why), "a picture the bank has not");
    CHECK(edited != NULL && same_file(path, edited, n), "a refusal writes nothing");
    free(edited);

    CHECK(kit_art_revert(kit, 1, part, name, why, sizeof why), "revert: %s", why);
    CHECK(same_file(path, png, png_n), "the picture is the kit's again");
    CHECK(same_file(tsv, table, tsv_n), "and its table");
    free(png);
    free(table);
}

/* the horizon: replaced at its own size, never resized */
static void horizon(const char *kit, int part, const char *red)
{
    char why[200] = "", path[1024];
    KitArt art;
    if (!kit_art_scan(kit, 1, part, &art, why, sizeof why)) { CHECK(0, "scan: %s", why); return; }
    const char *name = NULL;
    for (int i = 0; i < art.count; ++i)
        if (strstr(art.item[i].name, "horz") != NULL) name = art.item[i].name;
    CHECK(name != NULL && kit_art_path(kit, 1, part, name, path, sizeof path), "the bank has a horizon");
    if (name != NULL) {
        size_t n = 0, was_n = 0;
        uint8_t *data = read_all(path, &was_n);
        uint32_t w = 0, h = 0;
        CHECK(data != NULL && png_size(data, was_n, &w, &h) == PNG_OK, "%s", path);
        why[0] = '\0';
        CHECK(!kit_art_set(kit, 1, part, name, NULL, 64, 64, why, sizeof why) && strstr(why, "horizon") != NULL, "a resized horizon is refused: %s", why);
        uint8_t *after = read_all(path, &n);
        CHECK(after != NULL && n == was_n && memcmp(after, data, n) == 0, "and nothing written");
        free(after);
        CHECK(kit_art_set(kit, 1, part, name, red, 0, 0, why, sizeof why), "replace the horizon: %s", why);
        CHECK(picture_is(path, w, h), "at its own size");
        CHECK(kit_art_revert(kit, 1, part, name, why, sizeof why) && same_file(path, data, was_n), "revert: %s", why);
        free(data);
    }
    kit_art_free(&art);
}

static int paint_psd(const char *path)
{
    static const uint8_t PAINT[16] = { 255, 255, 255, 255 };
    FxLayer l[1] = { { "mask", NULL, 0, 0, 0, 4, 1, PAINT, 0, 1, 0 } };
    FxBuf psd = fx_psd(4, 1, l, 1, 8, 3, 1);
    FILE *f = fopen(path, "wb");
    const int ok = f != NULL && fwrite(psd.p, 1, psd.n, f) == psd.n;
    if (f != NULL) fclose(f);
    free(psd.p);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--paint-psd") == 0) return paint_psd(argv[2]);
    if (argc == 4 && strcmp(argv[1], "--size") == 0) return fam_size(argv[2], argv[3]);
    if (argc == 3 && strcmp(argv[1], "--oversize") == 0) return oversize(argv[2]);
    if (argc != 3) return fprintf(stderr, "usage: test_editor_kit_art KIT RED.png\n"), 2;
    const char *kit = argv[1];
    char why[200] = "", path[1024], other[1024];

    CHECK(kit_art_stages(kit) == 2, "stages %d", kit_art_stages(kit));
    int parts[KIT_ART_BANKS];
    const int banks = kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    CHECK(banks == 3, "Day English, Day German, Dusk: %d", banks);
    CHECK(strcmp(kit_art_bank_name(parts[0]), "Day (English)") == 0 && strcmp(kit_art_bank_name(parts[2]), "Dawn and dusk") == 0, "names \"%s\" \"%s\"",
          kit_art_bank_name(parts[0]), kit_art_bank_name(parts[2]));
    CHECK(kit_art_bank_name(0)[0] == '\0', "the road is no bank");
    CHECK(kit_art_banks(kit, 3, parts, KIT_ART_BANKS) == 0, "no third stage");

    kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    KitArt art;
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "scan: %s", why);
    CHECK(art.count > 10 && art.changed == 0, "a new kit: %d pictures, %d changed", art.count, art.changed);
    for (int i = 1; i < art.count; ++i) CHECK(strcmp(art.item[i - 1].name, art.item[i].name) < 0, "by name: %s before %s", art.item[i - 1].name, art.item[i].name);
    if (art.count < 2) return 1;
    char name[KIT_ART_NAME];
    snprintf(name, sizeof name, "%s", art.item[1].name);
    CHECK(kit_art_path(kit, 1, parts[0], name, path, sizeof path), "path of %s", name);
    CHECK(!kit_art_path(kit, 1, parts[0], "../../light.txt", other, sizeof other), "a name may not leave the bank");
    const long made = size_of(path);
    CHECK(made > 0, "the picture is a file: %s", path);
    kit_art_free(&art);

    FILE *f = fopen(path, "ab");
    CHECK(f != NULL, "open %s", path);
    if (f != NULL) fputs("painted", f), fclose(f);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "scan: %s", why);
    CHECK(art.changed == 1 && art.count > 1 && art.item[1].changed && !art.item[0].changed, "the painted one alone: %d", art.changed);
    kit_art_free(&art);

    CHECK(remove(path) == 0, "remove");
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.changed == 1, "a deleted picture is listed and changed: %d %s", art.changed, why);
    kit_art_free(&art);

    CHECK(kit_art_revert(kit, 1, parts[0], name, why, sizeof why), "revert: %s", why);
    CHECK(size_of(path) == made, "the picture is the kit's again: %ld, was %ld", size_of(path), made);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.changed == 0, "nothing changed: %d %s", art.changed, why);
    kit_art_free(&art);

    sizes(kit, parts[0], name, argv[2]);
    horizon(kit, parts[0], argv[2]);

    why[0] = '\0';
    CHECK(!kit_art_revert(kit, 1, parts[0], "no/such.png", why, sizeof why) && why[0] != '\0', "a picture the base has not is refused");
    CHECK(!kit_art_scan(kit, 3, parts[0], &art, why, sizeof why) && art.count == 0, "no stage 3");

    if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
    puts("ok");
    return 0;
}

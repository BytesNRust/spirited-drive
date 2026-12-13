/* The pictures of a track kit (editor/kit_art.h): the banks of a stage, which pictures differ from the kit's base, and putting one back.
 * usage: test_editor_kit_art KIT   (a kit as tnfs-studio track kit made it: tests/editor_kit_art.sh)
 *        test_editor_kit_art --paint-psd FILE   (writes a mask PSD with one painted texel, for the script) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    if (argc != 2) return fprintf(stderr, "usage: test_editor_kit_art KIT\n"), 2;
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

    why[0] = '\0';
    CHECK(!kit_art_revert(kit, 1, parts[0], "no/such.png", why, sizeof why) && why[0] != '\0', "a picture the base has not is refused");
    CHECK(!kit_art_scan(kit, 3, parts[0], &art, why, sizeof why) && art.count == 0, "no stage 3");

    if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
    puts("ok");
    return 0;
}

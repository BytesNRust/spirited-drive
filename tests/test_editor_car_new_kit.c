/* New car (editor/car_new_kit.c): the stem of a new car, the refusals (each leaves nothing behind), and, with the game's files, a kit made from a template.
 * argv[1] is the game's files (original/), argv[2] the port's data/ (car_masks/, dash_masks/); without the CFM of the Viper the made-kit block is skipped. */
#include "car_new_kit.h"
#include "card_central.h"
#include "formats/car_kit_paths.h"
#include "formats/car_mask_codec.h"
#include "formats/png.h"
#include "studio/car_kit.h"
#include "studio/fsio.h"
#include "test.h"
#include "tweak.h"

#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[400];

static int rm_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

static void path_in(char *out, size_t cap, const char *rel)
{
    snprintf(out, cap, "%s/%s", root, rel);
}

static int exists(const char *rel)
{
    char p[800];
    struct stat st;
    path_in(p, sizeof p, rel);
    return lstat(p, &st) == 0;
}

static int file_has_line(const char *rel, const char *line)
{
    char p[800], got[200];
    path_in(p, sizeof p, rel);
    FILE *f = fopen(p, "r");
    int found = 0;
    while (f != NULL && !found && fgets(got, sizeof got, f) != NULL) {
        got[strcspn(got, "\r\n")] = '\0';
        found = strcmp(got, line) == 0;
    }
    if (f != NULL) fclose(f);
    return found;
}

static int file_has_text(const char *rel, const char *text)
{
    char p[800], got[600];
    path_in(p, sizeof p, rel);
    FILE *f = fopen(p, "r");
    int found = 0;
    while (f != NULL && !found && fgets(got, sizeof got, f) != NULL) found = strstr(got, text) != NULL;
    if (f != NULL) fclose(f);
    return found;
}

static void put_card(const char *folder, const char *stem)
{
    char dir[800], file[900];
    path_in(dir, sizeof dir, folder);
    mkdir(dir, 0755);
    snprintf(file, sizeof file, "%s/mod.ini", dir);
    FILE *f = fopen(file, "w");
    if (f == NULL) return;
    fprintf(f, "id=%s\nname=x\nversion=1\ntype=car\nstem=%s\n", folder, stem);
    fclose(f);
}

static void stems(void)
{
    char cars[800], stem[16];
    path_in(cars, sizeof cars, "cars");
    mkdir(cars, 0755);
    CHECK(car_new_stem(cars, "my-car", stem, sizeof stem) && strcmp(stem, "MYCAR") == 0);
    CHECK(car_new_stem(cars, "a-very-long-car-name", stem, sizeof stem) && strcmp(stem, "AVERYLON") == 0);
    CHECK(car_new_stem(cars, "dviper", stem, sizeof stem) && strcmp(stem, "XDVIPER") == 0);   // DVIPER is the game's: an X in front
    put_card("cars/mycar", "MYCAR");
    CHECK(car_new_stem(cars, "my-car", stem, sizeof stem) && strcmp(stem, "MYCAR01") == 0);   // taken by another kit: two digits
    put_card("cars/mycar2", "MYCAR01");
    CHECK(car_new_stem(cars, "my-car", stem, sizeof stem) && strcmp(stem, "MYCAR02") == 0);
    CHECK(car_new_stem(cars, "---", stem, sizeof stem) && strcmp(stem, "X") == 0);
}

static void refusals(const char *cd, const char *port)
{
    char cars[800], kit[900], why[300];
    path_in(cars, sizeof cars, "cars");
    CHECK(!car_new_kit(cd, port, cars, "wagon", "", "new-one", kit, sizeof kit, why, sizeof why) && strstr(why, "eight cars") != NULL);
    CHECK(!car_new_kit(cd, port, cars, "viper", "", "Bad_Id", kit, sizeof kit, why, sizeof why) && strstr(why, "a-z") != NULL);
    CHECK(!car_new_kit("", port, cars, "viper", "", "new-one", kit, sizeof kit, why, sizeof why) && strstr(why, "game's files") != NULL);
    CHECK(!car_new_kit("/no/such/folder", port, cars, "viper", "", "new-one", kit, sizeof kit, why, sizeof why) && strstr(why, "game's files") != NULL);
    CHECK(!car_new_kit(cd, port, cars, "viper", "", "mycar", kit, sizeof kit, why, sizeof why) && strstr(why, "already") != NULL);   // cars/mycar is there
    CHECK(!exists("cars/new-one") && !exists("cars/new-one.piece") && !exists("cars/new-one.making"));
}

/* a zip extracted over an older Studio leaves the old empty_car/model/ beside the new folders: the new car must not get it (the build would refuse it) */
static void empty_over_an_older_install(void)
{
    char port[800], cars[800], kit[900], why[300] = "";
    path_in(port, sizeof port, "older");
    path_in(cars, sizeof cars, "cars");
    static const char *const dirs[] = { "older", "older/empty_car", "older/empty_car/art-source", "older/empty_car/model", "older/empty_car/model/near",
                                        "older/empty_car/model/near/bank" };
    for (size_t i = 0; i < sizeof dirs / sizeof *dirs; ++i) {
        char p[800];
        path_in(p, sizeof p, dirs[i]);
        mkdir(p, 0755);
    }
    put_card("older/empty_car", "EMPTY");
    static const char *const files[] = { "older/empty_car/art-source/kept.txt", "older/empty_car/model/near/bank/0001_frnt.png" };
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i) {
        char p[800];
        path_in(p, sizeof p, files[i]);
        FILE *f = fopen(p, "wb");
        CHECK(f != NULL && fputc('x', f) == 'x' && fclose(f) == 0);
    }
    CHECK(car_new_kit("", port, cars, CAR_NEW_EMPTY, "", "from-older", kit, sizeof kit, why, sizeof why));
    CHECK(exists("cars/from-older/art-source/kept.txt"));
    CHECK(!exists("cars/from-older/model"));
}

static void made(const char *cd, const char *port)
{
    char dir[800], cars[800], kit[900], why[300], probe[900];
    snprintf(probe, sizeof probe, "%s/SIMDATA/CARFAMS/DVIPER.CFM", cd);
    if (access(probe, R_OK) != 0) {
        printf("skip: no DVIPER.CFM in %s\n", cd);
        return;
    }
    path_in(cars, sizeof cars, "cars");
    path_in(dir, sizeof dir, "cars/test-car");
    CHECK(car_new_kit(cd, port, cars, "viper", "Test car", "test-car", kit, sizeof kit, why, sizeof why));
    if (why[0] != '\0') fprintf(stderr, "why: %s\n", why);
    CHECK(strcmp(kit, dir) == 0);
    CHECK(file_has_line("cars/test-car/mod.ini", "id=test-car"));
    CHECK(file_has_line("cars/test-car/mod.ini", "name=Test car"));
    CHECK(file_has_line("cars/test-car/mod.ini", "stem=TESTCAR"));
    CHECK(file_has_line("cars/test-car/mod.ini", "sound_from=viper"));
    CHECK(exists("cars/test-car/specs/specs.tsv") && exists("cars/test-car/specs/pdn.tsv"));   // the Viper's PBS and PDN as the kit lays them out
    CHECK(exists("cars/test-car/art-generated/model/near/bank"));
    CHECK(!exists("cars/test-car.piece") && !exists("cars/test-car.making"));
    CHECK(!car_new_kit(cd, port, cars, "viper", "", "test-car", kit, sizeof kit, why, sizeof why) && strstr(why, "already") != NULL);   // the same id twice
}

static void put_text(const char *rel, const char *text)
{
    char p[800];
    path_in(p, sizeof p, rel);
    for (char *c = p + strlen(root) + 1; *c != '\0'; ++c)
        if (*c == '/') *c = '\0', mkdir(p, 0755), *c = '/';
    FILE *f = fopen(p, "wb");
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
}

static int kit_holds(const char *kit_dir, const char *name, const char *line)
{
    char rel[900];
    snprintf(rel, sizeof rel, "cars/clone-viper/%s/%s", kit_dir, name);
    return file_has_line(rel, line);
}

/* 1 when row `y` of the RGBA picture is one colour all across */
static int flat_row(const PngImage *img, uint32_t y)
{
    for (uint32_t x = 1; x < img->width; ++x)
        if (memcmp(img->pixels + 4 * (y * img->width + x), img->pixels + 4 * (y * img->width), 3) != 0) return 0;
    return 1;
}

/* A clone's Control Central card is the donor's, its painted name under a dark band (the game draws the new car's name there) */
static void card_picture(const char *kit_rel)
{
    char p[800], rel[900];
    snprintf(rel, sizeof rel, "%s/%s", kit_rel, car_kit_path(CAR_KIT_CARD));
    path_in(p, sizeof p, rel);
    static uint8_t data[1 << 20];
    FILE *f = fopen(p, "rb");
    const size_t size = f != NULL ? fread(data, 1, sizeof data, f) : 0;
    if (f != NULL) fclose(f);
    PngImage img;
    memset(&img, 0, sizeof img);
    CHECK(card_central_is_cd_photo(data, size));
    CHECK(png_read(data, size, &img) == PNG_OK && !img.indexed && img.width == 309 && img.height == 166);
    if (img.pixels == NULL || img.indexed || img.width != 309 || img.height != 166) return;
    int band = 1;
    for (uint32_t y = 148; y < 166; ++y) band = band && flat_row(&img, y) && img.pixels[4 * 309 * y] < 40;
    CHECK(band);
    CHECK(!flat_row(&img, 80) && !flat_row(&img, 140));   // the photo, not a plain ground
    png_free(img.pixels);
}

/* every car a clone can start from has its card (the 911's is a column wider than the rest) */
static void every_card(const char *cd)
{
    static const char *const STEMS[] = { "TSUPRA", "LDIABL", "P911", "CZR1", "F512TR", "DVIPER", "ANSX", "MRX7" };
    char probe[900], why[200];
    snprintf(probe, sizeof probe, "%s/FRONTEND/ART/CONTROL/VIP1.QFS", cd);
    if (access(probe, R_OK) != 0) return;
    for (size_t i = 0; i < sizeof STEMS / sizeof *STEMS; ++i) {
        uint8_t *png = NULL;
        size_t len = 0;
        why[0] = '\0';
        const int ok = card_central_car_png(cd, STEMS[i], &png, &len, why, sizeof why);
        CHECK(ok);
        if (!ok) fprintf(stderr, "%s: %s\n", STEMS[i], why);
        free(png);
    }
}

/* A clone takes what Retouch changed on the donor (the tweak beside cars/): its colours, its masks and the PSDs they are made from */
static void retouched(const char *cd, const char *port)
{
    char cars[800], kit[900], why[300], probe[900], id[64], rel[300];
    snprintf(probe, sizeof probe, "%s/SIMDATA/CARFAMS/DVIPER.CFM", cd);
    if (access(probe, R_OK) != 0) return;
    path_in(cars, sizeof cars, "cars");
    CHECK(car_new_kit(cd, port, cars, "viper", "", "plain-viper", kit, sizeof kit, why, sizeof why));
    CHECK(file_has_text("cars/plain-viper/mod.ini", "paints="));   // no tweak: the colours the game lists for the Viper
    CHECK(!file_has_text("cars/plain-viper/mod.ini", "Mint:00ff88"));
    card_picture("cars/plain-viper");

    tweak_id("DVIPER", id, sizeof id);
    snprintf(rel, sizeof rel, "tweaks/%s/studio/paints.txt", id);
    put_text(rel, "Mint:00ff88\n");
    snprintf(rel, sizeof rel, "tweaks/%s/car_masks/DVIPER/retouched.png", id);
    put_text(rel, "car mask of the tweak\n");
    snprintf(rel, sizeof rel, "tweaks/%s/dash_masks/DVIPER/retouched.png", id);
    put_text(rel, "dash mask of the tweak\n");
    snprintf(rel, sizeof rel, "tweaks/%s/studio/psd/retouched.psd", id);
    put_text(rel, "psd of the tweak\n");
    snprintf(rel, sizeof rel, "tweaks/%s/studio/psd/dash.psd", id);
    put_text(rel, "dash psd of the tweak\n");

    CHECK(car_new_kit(cd, port, cars, "viper", "", "clone-viper", kit, sizeof kit, why, sizeof why));
    CHECK(file_has_line("cars/clone-viper/mod.ini", "paints=Mint:00ff88"));
    CHECK(file_has_text("cars/clone-viper/mod.ini", "# A new colour is a new entry of paints="));   // said above the line the clone's own colours replaced
    CHECK(kit_holds(car_kit_path(CAR_KIT_GEN_CAR_MASKS), "retouched.png", "car mask of the tweak"));
    CHECK(kit_holds(car_kit_path(CAR_KIT_GEN_DASH_MASKS), "retouched.png", "dash mask of the tweak"));
    CHECK(kit_holds(car_kit_path(CAR_KIT_SRC_MASKS), "dash.psd", "dash psd of the tweak"));
    CHECK(!kit_holds(car_kit_path(CAR_KIT_SRC_MASKS), "retouched.psd", "psd of the tweak"));   // a body mask's PSD: Build would undo it

    /* a mask the tweak made is in the PSD of its texture: Build keeps it */
    uint8_t all_glass[16 * 16], *png = NULL;
    size_t png_len = 0;
    memset(all_glass, CAR_MASK_SHINE, sizeof all_glass);
    CHECK(car_mask_write_grey(all_glass, 16, 16, &png, &png_len));
    snprintf(rel, sizeof rel, "tweaks/%s/car_masks/DVIPER/frnt_mask.png", id);
    char path[900];
    path_in(path, sizeof path, rel);
    ExchangeError err = { { 0 } };
    CHECK(fsio_write_file(path, png, png_len, 1, &err));
    png_free(png);
    CHECK(car_new_kit(cd, port, cars, "viper", "", "masked-viper", kit, sizeof kit, why, sizeof why));
    CHECK(car_kit_build_files(kit, &err));
    snprintf(path, sizeof path, "%s/%s/frnt_mask.png", kit, car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    size_t size = 0;
    uint8_t *built = fsio_read_file(path, &size, &err), classes[16 * 16] = { 0 };
    CHECK(built != NULL && car_mask_parse(built, size, 16, 16, classes) && memcmp(classes, all_glass, sizeof classes) == 0);
    free(built);
}

int main(int argc, char **argv)
{
    const char *cd = argc > 1 ? argv[1] : "", *port = argc > 2 ? argv[2] : "";
    snprintf(root, sizeof root, "%s/car_new_kit_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(root) == NULL) return perror("mkdtemp"), 1;
    stems();
    refusals(cd, port);
    empty_over_an_older_install();
    made(cd, port);
    every_card(cd);
    retouched(cd, port);
    nftw(root, rm_entry, 16, FTW_DEPTH | FTW_PHYS);
    return TEST_REPORT();
}

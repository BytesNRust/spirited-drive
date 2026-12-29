/* A car kit's texture PSD saved while the car is open (editor/app_kit_textures.c): the bank's PNG follows without a Build, a PSD that does not read
 * changes nothing and is named, and is not tried again until a PSD is saved. On a copy of the empty car (our own files, no game data). */
#include "app.h"
#include "app_car.h"
#include "app_kit_textures.h"
#include "app_wide_dash.h"
#include "car_new_kit.h"
#include "formats/psd_write.h"
#include "studio/car_kit.h"
#include "test.h"

#include <dirent.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

static char root[400], kit[900];

static int rm_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

/* the file of `dir` under the kit whose name ends with `suffix` */
static int find(const char *dir, const char *suffix, char *out, size_t cap)
{
    char path[1200];
    snprintf(path, sizeof path, "%s/%s", kit, dir);
    DIR *d = opendir(path);
    int found = 0;
    for (const struct dirent *e; !found && d != NULL && (e = readdir(d)) != NULL;) {
        const size_t n = strlen(e->d_name), s = strlen(suffix);
        if (n > s && strcmp(e->d_name + n - s, suffix) == 0) found = snprintf(out, cap, "%s/%s", path, e->d_name) > 0;
    }
    if (d != NULL) closedir(d);
    return found;
}

/* FNV-1a of a file's bytes; 0 when it cannot be read */
static unsigned long long hash(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    unsigned long long h = 1469598103934665603ULL;
    for (int c; (c = fgetc(f)) != EOF;) h = (h ^ (unsigned char)c) * 1099511628211ULL;
    fclose(f);
    return h;
}

static int save(const char *path, const uint8_t *data, size_t len, int seconds)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(data, 1, len, f) == len;
    if (fclose(f) != 0 || !ok) return 0;
    const time_t t = time(NULL) + seconds;
    const struct utimbuf times = { t, t };
    return utime(path, &times) == 0;
}

/* `psd` saved by a paint program: its size kept, one layer "texture" in one colour */
static int paint(const char *psd, int seconds)
{
    uint8_t head[26];
    FILE *f = fopen(psd, "rb");
    if (f == NULL) return 0;
    const int read = fread(head, 1, sizeof head, f) == sizeof head;
    fclose(f);
    if (!read) return 0;
    const int h = head[14] << 24 | head[15] << 16 | head[16] << 8 | head[17], w = head[18] << 24 | head[19] << 16 | head[20] << 8 | head[21];
    uint8_t *rgba = malloc((size_t)w * (size_t)h * 4);
    if (rgba == NULL) return 0;
    for (size_t i = 0; i < (size_t)w * (size_t)h; ++i) memcpy(rgba + 4 * i, (const uint8_t[4]){ 250, 10, 10, 255 }, 4);
    const PsdOutLayer layer = { "texture", rgba, 1, 255, 0 };
    size_t len = 0;
    uint8_t *out = psd_write(&layer, 1, w, h, &len);
    const int ok = out != NULL && save(psd, out, len, seconds);
    free(out), free(rgba);
    return ok;
}

/* the frames of the program, one look a second of its clock, until no conversion runs */
static void frames(App *a, double *now)
{
    *now += 10.0;
    int busy = app_kit_textures_poll(a, *now);
    for (int i = 0; busy && i < 3000; ++i) {
        nanosleep(&(struct timespec){ 0, 10 * 1000 * 1000 }, NULL);
        busy = app_kit_textures_poll(a, *now);
    }
    CHECK(!busy);
}

/* one writer of art-generated at a time: what else writes there waits for the conversion in hand first */
/* the mask view stays open while the textures are made again (a PSD saved in another program, or found newer than the banks when the kit opens) */
static void mask_view_stays(App *a, const char *psd, double *now)
{
    int has = -1;
    for (int i = 0; i < a->mask.tex_count && has < 0; ++i)
        if (a->mask.has_mask[i]) has = i;
    CHECK(app_mask_open(a, has));
    const int shown = a->mask.sel;
    const time_t later = time(NULL) + 5;
    const struct utimbuf times = { later, later };
    CHECK(utime(psd, &times) == 0);
    frames(a, now);
    CHECK(strcmp(a->status, "A PSD changed: the car's textures were made again") == 0);
    CHECK(shown >= 0 && a->mask.sel == shown);
    app_mask_close(a);
}

static void writers_wait(App *a, const char *psd, double *now)
{
    static const char *const WHAT[] = { "Undo import", "Wide dash picture", "Wide dash Remove", "Convert PSD" };
    for (int k = 0; k < 4; ++k) {
        CHECK(paint(psd, 20 + 5 * k));
        *now += 10.0;
        CHECK(app_kit_textures_poll(a, *now) && app_kit_textures_writing());
        if (k == 0) app_model_import_undo(a);
        if (k == 1) app_wide_dash_apply(a, "/no/such/picture.png");
        if (k == 2) app_wide_dash_remove(a);
        if (k == 3) app_psd_start(a);
        if (app_kit_textures_writing()) fprintf(stderr, "%s did not wait\n", WHAT[k]);
        CHECK(!app_kit_textures_writing());
        for (int i = 0; (app_car_building(a) || psd_job_busy(&a->psd)) && i < 3000; ++i) {
            app_car_build_poll(a), app_psd_poll(a);
            nanosleep(&(struct timespec){ 0, 10 * 1000 * 1000 }, NULL);
        }
        frames(a, now);
    }
}

/* a skin (BYTES-683): made with the car's PSDs, its PNGs made again when one of them is saved, its mask its own */
static void skin_follows_its_psd(App *a, double *now)
{
    ExchangeError err = { { 0 } };
    CHECK(car_kit_skin_new(a->car.root, "night", &err));
    char psd[1300], png[1300], car_png[1300], mask[1300], car_mask[1300];
    CHECK(find("art-source/skins/night/near", "_frnt.psd", psd, sizeof psd));
    CHECK(find("art-generated/skins/night", "rnt.png", png, sizeof png));
    CHECK(find("art-generated/model/near/bank", "_frnt.png", car_png, sizeof car_png));
    CHECK(find("art-generated/car_masks", "rnt_mask.png", car_mask, sizeof car_mask));
    CHECK(find("art-generated/skins/night", "rnt_mask.png", mask, sizeof mask));
    CHECK(hash(mask) == hash(car_mask));
    frames(a, now);
    const unsigned long long was = hash(png), car_was = hash(car_png), car_mask_was = hash(car_mask);

    a->status[0] = '\0';
    CHECK(paint(psd, 60));   /* one layer "texture": no mask on this texture any more */
    frames(a, now);
    CHECK(hash(png) != 0 && hash(png) != was);
    CHECK(strstr(a->status, "PSD") != NULL);
    CHECK(hash(mask) != car_mask_was);
    CHECK(find("art-generated/skins/night", "_mask.png", mask, sizeof mask));   /* with none at all the game would use the car's */
    CHECK(hash(car_png) == car_was && hash(car_mask) == car_mask_was);
}

int main(void)
{
    snprintf(root, sizeof root, "%s/kit_textures_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(root) == NULL) return perror("mkdtemp"), 1;
    char cars[500], why[300] = "";
    snprintf(cars, sizeof cars, "%s/cars", root);
    mkdir(cars, 0755);
    CHECK(car_new_kit("", TNFS_SOURCE_DIR "/editor/art", cars, CAR_NEW_EMPTY, "", "painted", kit, sizeof kit, why, sizeof why));
    App *a = calloc(1, sizeof *a);
    if (a == NULL) return 1;
    app_begin(a, "./tnfs", "", NULL);
    CHECK(app_open_car(a, kit));
    for (int i = 0; app_car_building(a) && i < 3000; ++i) {   /* a kit opened for the first time is built */
        app_car_build_poll(a);
        nanosleep(&(struct timespec){ 0, 10 * 1000 * 1000 }, NULL);
    }
    CHECK(!app_car_building(a));

    char psd[1300], png[1300];
    CHECK(find("art-source/textures/near", "_frnt.psd", psd, sizeof psd));
    CHECK(find("art-generated/model/near/bank", "_frnt.png", png, sizeof png));
    /* the Masks window's state of a texture painted in its PSD: not "PNG only" */
    int listed = 0;
    for (int i = 0; i < a->mask.tex_count; ++i) {
        if (strcmp(a->mask.tex[i].file, "frnt_mask.png") != 0 || !a->mask.has_mask[i]) continue;
        listed = 1;
        CHECK(strcmp(app_mask_state(a, i), "in sync") == 0);
    }
    CHECK(listed);
    static uint8_t made[1 << 20];   /* the PSD as the kit was made, with its mask */
    FILE *first = fopen(psd, "rb");
    const size_t made_len = first != NULL ? fread(made, 1, sizeof made, first) : 0;
    if (first != NULL) fclose(first);
    CHECK(made_len > 26 && made_len < sizeof made);
    double now = 0;
    frames(a, &now);
    const unsigned long long was = hash(png);

    CHECK(paint(psd, 5));
    frames(a, &now);
    const unsigned long long painted = hash(png);
    CHECK(painted != 0 && painted != was);
    CHECK(strstr(a->status, "PSD") != NULL);

    static uint8_t good[1 << 20];
    FILE *f = fopen(psd, "rb");
    const size_t good_len = f != NULL ? fread(good, 1, sizeof good, f) : 0;
    if (f != NULL) fclose(f);
    CHECK(good_len > 26 && good_len < sizeof good);
    CHECK(save(psd, (const uint8_t *)"not a psd", 9, 10));
    frames(a, &now);
    CHECK(hash(png) == painted);
    CHECK(strstr(a->status, "_frnt.psd") != NULL);
    a->status[0] = '\0';
    frames(a, &now);
    CHECK(a->status[0] == '\0');   /* not tried again */

    CHECK(save(psd, good, good_len, 15));
    frames(a, &now);
    mask_view_stays(a, psd, &now);
    writers_wait(a, psd, &now);
    CHECK(save(psd, made, made_len, 45));   /* the car's mask back */
    frames(a, &now);
    skin_follows_its_psd(a, &now);

    app_kit_textures_stop(a);
    app_free(a);
    free(a);
    nftw(root, rm_entry, 16, FTW_DEPTH | FTW_PHYS);
    return TEST_REPORT();
}

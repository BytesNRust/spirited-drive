/* The format 2 zip of a kit car (editor/format2.h): none of the CD's bytes in it, and the installer makes the same files again from the CD. The CD here is
 * a folder of the test's own bytes. */
#include "format2.h"
#include "formats/car_piece.h"
#include "formats/mod_expand.h"
#include "formats/zip.h"
#include "test.h"

#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CARD "id=my\nname=My car\nversion=1\nstem=MYCAR\n"
#define CFM "CD-SHAPE the viper's shape, long enough that a patch of it is worth its header and its operations; CD-SHAPE ends here"
#define PDN "CD-NUMBERS the viper's numbers, long enough that a patch of them copies most of them from the CD; CD-NUMBERS end here"
#define PDN_MINE "CD-NUMBERS the viper's numbers, long enough that a patch of them copies most of them from the CD; CD-NUMBERS end here, mine"

static char root[512], cd[600], why[256];

static void write_under(const char *rel, const char *text)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    for (char *p = path + strlen(root) + 1; (p = strchr(p, '/')) != NULL; ++p) {
        *p = '\0';
        mkdir(path, 0777);
        *p = '/';
    }
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    fwrite(text, 1, strlen(text), f);
    fclose(f);
}

static void add(FileSet *set, const char *name, const char *text)
{
    CHECK(fileset_add(set, name, (const uint8_t *)text, strlen(text)));
}

static uint8_t *cd_read(void *ctx, const char *path, size_t *size)
{
    (void)ctx;
    char full[1024];
    snprintf(full, sizeof full, "%s/%s", cd, path);
    FILE *f = fopen(full, "rb");
    if (f == NULL) return NULL;
    uint8_t *data = malloc(4096);
    *size = data != NULL ? fread(data, 1, 4096, f) : 0;
    fclose(f);
    return data;
}

/* the entry `name` of the zip, NUL-ended and malloc'd; NULL when not there */
static char *entry(const uint8_t *zip, size_t size, const char *name)
{
    ZipArchive z;
    if (zip_open(zip, size, &z) != ZIP_OK) return NULL;
    char *text = NULL;
    for (size_t i = 0; i < z.count && text == NULL; i++) {
        uint8_t *data = NULL;
        size_t n = 0;
        if (strcmp(z.entries[i].name, name) != 0 || zip_extract(&z, i, &data, &n) != ZIP_OK) continue;
        text = calloc(n + 1, 1);
        if (text != NULL) memcpy(text, data, n);
        free(data);
    }
    zip_close(&z);
    return text;
}

static int is(const uint8_t *zip, size_t size, const char *name, const char *want)
{
    char *got = entry(zip, size, name);
    const int good = want == NULL ? got == NULL : got != NULL && strcmp(got, want) == 0;
    free(got);
    return good;
}

static int has_bytes(const uint8_t *zip, size_t size, const char *text)
{
    const size_t n = strlen(text);
    for (size_t i = 0; i + n <= size; i++)
        if (memcmp(zip + i, text, n) == 0) return 1;
    return 0;
}

static void build_set(FileSet *set)
{
    fileset_init(set);
    add(set, "mod.ini", CARD);
    add(set, "card.png", "my picture");
    add(set, "SIMDATA/CARFAMS/MYCAR.CFM", CFM);        /* as on the CD */
    add(set, "SIMDATA/CARFAMS/MYCAR.PDN", PDN_MINE);   /* changed */
}

static int table_of(const FileSet *set, ProvenanceTable *t)
{
    ProvenanceBase base[CAR_PIECE_FILES];
    provenance_car_bases("MYCAR", "DVIPER", base);
    return provenance_table(set, base, CAR_PIECE_FILES, cd, NULL, t, why, sizeof why);
}

static void test_no_cd_bytes_and_the_installer_makes_them_again(void)
{
    FileSet set;
    build_set(&set);
    ProvenanceTable t;
    CHECK(table_of(&set, &t));
    uint8_t *zip = NULL, *whole = NULL;
    size_t size = 0, whole_size = 0;
    CHECK(format2_zip(&set, &t, cd, "2", "a new shine", &zip, &size, why, sizeof why));
    if (zip != NULL) {
        CHECK(is(zip, size, "mod.ini", "id=my\nname=My car\nstem=MYCAR\nversion=2\nformat=2\nnotes=a new shine\n"));
        CHECK(is(zip, size, "card.png", "my picture"));
        CHECK(is(zip, size, "SIMDATA/CARFAMS/MYCAR.CFM", NULL) && is(zip, size, "SIMDATA/CARFAMS/MYCAR.PDN", NULL));
        CHECK(!has_bytes(zip, size, "CD-SHAPE") && !has_bytes(zip, size, "CD-NUMBERS"));
        char *list = entry(zip, size, "files.ini");
        CHECK(list != NULL && strstr(list, "SIMDATA/CARFAMS/MYCAR.CFM = cd SIMDATA/CARFAMS/DVIPER.CFM ") != NULL);
        CHECK(list != NULL && strstr(list, "SIMDATA/CARFAMS/MYCAR.PDN = patch patches/MYCAR.PDN.sdp SIMDATA/CARFAMS/DVIPER.PDN ") != NULL);
        free(list);
        CHECK(mod_expand(zip, size, cd_read, NULL, &whole, &whole_size, why, sizeof why));
        CHECK(whole != NULL);
        if (whole != NULL) {
            CHECK(is(whole, whole_size, "SIMDATA/CARFAMS/MYCAR.CFM", CFM) && is(whole, whole_size, "SIMDATA/CARFAMS/MYCAR.PDN", PDN_MINE));
            CHECK(is(whole, whole_size, "card.png", "my picture"));
        }
    }
    free(whole);
    free(zip);
    /* no version or notes given: the card's own stays */
    zip = NULL;
    CHECK(format2_zip(&set, &t, cd, NULL, "", &zip, &size, why, sizeof why));
    if (zip != NULL) CHECK(is(zip, size, "mod.ini", "id=my\nname=My car\nversion=1\nstem=MYCAR\nformat=2\n"));
    free(zip);
    provenance_free(&t);
    fileset_free(&set);
}

static void test_a_file_the_cd_lacks_makes_no_zip(void)
{
    FileSet set;
    build_set(&set);
    add(&set, "SIMDATA/CARSPECS/MYCAR.PBS", "its base is not on this CD");
    ProvenanceTable t;
    CHECK(table_of(&set, &t));
    uint8_t *zip = NULL;
    size_t size = 0;
    why[0] = '\0';
    CHECK(!format2_zip(&set, &t, cd, "2", NULL, &zip, &size, why, sizeof why));
    CHECK(zip == NULL && strstr(why, "SIMDATA/CARSPECS/DVIPER.PBS") != NULL);
    provenance_free(&t);
    fileset_free(&set);
}

/* Drive and Install take <id>.zip: the zip to share beside it is told apart */
static void test_the_zip_to_share_is_told_apart(void)
{
    write_under("build/my-car.zip", "x");
    write_under("build/my-car-1.0.zip", "x");
    write_under("build/other-2.zip", "x");
    char dir[600];
    snprintf(dir, sizeof dir, "%s/build", root);
    CHECK(format2_is_shared(dir, "my-car-1.0.zip"));
    CHECK(!format2_is_shared(dir, "my-car.zip"));
    CHECK(!format2_is_shared(dir, "other-2.zip"));   /* no other.zip: this is the project's own, its id ends in -2 */
}

static int drop(const char *path, const struct stat *st, int flag, struct FTW *f)
{
    (void)st, (void)flag, (void)f;
    return remove(path);
}

int main(void)
{
    char scratch[] = "/tmp/tnfs-format2-XXXXXX";
    CHECK(mkdtemp(scratch) != NULL);
    snprintf(root, sizeof root, "%s", scratch);
    snprintf(cd, sizeof cd, "%s/cd", root);
    mkdir(cd, 0777);
    write_under("cd/SIMDATA/CARFAMS/DVIPER.CFM", CFM);
    write_under("cd/SIMDATA/CARFAMS/DVIPER.PDN", PDN);
    test_no_cd_bytes_and_the_installer_makes_them_again();
    test_a_file_the_cd_lacks_makes_no_zip();
    test_the_zip_to_share_is_told_apart();
    nftw(root, drop, 8, FTW_DEPTH | FTW_PHYS);
    return TEST_REPORT();
}

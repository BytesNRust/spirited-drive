/* The format 2 zip of a kit car or a track kit (editor/format2.h): none of the CD's bytes in it, and the installer makes the same files again from the CD. The CD here is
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

enum { FAM_SIZE = 200000 };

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
    uint8_t *data = malloc(2 * FAM_SIZE);
    *size = data != NULL ? fread(data, 1, 2 * FAM_SIZE, f) : 0;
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

/* a track kit's build: two stages of CL under the stem MYROAD, the light file the player's own */
static const char *const TRACK_FILES[] = { "SIMDATA/MISC/%s.TRI", "SIMDATA/MISC/%sINFO", "SIMDATA/ETRACKFM/%s_001.FAM", "SIMDATA/GTRACKFM/%s_001.FAM",
                                           "SIMDATA/NTRACKFM/%s_T01.FAM" };
enum { TRACK_FILE_COUNT = sizeof TRACK_FILES / sizeof TRACK_FILES[0], STAGES = 2 };

static void track_path(char *out, size_t cap, int file, const char *stem, int stage)
{
    char base[32];
    snprintf(base, sizeof base, "%s%d", stem, stage);
    snprintf(out, cap, TRACK_FILES[file], base);
}

/* bytes no patch shortens by chance: the CD's file `file` of stage `stage`; `edited` changes a few of them */
static void track_bytes(uint8_t *out, int file, int stage, int edited)
{
    uint32_t x = (uint32_t)(file * 8 + stage) * 2654435761u + 1;
    for (size_t i = 0; i < FAM_SIZE; ++i) x ^= x << 13, x ^= x >> 17, x ^= x << 5, out[i] = (uint8_t)x;
    if (edited) memset(out + FAM_SIZE / 2, 0x5a, 64);
}

static void write_bytes(const char *rel, const uint8_t *data, size_t size)
{
    write_under(rel, "");
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    CHECK(fwrite(data, 1, size, f) == size);
    fclose(f);
}

/* the entry `name`'s bytes, malloc'd; NULL when not there */
static uint8_t *entry_bytes(const uint8_t *zip, size_t size, const char *name, size_t *n)
{
    ZipArchive z;
    uint8_t *data = NULL;
    *n = 0;
    if (zip_open(zip, size, &z) != ZIP_OK) return NULL;
    for (size_t i = 0; i < z.count && data == NULL; i++)
        if (strcmp(z.entries[i].name, name) == 0 && zip_extract(&z, i, &data, n) != ZIP_OK) data = NULL;
    zip_close(&z);
    return data;
}

static void track_set(FileSet *set, int edited_stage)
{
    uint8_t *bytes = malloc(FAM_SIZE);
    fileset_init(set);
    add(set, "mod.ini", "id=my-road\nname=My Road\nversion=0.1\ntype=track\nstem=MYROAD\n");
    add(set, "track_light/MYROAD1.txt", "my light");
    for (int stage = 1; stage <= STAGES; ++stage)
        for (int file = 0; file < TRACK_FILE_COUNT; ++file) {
            char path[64];
            track_path(path, sizeof path, file, "MYROAD", stage);
            /* both day banks of one stage: their patches share a name but for the folder */
            track_bytes(bytes, file, stage, stage == edited_stage && (file == 2 || file == 3));
            CHECK(fileset_add(set, path, bytes, FAM_SIZE));
        }
    free(bytes);
}

/* the zip of `set`, checked: nothing of the CD in it, and the installer makes every file again; `*patches` the number of patches it has */
static void track_zip_checked(const FileSet *set, int *patches)
{
    ProvenanceBase base[PROVENANCE_TRACK_BASES_MAX];
    const int bases = provenance_track_bases("MYROAD", "CL", STAGES, base);
    ProvenanceTable t;
    CHECK(provenance_table(set, base, bases, cd, NULL, &t, why, sizeof why));
    uint8_t *zip = NULL, *whole = NULL;
    size_t size = 0, whole_size = 0;
    *patches = 0;
    why[0] = '\0';
    CHECK(format2_zip(set, &t, cd, "1.0", NULL, &zip, &size, why, sizeof why));
    if (zip != NULL) {
        CHECK(is(zip, size, "track_light/MYROAD1.txt", "my light"));
        ZipArchive z;
        CHECK(zip_open(zip, size, &z) == ZIP_OK);
        for (size_t i = 0; i < z.count; i++) {
            CHECK(strncmp(z.entries[i].name, "SIMDATA/", 8) != 0);
            if (strncmp(z.entries[i].name, "patches/", 8) == 0) {
                ++*patches;
                size_t n = 0;
                uint8_t *patch = entry_bytes(zip, size, z.entries[i].name, &n);
                CHECK(patch != NULL && n < FAM_SIZE / 100);
                free(patch);
            }
        }
        zip_close(&z);
        CHECK(mod_expand(zip, size, cd_read, NULL, &whole, &whole_size, why, sizeof why));
        CHECK(whole != NULL);
    }
    for (size_t i = 0; whole != NULL && i < set->count; ++i) {
        const SetFile *f = &set->file[i];
        if (strcmp(f->name, "mod.ini") == 0) continue;
        size_t n = 0;
        uint8_t *got = entry_bytes(whole, whole_size, f->name, &n);
        CHECK(got != NULL && n == f->size && memcmp(got, f->data, n) == 0);
        free(got);
    }
    free(whole);
    free(zip);
    provenance_free(&t);
}

static void test_a_track_kit_zip_has_no_cd_file_and_patches_only_what_changed(void)
{
    uint8_t *bytes = malloc(FAM_SIZE);
    for (int stage = 1; stage <= STAGES; ++stage)
        for (int file = 0; file < TRACK_FILE_COUNT; ++file) {
            char path[64] = "cd/";
            track_path(path + 3, sizeof path - 3, file, "CL", stage);
            track_bytes(bytes, file, stage, 0);
            write_bytes(path, bytes, FAM_SIZE);
        }
    free(bytes);
    FileSet set;
    int patches = 0;
    track_set(&set, 0);
    track_zip_checked(&set, &patches);
    CHECK(patches == 0);
    fileset_free(&set);
    track_set(&set, 2);
    track_zip_checked(&set, &patches);
    CHECK(patches == 2);
    fileset_free(&set);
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
    test_a_track_kit_zip_has_no_cd_file_and_patches_only_what_changed();
    nftw(root, drop, 8, FTW_DEPTH | FTW_PHYS);
    return TEST_REPORT();
}

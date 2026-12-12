/* Provenance (editor/provenance.h): each file of a mod's build against the CD file it starts from. The CD here is a folder of the test's own bytes. */
#include "provenance.h"
#include "formats/car_piece.h"
#include "test.h"

#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

static char root[512];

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

static int drop(const char *path, const struct stat *st, int flag, struct FTW *f)
{
    (void)st, (void)flag, (void)f;
    return remove(path);
}

int main(void)
{
    char scratch[] = "/tmp/tnfs-provenance-XXXXXX";
    CHECK(mkdtemp(scratch) != NULL);
    snprintf(root, sizeof root, "%s", scratch);
    char cd[600], cache[600], why[200];
    snprintf(cd, sizeof cd, "%s/cd", root);
    snprintf(cache, sizeof cache, "%s/cd_hashes.ini", root);
    mkdir(cd, 0777);
    write_under("cd/SIMDATA/CARFAMS/DVIPER.CFM", "the viper's shape");
    write_under("cd/SIMDATA/CARFAMS/DVIPER.PDN", "the viper's numbers");
    /* no SIMDATA/CARSPECS/DVIPER.PBS: a CD that lacks a base */

    ProvenanceBase base[CAR_PIECE_FILES];
    CHECK_EQ_INT(provenance_car_bases("MYCAR", "DVIPER", base), CAR_PIECE_FILES);
    CHECK(strcmp(base[0].path, "SIMDATA/CARFAMS/MYCAR.CFM") == 0 && strcmp(base[0].cd_path, "SIMDATA/CARFAMS/DVIPER.CFM") == 0);

    FileSet set;
    fileset_init(&set);
    add(&set, "card.png", "my picture");
    add(&set, "SIMDATA/CARFAMS/MYCAR.CFM", "the viper's shape");      /* as on the CD */
    add(&set, "SIMDATA/CARFAMS/MYCAR.PDN", "my own numbers");         /* changed */
    add(&set, "SIMDATA/CARSPECS/MYCAR.PBS", "anything");              /* its base is not on this CD */

    ProvenanceTable t;
    CHECK(provenance_table(&set, base, CAR_PIECE_FILES, cd, cache, &t, why, sizeof why));
    CHECK_EQ_INT((int)t.count, 4);
    if (t.count == 4) {
        CHECK(strcmp(t.row[0].path, "card.png") == 0 && t.row[0].kind == PROVENANCE_OWN && t.row[0].cd_path[0] == '\0' && t.row[0].size == 10);
        CHECK(t.row[1].kind == PROVENANCE_CD && strcmp(t.row[1].sha, t.row[1].cd_sha) == 0 && strlen(t.row[1].sha) == 64);
        CHECK(t.row[2].kind == PROVENANCE_PATCHED && strcmp(t.row[2].sha, t.row[2].cd_sha) != 0 && strcmp(t.row[2].cd_path, "SIMDATA/CARFAMS/DVIPER.PDN") == 0);
        CHECK(t.row[3].kind == PROVENANCE_MISSING && t.row[3].cd_sha[0] == '\0');
        CHECK_EQ_INT(t.problems, 1);
    }
    provenance_free(&t);

    /* the CD's hash is kept: the same size and time, so the file is not read again */
    char shape[1024];
    snprintf(shape, sizeof shape, "%s/SIMDATA/CARFAMS/DVIPER.CFM", cd);
    struct stat before;
    CHECK(stat(shape, &before) == 0);
    write_under("cd/SIMDATA/CARFAMS/DVIPER.CFM", "THE VIPER'S SHAPE");
    struct utimbuf times = { before.st_atime, before.st_mtime };
    CHECK(utime(shape, &times) == 0);
    CHECK(provenance_table(&set, base, CAR_PIECE_FILES, cd, cache, &t, why, sizeof why));
    CHECK(t.count == 4 && t.row[1].kind == PROVENANCE_CD);
    provenance_free(&t);
    /* another time: read again */
    times.modtime += 10;
    CHECK(utime(shape, &times) == 0);
    CHECK(provenance_table(&set, base, CAR_PIECE_FILES, cd, cache, &t, why, sizeof why));
    CHECK(t.count == 4 && t.row[1].kind == PROVENANCE_PATCHED);
    provenance_free(&t);

    fileset_free(&set);
    nftw(root, drop, 8, FTW_DEPTH | FTW_PHYS);
    return TEST_REPORT();
}

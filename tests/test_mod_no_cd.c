// A mod's zip checked with no CD (formats/mod_expand.h, mod_check_no_cd): what the catalogue's intake runs. The CD's files are only names, sizes and hashes.
#include "formats/cd_files.h"
#include "formats/mod_expand.h"
#include "formats/patch.h"
#include "formats/sha256.h"
#include "game/sys/data_check.h"
#include "test.h"
#include "zip_build.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARD "id=twk\nname=Test\nversion=1\nformat=2\n"
#define BASE "the light of the CD's track, which the mod keeps and patches\n"
#define CHANGED "the light of the CD's track, which the mod keeps and patches\nwith one line more\n"

static uint8_t buf[1 << 16], patch_bytes[1 << 12], bad_bytes[1 << 12];
static size_t patch_size, bad_size;
static char why[256], base_hash[65], other_hash[65];
static CdFile table[2];

static void hex_of(const char *text, char out[65])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, text, strlen(text));
    sha256_hex(&s, out);
}

static ZbEntry bytes_entry(const char *name, const uint8_t *data, size_t size)
{
    ZbEntry e = zb_text(name, "");
    e.data = data, e.csize = (uint32_t)size;
    return e;
}

/* the check of the zip of `n` entries against the two-file table; *cd_files as the check leaves it */
static int check(const ZbEntry *e, int n, size_t *cd_files)
{
    const size_t size = zb_build(e, n, buf, sizeof buf);
    CHECK(size > 0);
    why[0] = '\0';
    ModInfo info;
    return mod_check_no_cd(buf, size, table, 2, &info, cd_files, why, sizeof why);
}

/* a mod of one files.ini `line`, an own file and the patch `p` must be refused saying `says` */
static int refused_with(const char *line, const uint8_t *p, size_t p_size, const char *says)
{
    const ZbEntry e[] = { zb_text("mod.ini", CARD), zb_text("files.ini", line), bytes_entry("patches/a.sdp", p, p_size), zb_text("track_light/OWN.txt", "own\n") };
    size_t cd_files = 0;
    const int ok = check(e, 4, &cd_files);
    const int good = !ok && strstr(why, says) != NULL;
    if (!good) fprintf(stderr, "  wanted a refusal saying \"%s\" for \"%s\", got ok=%d why=\"%s\"\n", says, line, ok, why);
    return good;
}

static const char *line_of(const char *format, const char *a, const char *b)
{
    static char line[600];
    snprintf(line, sizeof line, format, a, b);
    return line;
}

static void test_a_good_format_2_mod(void)
{
    char list[600];
    snprintf(list, sizeof list, "track_light/TR1B.txt = patch patches/a.sdp SIMDATA/MISC/BASE %s\ntrack_light/TR2B.txt = cd simdata/misc/kept %s\n", base_hash, base_hash);
    const ZbEntry e[] = { zb_text("mod.ini", CARD), zb_text("files.ini", list), bytes_entry("patches/a.sdp", patch_bytes, patch_size),
                          zb_text("track_light/OWN.txt", "own\n") };
    size_t cd_files = 0;
    const size_t size = zb_build(e, 4, buf, sizeof buf);
    ModInfo info;
    CHECK(mod_check_no_cd(buf, size, table, 2, &info, &cd_files, why, sizeof why));
    CHECK(cd_files == 2 && strcmp(info.id, "twk") == 0 && info.format == 2);
}

static void test_a_format_1_mod(void)
{
    const ZbEntry good[] = { zb_text("mod.ini", "id=twk\nname=Test\nversion=1\n"), zb_text("readme.txt", "hi\n") };
    const ZbEntry bad[] = { zb_text("mod.ini", "id=twk\nname=Test\nversion=1\n"), zb_text("SIMDATA/MISC/AL1.TRI", "x") };
    size_t cd_files = 9;
    CHECK(check(good, 2, &cd_files));
    CHECK(cd_files == 0);
    CHECK(!check(bad, 2, &cd_files));
}

static void test_the_listed_files(void)
{
    CHECK(refused_with(line_of("track_light/A.txt = cd SIMDATA/MISC/NONE %s%s\n", base_hash, ""), patch_bytes, patch_size, "not a file of the CD"));
    CHECK(refused_with(line_of("track_light/A.txt = cd SIMDATA/MISC/KEPT %s%s\n", other_hash, ""), patch_bytes, patch_size, "not the one"));
    CHECK(refused_with(line_of("track_light/A.txt = patch patches/a.sdp SIMDATA/MISC/BASE %s%s\n", other_hash, ""), patch_bytes, patch_size, "not the one"));
    CHECK(refused_with(line_of("track_light/A.txt = patch patches/b.sdp SIMDATA/MISC/BASE %s%s\n", base_hash, ""), patch_bytes, patch_size, "no patches/b.sdp"));
    CHECK(refused_with("track_light/A.txt = cd\n", patch_bytes, patch_size, "files.ini"));
    CHECK(refused_with(line_of("../x = cd SIMDATA/MISC/KEPT %s%s\n", base_hash, ""), patch_bytes, patch_size, "files.ini"));
    CHECK(refused_with(line_of("track_light/A.txt = cd SIMDATA/MISC/KEPT %s\ntrack_light/a.TXT = cd SIMDATA/MISC/KEPT %s\n", base_hash, base_hash), patch_bytes,
                       patch_size, "twice"));
    CHECK(refused_with(line_of("track_light/OWN.txt = cd SIMDATA/MISC/KEPT %s%s\n", base_hash, ""), patch_bytes, patch_size, "twice"));
    CHECK(refused_with(line_of("evil.exe = cd SIMDATA/MISC/KEPT %s%s\n", base_hash, ""), patch_bytes, patch_size, "not a file the game reads"));
    CHECK(refused_with(line_of("SIMDATA/MISC/AL1.TRI = cd SIMDATA/MISC/KEPT %s%s\n", base_hash, ""), patch_bytes, patch_size, "changes the race"));
    /* a patch no line names would carry any bytes into the catalogue */
    CHECK(refused_with(line_of("track_light/A.txt = cd SIMDATA/MISC/KEPT %s%s\n", base_hash, ""), patch_bytes, patch_size, "patches/a.sdp"));
}

/* the patch with `n` bytes of `with` written at `at` */
static void damaged(size_t at, const void *with, size_t n)
{
    memcpy(bad_bytes, patch_bytes, patch_size);
    memcpy(bad_bytes + at, with, n);
    bad_size = patch_size;
}

static void test_the_patches(void)
{
    const char *line = line_of("track_light/A.txt = patch patches/a.sdp SIMDATA/MISC/BASE %s%s\n", base_hash, "");
    damaged(0, "SDP9", 4);
    CHECK(refused_with(line, bad_bytes, bad_size, "not one"));
    damaged(4, "\x01\x00\x00\x00", 4); /* base size */
    CHECK(refused_with(line, bad_bytes, bad_size, "not the file"));
    damaged(8, "\x00\x01\x02\x03", 4); /* base hash */
    CHECK(refused_with(line, bad_bytes, bad_size, "not the file"));
    damaged(40, "\x00\x00\x00\x05", 4); /* target size 80 MB */
    CHECK(refused_with(line, bad_bytes, bad_size, "too large"));
    CHECK(refused_with(line, patch_bytes, patch_size - 1, "damaged")); /* no END */
    CHECK(refused_with(line, patch_bytes, 20, "not one"));
    damaged(76, "\x01\xff\xff\x00\x00", 5); /* the first operation: a COPY from past the base */
    CHECK(refused_with(line, bad_bytes, bad_size, "damaged"));
    damaged(76, "\x02\xff\xff\x00\x00", 5); /* an ADD longer than the file */
    CHECK(refused_with(line, bad_bytes, bad_size, "damaged"));
}

static void test_the_own_files(void)
{
    char list[300];
    snprintf(list, sizeof list, "track_light/A.txt = cd SIMDATA/MISC/KEPT %s\n", base_hash);
    const ZbEntry e[] = { zb_text("mod.ini", CARD), zb_text("files.ini", list), zb_text("preview.png", "not a picture") };
    size_t cd_files = 0;
    CHECK(!check(e, 3, &cd_files));
    CHECK(strstr(why, "preview.png") != NULL);
}

/* the committed table: the CD's game files, no player's ones, and the same as the wizard's key files */
static void test_the_table(void)
{
    CHECK(CD_FILES_COUNT > 1000);
    for (int i = 0; i < CD_FILES_COUNT; i++) {
        const CdFile *f = &CD_FILES[i];
        CHECK(strncmp(f->path, "SIMDATA/", 8) == 0 || strncmp(f->path, "FRONTEND/", 9) == 0);
        CHECK(strchr(f->path, ' ') == NULL && strlen(f->sha256) == 64);
    }
    for (int i = 0; i < DATA_MANIFEST_COUNT; i++) {
        const DataFile *k = &DATA_MANIFEST[i];
        if (strncmp(k->path, "SIMDATA/", 8) != 0 && strncmp(k->path, "FRONTEND/", 9) != 0) continue;
        int found = 0;
        for (int j = 0; j < CD_FILES_COUNT && !found; j++)
            found = strcmp(CD_FILES[j].path, k->path) == 0 && (long)CD_FILES[j].size == k->size && strcmp(CD_FILES[j].sha256, k->sha256) == 0;
        CHECK(found);
    }
}

int main(void)
{
    hex_of(BASE, base_hash);
    hex_of(CHANGED, other_hash);
    table[0] = (CdFile){ "SIMDATA/MISC/BASE", (uint32_t)strlen(BASE), base_hash };
    table[1] = (CdFile){ "SIMDATA/MISC/KEPT", (uint32_t)strlen(BASE), base_hash };
    uint8_t *p = NULL;
    CHECK(patch_make((const uint8_t *)BASE, strlen(BASE), (const uint8_t *)CHANGED, strlen(CHANGED), &p, &patch_size, why, sizeof why));
    CHECK(patch_size <= sizeof patch_bytes);
    if (p != NULL) memcpy(patch_bytes, p, patch_size);
    free(p);
    test_a_good_format_2_mod();
    test_a_format_1_mod();
    test_the_listed_files();
    test_the_patches();
    test_the_own_files();
    test_the_table();
    return TEST_REPORT();
}

/* The first-run wizard's checks (sha256.h, data_check.h, data_copy.h): the digest, a folder against a manifest (also one level down, any case of name), the copy. */
#include "game/sys/data_check.h"
#include "game/sys/data_copy.h"
#include "game/sys/data_root.h"
#include "formats/sha256.h"
#include "iso_build.h"
#include "tests/test.h"
#include "tests/test_tmp.h"
#include "tests/rmtree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void hex_of(const char *text, char out[65])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, text, strlen(text));
    sha256_hex(&s, out);
}

static void test_digests(void)
{
    char hex[65];
    hex_of("", hex);
    CHECK(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0);
    hex_of("abc", hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
    hex_of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", hex);   /* two blocks, the padding spilling into the second */
    CHECK(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
    Sha256 s;
    sha256_init(&s);
    for (int i = 0; i < 1000000; i++) sha256_update(&s, "a", 1);   /* one byte at a time: the buffer's edges */
    sha256_hex(&s, hex);
    CHECK(strcmp(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0);
}

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
}

static int cancel(void *user, int64_t bytes)
{
    (void)user, (void)bytes;
    return 0;
}

static void test_check_and_copy(void)
{
    char base[256]; test_tmp_template(base, sizeof base, "tnfs_data_check_XXXXXX");
    CHECK(mkdtemp(base) != NULL);
    char path[600], sub[600];
    snprintf(sub, sizeof sub, "%s/NFS", base);
    mkdir(sub, 0755);
    snprintf(path, sizeof path, "%s/simdata", sub);   /* the CD's folder one level down, names in another case */
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/NFS/GAME.EXE", base);
    put(path, "abc");
    snprintf(path, sizeof path, "%s/NFS/simdata/Track.tri", base);
    put(path, "");
    static const DataFile files[2] = {
        { "game.exe", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" },
        { "SIMDATA/TRACK.TRI", 0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" },
    };
    DataCheck c;
    CHECK_EQ_INT(data_check_against(base, files, 2, &c), 1);   /* found one folder down, case ignored */
    CHECK_EQ_INT(c.matched, 2);
    CHECK_EQ_INT(c.first_different, 0);
    char under[700];
    snprintf(under, sizeof under, "%s/NFS", base);
    CHECK_EQ_INT(data_check_against(under, files, 2, &c), 1);   /* and given directly */
    static const DataFile wrong[2] = { { "game.exe", 3, "00" }, { "nothere.bin", 1, "00" } };
    CHECK_EQ_INT(data_check_against(base, wrong, 2, &c), 0);
    CHECK_EQ_INT(c.different, 1);
    CHECK_EQ_INT(c.first_different, 1);   /* the exe (the first file) is the one that differs: the window can say so */
    CHECK_EQ_INT(data_can_use_anyway(&c), 0);   /* and the game cannot start with it: no "Use anyway" */
    CHECK_EQ_INT(c.missing, 1);
    CHECK_EQ_INT(data_check_against("/no/such/dir", files, 2, &c), 0);
    CHECK_EQ_INT(c.missing, 2);
    CHECK_EQ_INT(data_check_against(NULL, files, 2, &c), 0);
    /* the copy: all of it, the progress told, never over what is there, a cancel leaves nothing */
    CHECK_EQ_INT((int)data_copy_size(under), 3);
    char dest[700], part[720];
    snprintf(dest, sizeof dest, "%s/copy", base);
    snprintf(part, sizeof part, "%s.part", dest);
    CHECK_EQ_INT(data_copy_tree(under, dest, NULL, NULL), 1);
    CHECK_EQ_INT(data_check_against(dest, files, 2, &c), 1);
    CHECK_EQ_INT(data_copy_tree(under, dest, NULL, NULL), 1);   /* it exists: replaced as a whole */
    CHECK_EQ_INT(data_check_against(dest, files, 2, &c), 1);
    char aside[720];
    snprintf(aside, sizeof aside, "%s.old", dest);
    CHECK(access(aside, F_OK) != 0);
    CHECK_EQ_INT(data_copy_tree(under, dest, cancel, NULL), 0);   /* a cancelled replacement leaves the old copy */
    CHECK_EQ_INT(data_check_against(dest, files, 2, &c), 1);
    char again[700];
    snprintf(again, sizeof again, "%s/again", base);
    CHECK_EQ_INT(data_copy_tree(under, again, (DataCopyProgress)NULL, NULL), 1);
    snprintf(dest, sizeof dest, "%s/cancelled", base);
    CHECK_EQ_INT(data_copy_tree(under, dest, cancel, NULL), 0);
    CHECK(access(dest, F_OK) != 0);
    snprintf(part, sizeof part, "%s.part", dest);
    CHECK(access(part, F_OK) != 0);
    CHECK_EQ_INT(test_rmtree(base), 0);   /* the scratch tree */
}

#ifndef _WIN32   /* no links to make on Windows without a privilege: the test is for the systems that have them */
/* the copy never follows a link to a folder (our source had original/original -> original, a loop), copies a link to a file as the file, copes with read-only
 * files (the CD's are r--------) and says what failed: the path and the reason, not a guess about the disk */
static void test_copy_links_and_read_only(void)
{
    char base[256]; test_tmp_template(base, sizeof base, "tnfs_data_copy_XXXXXX");
    CHECK(mkdtemp(base) != NULL);
    char src[600], path[1300], dest[600];
    snprintf(src, sizeof src, "%s/src", base);
    mkdir(src, 0755);
    snprintf(path, sizeof path, "%s/sub", src);
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/sub/A.BIN", src);
    put(path, "abc");
    chmod(path, 0400);   /* as on the CD */
    snprintf(path, sizeof path, "%s/loop", src);
    CHECK_EQ_INT(symlink(src, path), 0);   /* a folder that links to its own parent */
    snprintf(path, sizeof path, "%s/sub/up", src);
    CHECK_EQ_INT(symlink("..", path), 0);
    snprintf(path, sizeof path, "%s/alias.bin", src);
    CHECK_EQ_INT(symlink("sub/A.BIN", path), 0);   /* a link to a file */
    snprintf(path, sizeof path, "%s/dangling", src);
    CHECK_EQ_INT(symlink("/no/such/file", path), 0);
    CHECK_EQ_INT((int)data_copy_size(src), 6);   /* A.BIN and the alias; the links to folders are not entered */
    snprintf(dest, sizeof dest, "%s/dest", base);
    CHECK_EQ_INT(data_copy_tree(src, dest, NULL, NULL), 1);
    CHECK(strcmp(data_copy_error(), "") == 0);
    snprintf(path, sizeof path, "%s/sub/A.BIN", dest);
    CHECK(access(path, R_OK) == 0);
    snprintf(path, sizeof path, "%s/alias.bin", dest);
    struct stat st;
    CHECK(lstat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size == 3);   /* the file's contents, not a link */
    snprintf(path, sizeof path, "%s/loop", dest);
    CHECK(lstat(path, &st) != 0);   /* nothing made of the link to a folder */
    /* a failure: an unreadable file says which, and leaves nothing behind (a read-only .part from before is cleared) */
    snprintf(path, sizeof path, "%s/sub/A.BIN", src);
    chmod(path, 0000);
    snprintf(dest, sizeof dest, "%s/dest2", base);
    char part[700];
    snprintf(part, sizeof part, "%s.part", dest);
    mkdir(part, 0755);
    snprintf(path, sizeof path, "%s/stale", part);
    put(path, "x");
    chmod(path, 0400);
    chmod(part, 0500);
    if (geteuid() != 0) {   /* root reads anything */
        CHECK_EQ_INT(data_copy_tree(src, dest, NULL, NULL), 0);
        CHECK(strstr(data_copy_error(), "A.BIN") != NULL || strstr(data_copy_error(), "alias.bin") != NULL);   /* alias.bin links to it: whichever the directory lists first fails first (Linux orders by hash) */
        CHECK(strstr(data_copy_error(), "Permission denied") != NULL);
    }
    CHECK(access(dest, F_OK) != 0);
    CHECK(access(part, F_OK) != 0);
    snprintf(path, sizeof path, "%s/sub/A.BIN", src);
    chmod(path, 0400);
    CHECK_EQ_INT(data_copy_tree(src, dest, NULL, NULL), 1);   /* and the retry works */
    CHECK_EQ_INT(test_rmtree(base), 0);
}
#endif

/* where the data is: --data as given, the player's copy, a development folder, else the wizard */
/* "Use it anyway" (a folder whose NFS_WIN.EXE is another size): the copy is marked, the next start takes it with no wizard, and a new copy replaces it */
static void test_use_it_anyway_then_restart(void)
{
    char base[256]; test_tmp_template(base, sizeof base, "tnfs_data_anyway_XXXXXX");
    CHECK(mkdtemp(base) != NULL);
    char src[600], dest[600], path[1300], out[1024];
    snprintf(src, sizeof src, "%s/src", base);
    mkdir(src, 0755);
    snprintf(path, sizeof path, "%s/%s", src, DATA_MANIFEST[0].path);
    put(path, "another edition");   /* not the manifest's size */
    snprintf(dest, sizeof dest, "%s/gamedata", base);
    DataCheck c;
    CHECK_EQ_INT(data_check(src, &c), 0);
    CHECK(c.root[0] != '\0' && c.different >= 1);
    CHECK_EQ_INT(data_copy_tree(src, dest, NULL, NULL), 1);
    CHECK_EQ_INT(data_looks_installed(dest), 0);   /* the start check alone fails: this is the wizard again... */
    CHECK_EQ_INT((int)data_root_resolve(NULL, dest, NULL, out, sizeof out), (int)DATA_ROOT_NEEDS_SETUP);
    CHECK_EQ_INT(data_mark_accepted(dest, &c), 1);   /* ...unless the accepted copy was marked */
    CHECK_EQ_INT(data_looks_installed(dest), 1);
    CHECK_EQ_INT((int)data_root_resolve(NULL, dest, NULL, out, sizeof out), (int)DATA_ROOT_USER_COPY);
    CHECK_EQ_INT(data_copy_tree(src, dest, NULL, NULL), 1);   /* a new copy over the old one, no "File exists" */
    CHECK_EQ_INT(data_looks_installed(dest), 0);   /* the replacement is whole and unmarked until the wizard marks it */
    CHECK_EQ_INT(test_rmtree(base), 0);
}

/* ---- port (ISO): the check and the copy from a synthetic image (never the CD's files) ---- */

typedef struct {
    const char *path;
    const char *text;
} IsoSample;

static const IsoSample SAMPLE[3] = { { "NFS_WIN.EXE", "the exe of a test disc" }, { "SIMDATA/MISC/TR1.TRI", "a track, 0123456789" }, { "README.", "read me" } };

static void sample_manifest(DataFile out[3], char hex[3][65])
{
    for (int i = 0; i < 3; i++) {
        hex_of(SAMPLE[i].text, hex[i]);
        const char *rel = i == 2 ? "README" : SAMPLE[i].path;   /* the image has it as README.;1 */
        out[i] = (DataFile){ rel, (long)strlen(SAMPLE[i].text), hex[i] };
    }
}

static int build_sample(const char *out, const char *under, const char *changed)
{
    char names[3][200];
    IsoBuildFile files[3];
    for (int i = 0; i < 3; i++) {
        snprintf(names[i], sizeof names[i], "%s%s%s", under, under[0] != '\0' ? "/" : "", SAMPLE[i].path);
        files[i] = (IsoBuildFile){ names[i], SAMPLE[i].text, strlen(SAMPLE[i].text) };
    }
    if (changed != NULL) files[1].data = changed;
    return iso_build(out, files, 3);
}

static void test_iso_check_and_copy(void)
{
    char base[256]; test_tmp_template(base, sizeof base, "tnfs_data_iso_XXXXXX");
    CHECK(mkdtemp(base) != NULL);
    DataFile manifest[3];
    char hex[3][65];
    sample_manifest(manifest, hex);
    char img[700], deep[700], other[700];
    snprintf(img, sizeof img, "%s/a.iso", base);
    snprintf(deep, sizeof deep, "%s/deep.iso", base);
    snprintf(other, sizeof other, "%s/other.iso", base);
    CHECK(build_sample(img, "", NULL));
    DataCheck c;
    CHECK_EQ_INT(data_check_iso_against(img, manifest, 3, &c), 1);   /* iso_check_matches_test_manifest */
    CHECK_EQ_INT(c.matched, 3);
    CHECK_EQ_INT(c.found, 1);
    CHECK(c.root[0] == '\0');
    CHECK(build_sample(deep, "NFS", NULL));   /* iso_check_finds_root_one_down */
    CHECK_EQ_INT(data_check_iso_against(deep, manifest, 3, &c), 1);
    CHECK(strcmp(c.root, "NFS") == 0);
    CHECK(build_sample(other, "", "a track, 0123456780"));   /* iso_check_counts_different: one byte changed */
    CHECK_EQ_INT(data_check_iso_against(other, manifest, 3, &c), 0);
    CHECK_EQ_INT(c.different, 1);
    CHECK_EQ_INT(c.first_different, 0);   /* the track differs, not the first file */
    CHECK_EQ_INT(data_can_use_anyway(&c), 1);   /* another file differs: the player may keep it */
    /* the European exe is the PC SE's too: its digest passes for NFS_WIN.EXE (and for no other file) */
    static const char EU[] = "baa1c631b23ac867a84074c1f7694d2d32e352188de2e995b33e0f000bf5bcf3";
    static const DataFile exe = { "NFS_WIN.EXE", 1069056, "ac72e59587b66f9a3bb2bdb83fa40b8eaac2d68a5ae47a041b026922f8d2594b" };
    static const DataFile track = { "SIMDATA/TRACK.TRI", 1069056, "ac72e59587b66f9a3bb2bdb83fa40b8eaac2d68a5ae47a041b026922f8d2594b" };
    CHECK_EQ_INT(data_file_matches(&exe, 1069056, exe.sha256), 1);
    CHECK_EQ_INT(data_file_matches(&exe, 1069056, EU), 1);
    CHECK_EQ_INT(data_file_matches(&exe, 1069055, EU), 0);
    CHECK_EQ_INT(data_file_matches(&track, 1069056, EU), 0);
    DataCheck none = { 3, 0, 3, 0, { 0 }, 0, 0 };
    CHECK_EQ_INT(data_can_use_anyway(&none), 0);   /* the game's files are not there at all */
    CHECK_EQ_INT(c.matched, 2);
    CHECK_EQ_INT(c.found, 1);
    CHECK_EQ_INT(data_check_iso_against("/no/such.iso", manifest, 3, &c), 0);   /* an image that is not there counts nothing */
    CHECK_EQ_INT(c.found, 0);
    CHECK_EQ_INT(c.missing, 3);
    CHECK_EQ_INT(data_is_iso_path("/x/Game.ISO"), 1);
    CHECK_EQ_INT(data_is_iso_path("/x/Game.iso.zip"), 0);
    CHECK_EQ_INT(data_is_iso_path("/x/iso"), 0);
    char err[160];
    CHECK_EQ_INT(data_iso_readable(img, err, sizeof err), 1);
    put(other, "this is not a disc image");
    CHECK_EQ_INT(data_iso_readable(other, err, sizeof err), 0);
    CHECK(strstr(err, "not a CD image") != NULL);

    /* iso_copy_makes_tree: the files with the image's names, no ";1", no .part left */
    char dest[700], part[720], path[900];
    snprintf(dest, sizeof dest, "%s/gamedata", base);
    snprintf(part, sizeof part, "%s.part", dest);
    CHECK_EQ_INT((int)data_copy_iso_size(deep, "NFS"), (int)(strlen(SAMPLE[0].text) + strlen(SAMPLE[1].text) + strlen(SAMPLE[2].text)));
    CHECK_EQ_INT(data_copy_iso(deep, "NFS", dest, NULL, NULL), 1);
    CHECK_EQ_INT(data_check_against(dest, manifest, 3, &c), 1);   /* the folder check on the copy: README, not README.;1 */
    snprintf(path, sizeof path, "%s/NFS_WIN.EXE", dest);
    CHECK(access(path, F_OK) == 0);
    snprintf(path, sizeof path, "%s/NFS_WIN.EXE;1", dest);
    CHECK(access(path, F_OK) != 0);
    CHECK(access(part, F_OK) != 0);
    /* iso_copy_replaces_existing: a stale file in the old copy is gone after */
    snprintf(path, sizeof path, "%s/STALE.TXT", dest);
    put(path, "old");
    CHECK_EQ_INT(data_copy_iso(img, "", dest, NULL, NULL), 1);
    CHECK(access(path, F_OK) != 0);
    CHECK_EQ_INT(data_check_against(dest, manifest, 3, &c), 1);
    /* iso_copy_cancel_leaves_nothing (and the old copy stays whole when a replacement is cancelled) */
    char fresh[700];
    snprintf(fresh, sizeof fresh, "%s/fresh", base);
    CHECK_EQ_INT(data_copy_iso(img, "", fresh, cancel, NULL), 0);
    CHECK(access(fresh, F_OK) != 0);
    snprintf(path, sizeof path, "%s.part", fresh);
    CHECK(access(path, F_OK) != 0);
    CHECK_EQ_INT(data_copy_iso(img, "", dest, cancel, NULL), 0);
    CHECK_EQ_INT(data_check_against(dest, manifest, 3, &c), 1);
    /* a file that is not an image: a clear error, nothing made */
    CHECK_EQ_INT(data_copy_iso(other, "", fresh, NULL, NULL), 0);
    CHECK(strstr(data_copy_error(), "not a CD image") != NULL);
    CHECK(access(fresh, F_OK) != 0);
    CHECK_EQ_INT(test_rmtree(base), 0);
}

static void test_the_root(void)
{
    char out[1024];
    CHECK_EQ_INT((int)data_root_resolve("/x/y", "/no/copy", "/no/dev", out, sizeof out), (int)DATA_ROOT_EXPLICIT);   /* given: taken as it is, even if it is nothing */
    CHECK(strcmp(out, "/x/y") == 0);
    CHECK_EQ_INT((int)data_root_resolve(NULL, "/no/copy", NULL, out, sizeof out), (int)DATA_ROOT_NEEDS_SETUP);
    CHECK(out[0] == '\0');
    CHECK_EQ_INT((int)data_root_resolve(NULL, NULL, NULL, out, sizeof out), (int)DATA_ROOT_NEEDS_SETUP);
    const char *dir = getenv("TNFS_DATA");
#ifdef TNFS_SOURCE_DIR
    if (dir == NULL) dir = TNFS_SOURCE_DIR "/original";
#endif
    if (dir != NULL && data_looks_installed(dir)) {
        CHECK_EQ_INT((int)data_root_resolve(NULL, dir, "/no/dev", out, sizeof out), (int)DATA_ROOT_USER_COPY);   /* the copy first */
        CHECK_EQ_INT((int)data_root_resolve(NULL, "/no/copy", dir, out, sizeof out), (int)DATA_ROOT_DEV);
        CHECK(strcmp(out, dir) == 0);
    }
}

/* the real CD's files (the manifest was made from them): $TNFS_DATA or original/ of the source tree; skipped when it is not there */
static void test_the_real_cd(void)
{
    const char *dir = getenv("TNFS_DATA");
#ifdef TNFS_SOURCE_DIR
    if (dir == NULL) dir = TNFS_SOURCE_DIR "/original";
#endif
    DataCheck c;
    if (dir == NULL || !data_looks_installed(dir)) return;
    CHECK_EQ_INT(data_check(dir, &c), 1);
    CHECK_EQ_INT(c.matched, DATA_MANIFEST_COUNT);
    CHECK(c.total == DATA_MANIFEST_COUNT && DATA_MANIFEST_COUNT >= 10);
}

/* a real CD image, only when TNFS_TEST_ISO names one (read-only; the copy goes to a scratch folder and is deleted): the manifest matches and the copy checks as a folder */
static void test_the_real_iso(void)
{
    const char *iso = getenv("TNFS_TEST_ISO");
    if (iso == NULL || iso[0] == '\0') return;
    DataCheck c;
    CHECK_EQ_INT(data_check_iso(iso, &c), 1);
    CHECK_EQ_INT(c.matched, DATA_MANIFEST_COUNT);
    char base[600], dest[700];
    test_tmp_template(base, sizeof base, "tnfs_real_iso_XXXXXX");
    CHECK(mkdtemp(base) != NULL);
    snprintf(dest, sizeof dest, "%s/gamedata", base);
    CHECK(data_copy_iso_size(iso, c.root) > 0);
    CHECK_EQ_INT(data_copy_iso(iso, c.root, dest, NULL, NULL), 1);
    CHECK_EQ_INT(data_check(dest, &c), 1);
    CHECK_EQ_INT(data_looks_installed(dest), 1);
    CHECK_EQ_INT(test_rmtree(base), 0);
}

/* why a copy was not accepted, for the wizard's anonymous counters: the exe first, then other differing files, then missing ones */
static void test_reject_kind(void)
{
    DataCheck c = { .total = 20, .matched = 20 };
    CHECK_EQ_INT(data_reject_kind(&c), DATA_REJECT_NONE);
    c = (DataCheck){ .total = 20, .matched = 0, .missing = 20 };
    CHECK_EQ_INT(data_reject_kind(&c), DATA_REJECT_MISSING);   /* the wrong folder: nothing of the game */
    c = (DataCheck){ .total = 20, .matched = 18, .missing = 2, .found = 1 };
    CHECK_EQ_INT(data_reject_kind(&c), DATA_REJECT_MISSING);
    c = (DataCheck){ .total = 20, .matched = 18, .different = 1, .missing = 1, .found = 1 };
    CHECK_EQ_INT(data_reject_kind(&c), DATA_REJECT_DIFFERENT);
    c = (DataCheck){ .total = 20, .matched = 19, .different = 1, .found = 1, .first_different = 1 };
    CHECK_EQ_INT(data_reject_kind(&c), DATA_REJECT_EXE);
    CHECK_EQ_INT(data_reject_kind(NULL), DATA_REJECT_NONE);
}

int main(void)
{
    test_digests();
    test_reject_kind();
    test_check_and_copy();
#ifndef _WIN32
    test_copy_links_and_read_only();
#endif
    test_use_it_anyway_then_restart();
    test_iso_check_and_copy();
    test_the_root();
    test_the_real_cd();
    test_the_real_iso();
    return TEST_REPORT();
}

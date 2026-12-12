// A format 2 mod's zip made whole from the player's CD (formats/mod_expand.h): the listed files copied or patched, every way files.ini is refused.
#include "formats/mod_check.h"
#include "formats/mod_expand.h"
#include "formats/patch.h"
#include "formats/sha256.h"
#include "test.h"
#include "zip_build.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARD "id=twk\nname=Test\nversion=1\nformat=2\n"
#define BASE "the light of the CD's track, which the mod keeps and patches\n"
#define CHANGED "the light of the CD's track, which the mod keeps and patches\nwith one line more\n"

static uint8_t buf[1 << 16], patch_bytes[1 << 12];
static size_t patch_size;
static char why[256], base_hash[65], other_hash[65];

/* the fake CD: SIMDATA/MISC/BASE and SIMDATA/MISC/KEPT */
static uint8_t *cd_read(void *ctx, const char *path, size_t *size)
{
    (void)ctx;
    if (strcmp(path, "SIMDATA/MISC/BASE") != 0 && strcmp(path, "SIMDATA/MISC/KEPT") != 0) return NULL;
    *size = strlen(BASE);
    uint8_t *p = malloc(*size);
    memcpy(p, BASE, *size);
    return p;
}

static void hex_of(const char *text, char out[65])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, text, strlen(text));
    sha256_hex(&s, out);
}

static ZbEntry patch_entry(const char *name)
{
    ZbEntry e = zb_text(name, "");
    e.data = patch_bytes, e.csize = (uint32_t)patch_size;
    return e;
}

/* expands the zip of `n` entries; 1 ok (*out may be NULL) */
static int expand(const ZbEntry *e, int n, uint8_t **out, size_t *out_size, ModCdRead read)
{
    const size_t size = zb_build(e, n, buf, sizeof buf);
    CHECK(size > 0);
    why[0] = '\0';
    return mod_expand(buf, size, read, NULL, out, out_size, why, sizeof why);
}

/* the file `name` of the zip is `text` (NULL: not there) */
static int holds(const uint8_t *zip, size_t size, const char *name, const char *text)
{
    ZipArchive z;
    if (zip_open(zip, size, &z) != ZIP_OK) return 0;
    int good = text == NULL;
    for (size_t i = 0; i < z.count; i++) {
        if (strcmp(z.entries[i].name, name) != 0) continue;
        uint8_t *data = NULL;
        size_t n = 0;
        good = text != NULL && zip_extract(&z, i, &data, &n) == ZIP_OK && n == strlen(text) && memcmp(data, text, n) == 0;
        free(data);
    }
    zip_close(&z);
    return good;
}

/* a mod of one files.ini `line`, an own file and the patch must be refused saying `says` */
static int refused(const char *line, const char *says, ModCdRead read)
{
    const ZbEntry e[] = { zb_text("mod.ini", CARD), zb_text("files.ini", line), patch_entry("patches/a.sdp"), zb_text("track_light/OWN.txt", "own\n") };
    uint8_t *out = NULL;
    size_t out_size = 0;
    const int ok = expand(e, 4, &out, &out_size, read);
    const int good = !ok && out == NULL && strstr(why, says) != NULL;
    if (!good) fprintf(stderr, "  wanted a refusal saying \"%s\" for \"%s\", got ok=%d why=\"%s\"\n", says, line, ok, why);
    free(out);
    return good;
}

static const char *line_of(const char *format, const char *a, const char *b)
{
    static char line[512];
    snprintf(line, sizeof line, format, a, b);
    return line;
}

static void test_the_listed_files_are_made(const char *folder)
{
    char list[600], name[5][64];
    snprintf(list, sizeof list, "# made at install\r\n\r\ntrack_light/TR1B.txt = patch patches/a.sdp SIMDATA/MISC/BASE %s\r\ntrack_light/TR2B.txt = cd SIMDATA/MISC/KEPT %s\r\n",
             base_hash, base_hash);
    const char *const in[] = { "mod.ini", "files.ini", "patches/a.sdp", "track_light/OWN.txt", "README.md" };
    for (int i = 0; i < 5; i++) snprintf(name[i], sizeof name[i], "%s%s", folder, in[i]);
    const ZbEntry e[] = { zb_text(name[0], CARD), zb_text(name[1], list), patch_entry(name[2]), zb_text(name[3], "own\n"), zb_text(name[4], "read\n") };
    uint8_t *out = NULL;
    size_t size = 0;
    CHECK(expand(e, 5, &out, &size, cd_read));
    CHECK(out != NULL);
    if (out == NULL) return;
    CHECK(holds(out, size, "mod.ini", CARD) && holds(out, size, "README.md", "read\n") && holds(out, size, "track_light/OWN.txt", "own\n"));
    CHECK(holds(out, size, "track_light/TR1B.txt", CHANGED) && holds(out, size, "track_light/TR2B.txt", BASE));
    CHECK(holds(out, size, "files.ini", NULL) && holds(out, size, "patches/a.sdp", NULL));
    ModCheck c;   /* what comes out is a mod the installer takes */
    const int checked = mod_check_zip(out, size, &c, why, sizeof why);
    CHECK(checked);
    if (checked) {
        CHECK_EQ_INT(c.entry_count, 5);
        mod_check_free(&c);
    }
    free(out);
}

static void test_what_is_left_as_it_is(void)
{
    uint8_t *out = NULL;
    size_t size = 0;
    const ZbEntry one[] = { zb_text("mod.ini", "id=twk\nname=Test\nversion=1\n"), zb_text("files.ini", "x\n") };   /* format 1: the validator's to refuse */
    CHECK(expand(one, 2, &out, &size, NULL) && out == NULL);
    const ZbEntry own[] = { zb_text("mod.ini", CARD), zb_text("track_light/TR1B.txt", "own\n") };   /* format 2 with nothing from the CD needs no CD */
    CHECK(expand(own, 2, &out, &size, NULL) && out == NULL);
    const ZbEntry none[] = { zb_text("readme", "x\n") };
    CHECK(expand(none, 1, &out, &size, NULL) && out == NULL);
    CHECK(mod_expand((const uint8_t *)"not a zip", 9, NULL, NULL, &out, &size, why, sizeof why) && out == NULL);
}

static void test_refusals(void)
{
    const char *const cd_line = "t/a.txt = cd %s %s\n", *const patch_line = "t/a.txt = patch %s SIMDATA/MISC/BASE %s\n";
    CHECK(refused(line_of(cd_line, "SIMDATA/MISC/NONE", base_hash), "SIMDATA/MISC/NONE", cd_read));
    CHECK(refused(line_of(cd_line, "SIMDATA/MISC/BASE", other_hash), "SIMDATA/MISC/BASE", cd_read));
    CHECK(refused(line_of(cd_line, "SIMDATA/MISC/BASE", base_hash), "--data", NULL));   /* no CD set up */
    CHECK(refused(line_of(cd_line, "../BASE", base_hash), "files.ini", cd_read));
    CHECK(refused(line_of(cd_line, "SIMDATA/../../BASE", base_hash), "files.ini", cd_read));
    CHECK(refused(line_of(cd_line, "/etc/passwd", base_hash), "files.ini", cd_read));
    CHECK(refused(line_of(cd_line, "SIMDATA/MISC/BASE", "12ab"), "files.ini", cd_read));
    CHECK(refused(line_of("%s = cd SIMDATA/MISC/BASE %s\n", "../escape.txt", base_hash), "files.ini", cd_read));
    CHECK(refused(line_of("%s = cd SIMDATA/MISC/BASE %s\n", "/tmp/a.txt", base_hash), "files.ini", cd_read));
    CHECK(refused(line_of("%s = cd SIMDATA/MISC/BASE %s\n", "mod.ini", base_hash), "files.ini", cd_read));
    CHECK(refused(line_of("%s = cd SIMDATA/MISC/BASE %s\n", "patches/x.sdp", base_hash), "files.ini", cd_read));
    CHECK(refused(line_of("%s = cd SIMDATA/MISC/BASE %s\n", "track_light/own.TXT", base_hash), "twice", cd_read));   /* also in the zip, whatever the case */
    char twice[600];
    snprintf(twice, sizeof twice, "t/a.txt = cd SIMDATA/MISC/BASE %s\nt/A.txt = cd SIMDATA/MISC/KEPT %s\n", base_hash, base_hash);
    CHECK(refused(twice, "twice", cd_read));
    CHECK(refused("t/a.txt cd SIMDATA/MISC/BASE\n", "files.ini", cd_read));
    CHECK(refused(line_of("t/a.txt = move SIMDATA/MISC/BASE %s%s\n", base_hash, ""), "files.ini", cd_read));
    CHECK(refused(line_of("t/a.txt = cd SIMDATA/MISC/BASE %s %s\n", base_hash, "more"), "files.ini", cd_read));
    CHECK(refused(line_of(patch_line, "patches/none.sdp", base_hash), "patches/none.sdp", cd_read));
    CHECK(refused(line_of(patch_line, "track_light/OWN.txt", base_hash), "files.ini", cd_read));   /* not under patches/ */
    CHECK(refused(line_of(patch_line, "patches/a.sdp", other_hash), "SIMDATA/MISC/BASE", cd_read));
    patch_bytes[patch_size - 1] = 9;   /* damaged: no END */
    CHECK(refused(line_of(patch_line, "patches/a.sdp", base_hash), "patches/a.sdp", cd_read));
    patch_bytes[patch_size - 1] = 0;

    uint8_t *out = NULL;
    size_t size = 0;
    ZbEntry link[] = { zb_text("mod.ini", CARD), zb_text("files.ini", line_of(cd_line, "SIMDATA/MISC/BASE", base_hash)), zb_text("track_light/L.txt", "x") };
    link[2].ext_attr = 0120777u << 16;
    CHECK(!expand(link, 3, &out, &size, cd_read) && out == NULL && strstr(why, "link") != NULL);
    const ZbEntry up[] = { link[0], link[1], zb_text("../up.txt", "x") };
    CHECK(expand(up, 3, &out, &size, cd_read) && out == NULL);   /* a name the zip reader refuses: left to the check, which says it */
    ModCheck c;
    CHECK(!mod_check_zip(buf, zb_build(up, 3, buf, sizeof buf), &c, why, sizeof why));
    const ZbEntry same[] = { link[0], link[1], zb_text("a.txt", "x"), zb_text("A.TXT", "y") };
    CHECK(!expand(same, 4, &out, &size, cd_read) && out == NULL && strstr(why, "same file") != NULL);
    const ZbEntry aside[] = { zb_text("m/mod.ini", CARD), zb_text("m/files.ini", line_of(cd_line, "SIMDATA/MISC/BASE", base_hash)), zb_text("other.txt", "x") };
    CHECK(!expand(aside, 3, &out, &size, cd_read) && out == NULL);
}

int main(void)
{
    hex_of(BASE, base_hash), hex_of(CHANGED, other_hash);
    uint8_t *made = NULL;
    CHECK(patch_make((const uint8_t *)BASE, strlen(BASE), (const uint8_t *)CHANGED, strlen(CHANGED), &made, &patch_size, why, sizeof why));
    CHECK(made != NULL && patch_size <= sizeof patch_bytes);
    memcpy(patch_bytes, made, patch_size), free(made);
    test_the_listed_files_are_made("");
    test_the_listed_files_are_made("My Mod/");
    test_what_is_left_as_it_is();
    test_refusals();
    return TEST_REPORT();
}

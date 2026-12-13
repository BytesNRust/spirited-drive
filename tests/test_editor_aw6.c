/* The scan of an Action Ware 6 folder (editor/aw6_scan.h) and Settings' verdict on it, on a synthetic tree (no byte of the disc). */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "aw6_scan.h"
#include "sources.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static const char *at(const char *rel)
{
    static char path[4][512];
    static int n;
    n = (n + 1) % 4;
    snprintf(path[n], sizeof path[n], "%s/%s", g_root, rel);
    return path[n];
}

static void put(const char *rel, const char *bytes, size_t n)
{
    FILE *f = fopen(at(rel), "wb");
    if (f == NULL) return;
    fwrite(bytes, 1, n, f);
    fclose(f);
}
#define PUT(rel, text) put(rel, text, sizeof(text) - 1)

/* the digest of "art\n" */
static const Aw6Known KNOWN[] = { { "e0a4e4d9746517c5c0252c10465c84c56aaa3b1094870231da81f05f63c9504e", "Speed Pine", "A. Driver", "AL2" } };

static const Aw6Entry *entry(const Aw6Scan *s, const char *folder)
{
    for (int i = 0; i < s->count; ++i)
        if (strcmp(s->entry[i].folder, folder) == 0) return &s->entry[i];
    return NULL;
}

static void check_tree(void)
{
    static const char *const DIRS[] = { "d", "d/TRACKS1", "d/TRACKS1/t01", "d/tracks2", "d/tracks2/stages", "d/tracks2/replay", "d/tracks2/odd", "empty" };
    for (size_t i = 0; i < sizeof DIRS / sizeof DIRS[0]; ++i) mkdir(at(DIRS[i]), 0777);
    PUT("d/TRACKS1/t01/TR3.TRI", "circuit\n");
    PUT("d/tracks2/stages/cy2.tri", "two\n");
    PUT("d/tracks2/stages/cy1.tri", "one\n");
    PUT("d/tracks2/stages/nfs_site.txt", "Visit a site\n");
    PUT("d/tracks2/stages/coast.doc", "\0\1binary\n");
    PUT("d/tracks2/stages/readme.txt", "\r\n  Drop & Peak  \r\nby someone at 40\xf8, K\x94ln\r\n");
    PUT("d/tracks2/replay/bounce.rpl", "replay\n");
    PUT("d/tracks2/odd/spdal1.tri", "art\n");

    Aw6Scan s;
    char why[160] = "";
    CHECK(aw6_scan(at("d"), KNOWN, 1, 1, &s, why, sizeof why), "scan: %s", why);
    CHECK(s.count == 3, "three folders hold a TRI, not the replay's: %d", s.count);
    if (s.count != 3) return;
    const Aw6Entry *t = entry(&s, "TRACKS1/t01"), *st = entry(&s, "tracks2/stages"), *odd = entry(&s, "tracks2/odd");
    CHECK(t != NULL && st != NULL && odd != NULL, "the folders as on disk: %s %s %s", s.entry[0].folder, s.entry[1].folder, s.entry[2].folder);
    if (t == NULL || st == NULL || odd == NULL) return;
    CHECK(t->tri_count == 1 && strcmp(t->tri[0].base, "TR3") == 0 && t->readme[0] == '\0', "a circuit: %d %s %s", t->tri_count, t->tri[0].base, t->readme);
    CHECK(strcmp(t->title, "t01") == 0 && strcmp(t->author, "Unknown author, Action Ware 6 (1996)") == 0, "nothing known: '%s' '%s'", t->title, t->author);
    CHECK(st->tri_count == 2 && strcmp(st->tri[0].file, "cy1.tri") == 0 && strcmp(st->tri[0].base, "CY1") == 0 && strcmp(st->tri[1].base, "CY2") == 0, "two stages by name");
    CHECK(strcmp(st->readme, "readme.txt") == 0, "its README, not the site's page: '%s'", st->readme);
    CHECK(strcmp(st->title, "Drop & Peak") == 0, "the README's first line: '%s'", st->title);
    CHECK(strlen(st->tri[0].sha256) == 64 && st->tri[0].known == NULL, "hashed, not in the manifest");
    CHECK(odd->tri[0].known == &KNOWN[0] && strcmp(odd->tri[0].base, "AL2") == 0, "known by its hash: base '%s'", odd->tri[0].base);
    CHECK(strcmp(odd->title, "Speed Pine") == 0 && strcmp(odd->author, "A. Driver") == 0, "title and author of the manifest: '%s' '%s'", odd->title, odd->author);
    char *text = aw6_readme(at("d"), st);
    CHECK(text != NULL && strstr(text, "40\xc2\xb0, K\xc3\xb6ln") != NULL, "code page 437 as UTF-8: %s", text != NULL ? text : "(none)");
    free(text);
    CHECK(aw6_readme(at("d"), t) == NULL, "no README, no text");
    aw6_scan_free(&s);

    CHECK(aw6_scan(at("d"), KNOWN, 1, 0, &s, why, sizeof why) && s.count == 3 && s.entry[0].tri[0].sha256[0] == '\0', "counted without hashing");
    aw6_scan_free(&s);
    CHECK(!aw6_scan(at("empty"), KNOWN, 1, 0, &s, why, sizeof why) && strstr(why, "tracks1") != NULL, "a folder that is not the disc: %s", why);

    SourceCheck c;
    source_check(SOURCE_AW6, at("d"), &c);
    CHECK(c.state == SOURCE_OK && strstr(c.text, "3 tracks found") != NULL, "Settings counts them: %d %s", c.state, c.text);
    source_check(SOURCE_AW6, at("empty"), &c);
    CHECK(c.state == SOURCE_WRONG && strstr(c.text, "tracks1") != NULL, "and refuses another folder: %d %s", c.state, c.text);
}

/* the manifest in the repo: sorted so it can be searched, one row a file, bases that are CD tracks, no addresses */
static void check_manifest(void)
{
    CHECK(AW6_MANIFEST_COUNT > 100, "rows: %d", AW6_MANIFEST_COUNT);
    for (int i = 0; i < AW6_MANIFEST_COUNT; ++i) {
        const Aw6Known *k = &AW6_MANIFEST[i];
        CHECK(strlen(k->sha256) == 64 && (i == 0 || strcmp(AW6_MANIFEST[i - 1].sha256, k->sha256) < 0), "row %d: hash out of order", i);
        CHECK(k->base[0] == '\0' || (strlen(k->base) == 3 && k->base[2] >= '1' && k->base[2] <= '7'), "row %d: base '%s'", i, k->base);
        CHECK(strchr(k->title, '@') == NULL && strchr(k->author, '@') == NULL, "row %d: an address", i);
        CHECK(strlen(k->title) < AW6_TITLE_MAX && strlen(k->author) < AW6_AUTHOR_MAX, "row %d: too long", i);
    }
}

/* every track of the inventory is made over a CD track: a row without one cannot be imported */
static void check_manifest_bases(void)
{
    for (int i = 0; i < AW6_MANIFEST_COUNT; ++i)
        CHECK(AW6_MANIFEST[i].base[0] != '\0', "row %d (%s): no CD track", i, AW6_MANIFEST[i].title);
}

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(g_root, sizeof g_root, "%s/aw6-test-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    if (mkdtemp(g_root) == NULL) return fprintf(stderr, "no scratch folder\n"), 1;
    check_tree();
    check_manifest();
    check_manifest_bases();
    if (g_fail == 0) printf("ok\n");
    return g_fail != 0;
}

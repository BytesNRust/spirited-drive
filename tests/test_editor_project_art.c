/* A from-scratch track's own pictures (project_art.h): the project's art= FAM unpacked in the project as a kit keeps a stage's art (stage1/art/day-english/
 * over base/1/day-english.fam). Unpacked and untouched it builds the same bytes and follows art=; with a picture changed the build packs the folder;
 * unpacking again keeps the changes; a broken folder is refused, never silently left out. */
#include "build.h"
#include "kit_art.h"
#include "project.h"
#include "project_art.h"
#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { DAY = 2 };   /* TRACK_KIT_PARTS' art/day-english */

static const char *generic;
static char root[512];

static uint8_t *slurp(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    uint8_t *data = NULL;
    *size = 0;
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n >= 0 && (data = malloc((size_t)n + 1)) != NULL) *size = fread(data, 1, (size_t)n, f);
    fclose(f);
    return data;
}

static void spit(const char *path, const uint8_t *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && fwrite(data, 1, size, f) == size);
    if (f != NULL) fclose(f);
}

static int same(const uint8_t *a, size_t an, const uint8_t *b, size_t bn) { return a != NULL && b != NULL && an == bn && memcmp(a, b, an) == 0; }

static uint8_t *built(const char *dir, const Project *p, const Trace *t, size_t *size)
{
    char zip[700], why[256] = "";
    *size = 0;
    const int ok = build_project(dir, p, t, zip, sizeof zip, why, sizeof why);
    if (!ok) fprintf(stderr, "build: %s\n", why);
    CHECK(ok);
    return ok ? slurp(zip, size) : NULL;
}

/* the first scenery picture made small: one thing changed */
static void change_a_picture(const char *dir)
{
    KitArt art;
    char why[256] = "";
    CHECK(kit_art_scan(dir, 1, DAY, &art, why, sizeof why));
    CHECK_EQ_INT(art.changed, 0);
    int i = 0;
    while (i < art.count && strncmp(art.item[i].name, "c1/", 3) != 0) ++i;
    CHECK(i < art.count);
    if (i < art.count) CHECK(kit_art_set(dir, 1, DAY, art.item[i].name, NULL, 32, 32, why, sizeof why));
    kit_art_free(&art);
}

static void check_flow(void)
{
    char dir[600], own[700], path[700], why[256] = "";
    snprintf(dir, sizeof dir, "%s/flow", root);
    snprintf(own, sizeof own, "%s/own.FAM", root);
    CHECK(project_create(dir, "flow", generic, why, sizeof why));
    Project p;
    Trace t;
    CHECK(project_open(dir, &p, &t, why, sizeof why));
    size_t before_n, after_n, edited_n, fam_n, made_n;
    uint8_t *before = built(dir, &p, &t, &before_n), *fam = slurp(generic, &fam_n);
    snprintf(path, sizeof path, "%s/%s", dir, p.art);

    CHECK(project_art_unpack(dir, path, why, sizeof why));
    uint8_t *made = project_art_fam(dir, path, &made_n, why, sizeof why);
    CHECK(same(made, made_n, fam, fam_n));
    free(made);
    uint8_t *after = built(dir, &p, &t, &after_n);
    CHECK(same(before, before_n, after, after_n));

    change_a_picture(dir);
    made = project_art_fam(dir, path, &made_n, why, sizeof why);
    CHECK(made != NULL && !same(made, made_n, fam, fam_n));
    uint8_t *edited = built(dir, &p, &t, &edited_n);
    CHECK(edited != NULL && !same(before, before_n, edited, edited_n));

    CHECK(project_art_unpack(dir, path, why, sizeof why));   /* opening the pictures again */
    size_t again_n;
    uint8_t *again = project_art_fam(dir, path, &again_n, why, sizeof why);
    CHECK(same(made, made_n, again, again_n));
    free(again), free(made), free(edited), free(after);

    /* a picture that no longer reads is not left out of the build in silence */
    KitArt art;
    CHECK(kit_art_scan(dir, 1, DAY, &art, why, sizeof why));
    int i = 0;
    while (i < art.count && !art.item[i].changed) ++i;
    CHECK(i < art.count);
    if (i < art.count) {
        CHECK(kit_art_path(dir, 1, DAY, art.item[i].name, path, sizeof path));
        spit(path, (const uint8_t *)"not a png", 9);
    }
    kit_art_free(&art);
    char zip[700];
    why[0] = '\0';
    CHECK(!build_project(dir, &p, &t, zip, sizeof zip, why, sizeof why));
    CHECK(why[0] != '\0');
    free(before), free(fam), free(t.points), free(t.keys);
}

static int holds(const uint8_t *zip, size_t n, const char *name)
{
    const size_t len = strlen(name);
    for (size_t i = 0; zip != NULL && i + len <= n; ++i)
        if (memcmp(zip + i, name, len) == 0) return 1;
    return 0;
}

/* the project's light files go into the piece: today's and the second light engine's */
static void check_light_files(void)
{
    char dir[600], path[900], name[2][64], text[200], why[256] = "";
    snprintf(dir, sizeof dir, "%s/lit", root);
    CHECK(project_create(dir, "lit", generic, why, sizeof why));
    Project p;
    Trace t;
    CHECK(project_open(dir, &p, &t, why, sizeof why));
    snprintf(path, sizeof path, "%s/light", dir), mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/light/track_light", dir), mkdir(path, 0777);
    snprintf(name[0], sizeof name[0], "track_light/%s1.txt", p.stem);
    snprintf(name[1], sizeof name[1], "track_light/%s1.engine2.txt", p.stem);
    for (int i = 0; i < 2; ++i) {
        snprintf(path, sizeof path, "%s/light/%s", dir, name[i]);
        snprintf(text, sizeof text, "# tnfs track light 2\ntrack %s1\n", p.stem);
        spit(path, (const uint8_t *)text, strlen(text));
    }
    size_t n;
    uint8_t *zip = built(dir, &p, &t, &n);
    CHECK(holds(zip, n, name[0]) && holds(zip, n, name[1]));
    free(zip), free(t.points), free(t.keys);
}

/* art= pointing at another FAM (a newer GENERIC.FAM, say): an untouched folder follows it, a changed one does not */
static void check_newer_art(void)
{
    char dir[600], first[700], newer[700], why[256] = "";
    snprintf(dir, sizeof dir, "%s/newer", root);
    CHECK(project_create(dir, "newer", generic, why, sizeof why));
    Project p;
    Trace t;
    CHECK(project_open(dir, &p, &t, why, sizeof why));
    snprintf(first, sizeof first, "%s/%s", dir, p.art);
    snprintf(newer, sizeof newer, "%s/newer.FAM", dir);
    CHECK(project_art_unpack(dir, first, why, sizeof why));
    change_a_picture(dir);
    size_t changed_n, fam_n, made_n;
    uint8_t *changed = project_art_fam(dir, first, &changed_n, why, sizeof why);
    CHECK(changed != NULL);
    spit(newer, changed, changed_n);
    uint8_t *fam = slurp(generic, &fam_n);

    char other[600], other_first[700];   /* a second project, untouched */
    snprintf(other, sizeof other, "%s/other", root);
    CHECK(project_create(other, "other", generic, why, sizeof why));
    snprintf(other_first, sizeof other_first, "%s/GENERIC.FAM", other);
    CHECK(project_art_unpack(other, other_first, why, sizeof why));
    uint8_t *made = project_art_fam(other, newer, &made_n, why, sizeof why);
    CHECK(same(made, made_n, changed, changed_n));
    free(made);
    CHECK(project_art_unpack(other, newer, why, sizeof why));   /* and is unpacked from it next time */
    KitArt art;
    CHECK(kit_art_scan(other, 1, DAY, &art, why, sizeof why));
    CHECK_EQ_INT(art.changed, 0);
    kit_art_free(&art);
    made = project_art_fam(other, first, &made_n, why, sizeof why);
    CHECK(made != NULL);
    free(made);

    made = project_art_fam(dir, generic, &made_n, why, sizeof why);   /* the changed one keeps the author's pictures */
    CHECK(same(made, made_n, changed, changed_n) && !same(made, made_n, fam, fam_n));
    free(made), free(fam), free(changed), free(t.points), free(t.keys);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (argc != 2) return TEST_REPORT();
    generic = argv[1];
    const char *tmp = getenv("TMPDIR");
    snprintf(root, sizeof root, "%s/tnfs-project-art-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    CHECK(mkdtemp(root) != NULL);
    check_flow();
    check_light_files();
    check_newer_art();
    return TEST_REPORT();
}

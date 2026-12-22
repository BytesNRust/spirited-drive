/* Deliver > Catalogue (editor/catalogue_submit.h, M8 PR6): the issue form's address with its fields filled in, the licence and description written into a card,
 * and the screenshots put beside the zip. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "build.h"
#include "catalogue_submit.h"
#include "formats/mod_ini.h"
#include "tweak.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static void put(const char *path, const void *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && fwrite(data, 1, size, f) == size, "cannot write %s", path);
    if (f != NULL) fclose(f);
}

static const char *get(const char *path)
{
    static char text[4096];
    FILE *f = fopen(path, "rb");
    const size_t n = f != NULL ? fread(text, 1, sizeof text - 1, f) : 0;
    if (f != NULL) fclose(f);
    text[n] = '\0';
    return text;
}

static void url(void)
{
    const CatalogueSubmit s = { "coast-road", "Coast & Road", "track", "0.1", "CC-BY-4.0", "Night, 100% fun\xc3\xb1" };
    char out[2048], tiny[64];
    const char *releases = "https://github.com/Some-Org/mods.catalogue/releases/download/";   /* as our API gives it */
    CHECK(catalogue_submit_url(&s, releases, out, sizeof out) == 1, "no address");
    CHECK(strcmp(out, "https://github.com/Some-Org/mods.catalogue/issues/new?template=submit.yml"
                      "&title=%5Btrack%5D%20Coast%20%26%20Road%200.1&mod-id=coast-road&name=Coast%20%26%20Road&type=track&version=0.1"
                      "&licence=CC-BY-4.0&description=Night%2C%20100%25%20fun%C3%B1") == 0, "%s", out);
    CHECK(catalogue_submit_url(&s, releases, tiny, sizeof tiny) == 0, "a short buffer took it");
    CHECK(catalogue_submit_url(&s, "", out, sizeof out) == 0 && out[0] == '\0', "a form with no catalogue: %s", out);
    CHECK(catalogue_submit_url(&s, "https://evil.example/releases/download/", out, sizeof out) == 0 && out[0] == '\0', "not a GitHub repository: %s", out);
}

static void card(const char *dir)
{
    char path[1024], why[256] = "";
    snprintf(path, sizeof path, "%s/mod.ini", dir);
    const char *before = "# mine\nid=a\nname=A\nversion=1\nextra=kept\ndescription=old\n";
    put(path, before, strlen(before));
    CHECK(catalogue_card_set(path, "CC0-1.0", "A new one", why, sizeof why) == 1, "%s", why);
    CHECK(strcmp(get(path), "# mine\nid=a\nname=A\nversion=1\nextra=kept\ndescription=A new one\nlicence=CC0-1.0\n") == 0, "%s", get(path));
    CHECK(catalogue_card_set(path, "CC0-1.0", "", why, sizeof why) == 1 && strstr(get(path), "description") == NULL, "an empty description stayed: %s", get(path));
    const char *kept = get(path);
    char same[4096];
    snprintf(same, sizeof same, "%s", kept);
    why[0] = '\0';
    CHECK(catalogue_card_set(path, "My own", "x", why, sizeof why) == 0 && strstr(why, "licence") != NULL, "a licence off the list: %s", why);
    CHECK(catalogue_card_set(path, "CC0-1.0", "two\nlines", why, sizeof why) == 0, "two lines");
    CHECK(strcmp(get(path), same) == 0, "a refusal changed the card");
}

static void shots(const char *dir)
{
    static const unsigned char PNG[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 1, 2, 3 };
    char a[1024], b[1024], notpng[1024], out[1200], why[256] = "";
    struct stat st;
    snprintf(a, sizeof a, "%s/one.png", dir), snprintf(b, sizeof b, "%s/two.png", dir), snprintf(notpng, sizeof notpng, "%s/x.png", dir);
    put(a, PNG, sizeof PNG), put(b, PNG, sizeof PNG), put(notpng, "hello", 5);
    const char *both[CATALOGUE_SHOTS] = { a, "", b };
    CHECK(catalogue_shots(dir, both, why, sizeof why) == 1, "%s", why);
    snprintf(out, sizeof out, "%s/catalogue/shot-2.png", dir);
    CHECK(stat(out, &st) == 0 && st.st_size == (off_t)sizeof PNG, "no second picture");
    const char *one[CATALOGUE_SHOTS] = { b, "", "" };
    CHECK(catalogue_shots(dir, one, why, sizeof why) == 1, "%s", why);
    CHECK(stat(out, &st) != 0, "an earlier picture stayed");
    const char *bad[CATALOGUE_SHOTS] = { a, notpng, "" };
    why[0] = '\0';
    CHECK(catalogue_shots(dir, bad, why, sizeof why) == 0 && strstr(why, "x.png") != NULL, "not a PNG: %s", why);
    const char *none[CATALOGUE_SHOTS] = { "", "", "" };
    CHECK(catalogue_shots(dir, none, why, sizeof why) == 1, "no pictures is fine: %s", why);
}

/* a track's card is generated at each build: what the Catalogue window asks for lives in project.ini */
static void track_card(const char *dir)
{
    char path[1024], why[256] = "";
    char said[MOD_INI_DESCRIPTION_MAX + 1];
    memset(said, 'd', MOD_INI_DESCRIPTION_MAX), said[MOD_INI_DESCRIPTION_MAX] = '\0';
    snprintf(path, sizeof path, "%s/project", dir);
    CHECK(mkdir(path, 0777) == 0 && project_create(path, "coast", NULL, why, sizeof why), "%s", why);
    CHECK(catalogue_project_set(path, "CC0-1.0", said, why, sizeof why) == 1, "%s", why);
    Project p;
    Trace t = { 0 };
    CHECK(project_open(path, &p, &t, why, sizeof why), "%s", why);
    CHECK(strcmp(p.licence, "CC0-1.0") == 0 && strcmp(p.description, said) == 0, "licence '%s', description of %zu", p.licence, strlen(p.description));
    uint8_t text[MOD_INI_MAX_SIZE];
    size_t len = 0;
    ModInfo info;
    CHECK(build_card(&p, 0, 0, text, sizeof text, &len, &info, why, sizeof why), "%s", why);
    CHECK(strcmp(info.licence, "CC0-1.0") == 0 && strcmp(info.description, said) == 0, "the card: licence '%s'", info.licence);
    free(t.points), free(t.keys);
    snprintf(path, sizeof path, "%s/project/project.ini", dir), remove(path);
    snprintf(path, sizeof path, "%s/project/trace.json", dir), remove(path);
    snprintf(path, sizeof path, "%s/project", dir), rmdir(path);
}

/* a tweak's card is written again each time the tweak is made: what the window wrote stays */
static void tweak_card(const char *dir)
{
    char path[1024], card[1100], why[256] = "";
    snprintf(path, sizeof path, "%s/tweak", dir);
    snprintf(card, sizeof card, "%s/mod.ini", path);
    CHECK(tweak_make_track(path, "AL1", NULL, NULL, NULL, why, sizeof why), "%s", why);
    CHECK(catalogue_card_set(card, "GPL-3.0-or-later", "Snow at night", why, sizeof why) == 1, "%s", why);
    CHECK(tweak_make_track(path, "AL1", NULL, NULL, NULL, why, sizeof why), "%s", why);
    CHECK(strstr(get(card), "licence=GPL-3.0-or-later\n") != NULL && strstr(get(card), "description=Snow at night\n") != NULL, "made again: %s", get(card));
    remove(card), rmdir(path);
}

int main(void)
{
    char dir[] = "/tmp/sd-catalogue-XXXXXX";
    if (mkdtemp(dir) == NULL) return 1;
    url();
    card(dir);
    shots(dir);
    track_card(dir);
    tweak_card(dir);
    char cmd[512];
    static const char *const MADE[] = { "mod.ini", "one.png", "two.png", "x.png", "catalogue/shot-1.png", "catalogue/shot-2.png", "catalogue/shot-3.png", "catalogue" };
    for (size_t i = 0; i < sizeof MADE / sizeof MADE[0]; i++) {
        snprintf(cmd, sizeof cmd, "%s/%s", dir, MADE[i]);
        remove(cmd);
    }
    rmdir(dir);
    if (g_fail != 0) fprintf(stderr, "%d failure(s)\n", g_fail);
    return g_fail != 0;
}

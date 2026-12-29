#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* The Studio's track kit projects (editor/track_kit_project.h): which folders are one, and the stem a new one gets. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "app.h"
#include "kit_art.h"
#include "track_kit_project.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static const char *at(const char *rel)
{
    static char path[4][512];
    static int k;
    k = (k + 1) % 4;
    snprintf(path[k], sizeof path[k], "%s/%s", g_root, rel);
    return path[k];
}

static void put(const char *rel, const char *text)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    for (char *c = path + strlen(g_root) + 1; *c != '\0'; ++c)
        if (*c == '/') *c = '\0', mkdir(path, 0700), *c = '/';
    FILE *f = fopen(path, "w");
    if (f != NULL) fputs(text, f), fclose(f);
}

static void stem_is(const char *id, const char *want)
{
    char stem[16] = "";
    const int ok = track_kit_stem(at("tracks"), id, stem, sizeof stem);
    CHECK(ok && strcmp(stem, want) == 0, "%s: %d \"%s\", wanted %s", id, ok, stem, want);
}

static int card_has(const char *line)
{
    char text[2048] = "";
    FILE *f = fopen(at("tracks/lines/mod.ini"), "r");
    if (f != NULL) text[fread(text, 1, sizeof text - 1, f)] = '\0', fclose(f);
    return strstr(text, line) != NULL;
}

/* the Gameplay step of a whole track: a key is written into the kit's mod.ini when the game takes it, refused with why when it does not */
static void gameplay_keys(void)
{
    static App a;   /* big: not on the stack */
    char why[APP_MSG];
    put("tracks/lines/mod.ini", "# my card\nid=lines\nname=Lines\nversion=1\ntype=track\nstem=LINES\nkind=stage\nsegments=2\nroad=asphalt\nedge=grass\n");
    snprintf(a.dir, sizeof a.dir, "%s", at("tracks/lines"));
    a.kind = APP_KIND_KIT;
    CHECK(app_kit_card_set(&a, "start", "40", why, sizeof why) && card_has("\nstart=40\n") && strcmp(a.kit_info.start, "40") == 0, "start: %s", why);
    CHECK(app_kit_card_set(&a, "run_off", "90", why, sizeof why) && card_has("\nrun_off=90\n"), "run_off: %s", why);
    CHECK(app_kit_card_set(&a, "splits", "10,30,50,90", why, sizeof why) && card_has("\nsplits=10,30,50,90\n"), "splits: %s", why);
    CHECK(card_has("# my card\n"), "the card's other lines stay");
    why[0] = '\0';
    CHECK(!app_kit_card_set(&a, "start", "10", why, sizeof why) && strstr(why, "start=10") != NULL && card_has("\nstart=40\n"), "a start before the CD's front row is not written: %s", why);
    CHECK(!app_kit_card_set(&a, "splits", "50,40,60,80", why, sizeof why) && strstr(why, "splits") != NULL && card_has("\nsplits=10,30,50,90\n"), "splits that fall are not written: %s", why);
    CHECK(app_kit_card_set(&a, "start", "", why, sizeof why) && !card_has("start=") && a.kit_info.start[0] == '\0', "an empty value leaves the key out: %s", why);

    /* Undo takes back one box at a time (a refused or unchanged one is no step), Redo puts it back */
    CHECK(app_kit_card_set(&a, "start", "", why, sizeof why) && app_can_undo(&a), "the same value again: %s", why);
    CHECK(app_undo(&a) && card_has("\nstart=40\n") && strcmp(a.kit_info.start, "40") == 0, "undo of the emptied start: %s", a.status);
    CHECK(app_undo(&a) && !card_has("splits=") && a.kit_info.splits[0] == '\0' && card_has("\nrun_off=90\n"), "undo of the splits: %s", a.status);
    CHECK(app_redo(&a) && card_has("\nsplits=10,30,50,90\n") && card_has("# my card\n"), "redo of the splits: %s", a.status);

    /* a Zip with a new version writes the card too: the steps before it can still be taken back, the version staying */
    CHECK(app_kit_version_set(&a, "2") && card_has("\nversion=2\n"), "the new version: %s", a.status);
    CHECK(app_undo(&a) && !card_has("splits=") && card_has("\nversion=2\n") && strcmp(a.kit_info.version, "2") == 0, "undo after a new version: %s", a.status);
    CHECK(app_redo(&a) && card_has("\nsplits=10,30,50,90\n") && card_has("\nversion=2\n"), "redo after a new version: %s", a.status);

    put("tracks/lines/mod.ini", "id=lines\nname=Lines\nversion=1\ntype=track\nstem=LINES\nkind=circuit\nsegments=1\nroad=asphalt\nedge=grass\n");
    why[0] = '\0';
    CHECK(!app_kit_card_set(&a, "start", "40", why, sizeof why) && strstr(why, "circuit") != NULL && !card_has("start="), "a circuit takes no start: %s", why);
    CHECK(app_kit_card_set(&a, "splits", "25,35,55,75", why, sizeof why) && card_has("splits=25,35,55,75\n"), "a circuit takes splits: %s", why);
}

/* a circuit's kit with a rally road calls its two roads by what they are; a stage track's are its stages */
static void test_stage_names(void)
{
    char name[16];
    kit_art_stage_name(1, 1, name, sizeof name);
    CHECK(strcmp(name, "Road") == 0, "the circuit road");
    kit_art_stage_name(1, 2, name, sizeof name);
    CHECK(strcmp(name, "Rally road") == 0, "its second road");
    kit_art_stage_name(0, 2, name, sizeof name);
    CHECK(strcmp(name, "Stage 2") == 0, "a stage");
}

int main(void)
{
    test_stage_names();
    snprintf(g_root, sizeof g_root, "/tmp/test_editor_track_kit_%d", (int)getpid());
    mkdir(g_root, 0700);

    stem_is("my-road", "MYROAD");
    stem_is("a-very-long-name", "AVERYLO");
    stem_is("alpine-two", "XALPINE");   /* AL, CL, CY and TR begin the game's own */
    stem_is("trail", "XTRAIL");

    put("tracks/one/mod.ini", "id=one\ntype=track\nstem=MYROAD\n");
    stem_is("my-road", "MYROA01");   /* taken by another project of the workspace */

    put("tracks/kit/mod.ini", "id=kit\nname=K\ntype=track\nstem=KIT\n");
    CHECK(!track_kit_present(at("tracks/kit")), "a card alone is no kit");
    put("tracks/kit/stage1/road/nodes.tsv", "n");
    CHECK(track_kit_present(at("tracks/kit")), "a card and a stage's road are a kit");
    CHECK(!track_kit_present(at("tracks/one")) && !track_kit_present(at("nowhere")), "not these");

    gameplay_keys();

    char cmd[600];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_root);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", g_root);
    if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
    puts("ok");
    return 0;
}

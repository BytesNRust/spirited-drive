/* A Library Duplicate (editor/duplicate.h): a track or a car kit copied beside itself under its own id (a car also under its own stem), without what the build and a Check or a
 * test drive left; what cannot be duplicated is refused and nothing is left behind. */
#include "duplicate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static char root[512];

static const char *at(const char *rel)
{
    static char path[8][1024];
    static int i = 0;
    i = (i + 1) % 8;
    snprintf(path[i], sizeof path[i], "%s/%s", root, rel);
    return path[i];
}

static void put(const char *rel, const char *text)
{
    char path[1024];
    snprintf(path, sizeof path, "%s", at(rel));
    for (char *c = path + strlen(root) + 1; *c != '\0'; ++c)
        if (*c == '/') *c = '\0', mkdir(path, 0700), *c = '/';
    FILE *f = fopen(path, "wb");
    if (f == NULL) { perror(path); exit(1); }
    fputs(text, f);
    fclose(f);
}

static const char *text(const char *rel)
{
    static char t[2048];
    t[0] = '\0';
    FILE *f = fopen(at(rel), "rb");
    if (f == NULL) return t;
    t[fread(t, 1, sizeof t - 1, f)] = '\0';
    fclose(f);
    return t;
}

static int there(const char *rel)
{
    struct stat st;
    return lstat(at(rel), &st) == 0;
}

static void a_track(void)
{
    const char *ini = "# a comment\nid=road-9\nname=Coast road\nstem=EDIT\nedge=sand\n";
    put("tracks/road-9/project.ini", ini);
    put("tracks/road-9/trace.json", "[1,2]");
    put("tracks/road-9/art/GENERIC.FAM", "fam");
    put("tracks/road-9/build/road-9.zip", "zip");
    put("tracks/road-9/studio/check.ini", "problems=0\n");
    put("tracks/road-9/studio/state.ini", "tested=1\n");
    put("tracks/road-9/.unsaved/mod.ini", "before the change\n");
    put("tracks/road-9/studio/origin.ini", "origin=clone\nbase=CL1\n");

    char made[1024], why[200] = "";
    CHECK(project_duplicate(at("tracks/road-9"), made, sizeof made, why, sizeof why));
    CHECK(strcmp(made, at("tracks/road-9-copy")) == 0);
    CHECK(strcmp(text("tracks/road-9-copy/project.ini"), "# a comment\nid=road-9-copy\nname=Coast road (copy)\nstem=EDIT\nedge=sand\n") == 0);
    CHECK(strcmp(text("tracks/road-9-copy/trace.json"), "[1,2]") == 0);
    CHECK(strcmp(text("tracks/road-9-copy/art/GENERIC.FAM"), "fam") == 0);
    CHECK(there("tracks/road-9-copy/studio/origin.ini"));
    CHECK(!there("tracks/road-9-copy/build"));
    CHECK(!there("tracks/road-9-copy/studio/check.ini"));
    CHECK(!there("tracks/road-9-copy/studio/state.ini"));
    CHECK(!there("tracks/road-9-copy/.unsaved"));
    CHECK(strcmp(text("tracks/road-9/project.ini"), ini) == 0);

    CHECK(project_duplicate(at("tracks/road-9"), made, sizeof made, why, sizeof why));
    CHECK(strcmp(made, at("tracks/road-9-copy2")) == 0);
    CHECK(strstr(text("tracks/road-9-copy2/project.ini"), "id=road-9-copy2\n") != NULL);
}

static void a_car_kit(void)
{
    put("cars/my-car/mod.ini", "id=my-car\nname=My car\ntype=car\nstem=MYCAR\nsound_from=viper\n");
    put("cars/my-car/card.png", "png");
    put("cars/my-car/art-source/mesh/near.obj", "e");
    put("cars/my-car/build/piece/mod.ini", "x");

    char made[1024], why[200] = "";
    CHECK(project_duplicate(at("cars/my-car"), made, sizeof made, why, sizeof why));
    CHECK(strcmp(made, at("cars/my-car-copy")) == 0);
    const char *ini = text("cars/my-car-copy/mod.ini");
    CHECK(strstr(ini, "id=my-car-copy\n") != NULL);
    CHECK(strstr(ini, "name=My car (copy)\n") != NULL);
    CHECK(strstr(ini, "sound_from=viper\n") != NULL);
    CHECK(strstr(ini, "stem=") != NULL && strstr(ini, "stem=MYCAR\n") == NULL);   /* two cars of one stem would be one car to the game */
    CHECK(there("cars/my-car-copy/card.png"));
    CHECK(there("cars/my-car-copy/art-source/mesh/near.obj"));
    CHECK(!there("cars/my-car-copy/build"));
}

static void a_track_kit(void)
{
    put("tracks/whole/mod.ini", "id=whole\nname=Whole coast\ntype=track\nstem=WHOLE\nkind=stage\n");
    put("tracks/whole/stage1/road/nodes.tsv", "n");
    put("tracks/whole/base/1/road.tri", "t");
    put("tracks/whole/studio/origin.ini", "origin=clone\nbase=CL\n");
    put("tracks/whole/build/whole.zip", "zip");

    char made[1024], why[200] = "";
    CHECK(project_duplicate(at("tracks/whole"), made, sizeof made, why, sizeof why));
    CHECK(strcmp(made, at("tracks/whole-copy")) == 0);
    const char *ini = text("tracks/whole-copy/mod.ini");
    CHECK(strstr(ini, "id=whole-copy\n") != NULL && strstr(ini, "name=Whole coast (copy)\n") != NULL && strstr(ini, "kind=stage\n") != NULL);
    CHECK(strstr(ini, "stem=WHOLEC") != NULL);   /* two tracks of one stem would be one track to the game */
    CHECK(there("tracks/whole-copy/stage1/road/nodes.tsv") && there("tracks/whole-copy/base/1/road.tri"));
    CHECK(!there("tracks/whole-copy/build"));
}

/* the folder's name stays an id: cut to the 32 an id may be */
static void a_long_id(void)
{
    put("tracks/a-very-long-track-name-of-31ch/project.ini", "id=a-very-long-track-name-of-31ch\n");
    char made[1024], why[200] = "";
    CHECK(project_duplicate(at("tracks/a-very-long-track-name-of-31ch"), made, sizeof made, why, sizeof why));
    CHECK(strcmp(made, at("tracks/a-very-long-track-name-of-3-copy")) == 0);
    CHECK(strstr(text("tracks/a-very-long-track-name-of-3-copy/project.ini"), "name=a-very-long-track-name-of-31ch (copy)\n") != NULL);
}

/* a hand-edited ini that says a key many times: the copy says it once (the rewrite's buffer is sized for that) */
static void repeated_keys(void)
{
    char ini[600] = "id=twice\n";
    for (int i = 0; i < 40; ++i) strcat(ini, "name=a\n");
    strcat(ini, "id=twice\nedge=sand\n");
    put("tracks/twice/project.ini", ini);
    char made[1024], why[200] = "";
    CHECK(project_duplicate(at("tracks/twice"), made, sizeof made, why, sizeof why));
    CHECK(strcmp(text("tracks/twice-copy/project.ini"), "id=twice-copy\nname=a (copy)\nedge=sand\n") == 0);
}

static void refused(void)
{
    char made[1024], why[200];
    put("tracks/CL1/original.ini", "stem=CL1\n");   /* an original's track replaces it: a second one would replace it too */
    put("tracks/CL1/project.ini", "id=cl1\n");
    why[0] = '\0';
    CHECK(!project_duplicate(at("tracks/CL1"), made, sizeof made, why, sizeof why));
    CHECK(why[0] != '\0');
    CHECK(!there("tracks/CL1-copy"));

    put("cars/old-piece/mod.ini", "id=old-piece\nstem=OLD\n");
    put("cars/old-piece/SIMDATA/CARFAMS/OLD.CFM", "c");   /* a piece, not a kit: its files carry the stem in their names */
    why[0] = '\0';
    CHECK(!project_duplicate(at("cars/old-piece"), made, sizeof made, why, sizeof why));
    CHECK(why[0] != '\0');
    CHECK(!there("cars/old-piece-copy"));

    why[0] = '\0';
    CHECK(!project_duplicate(at("cars/nothing"), made, sizeof made, why, sizeof why));
    CHECK(why[0] != '\0');
}

/* Clone from My projects: the name and id typed, the source recorded */
static void cloned(void)
{
    char made[1024], why[256];
    put("tracks/mine/project.ini", "id=mine\nname=Mine\nstem=EDIT\n");
    put("tracks/mine/trace.json", "[1]");
    CHECK(project_clone(at("tracks/mine"), "coast-two", "Coast two", made, sizeof made, why, sizeof why) == 1);
    CHECK(there("tracks/coast-two/trace.json") && !there("tracks/coast-two.making"));
    CHECK(strstr(text("tracks/coast-two/project.ini"), "id=coast-two\n") != NULL && strstr(text("tracks/coast-two/project.ini"), "name=Coast two\n") != NULL);
    CHECK(strstr(text("tracks/coast-two/studio/origin.ini"), "origin=clone\n") != NULL && strstr(text("tracks/coast-two/studio/origin.ini"), "base=mine\n") != NULL);
    CHECK(!there("tracks/mine/studio/origin.ini"));   /* the source is not written */

    /* a car from a game car keeps the CD stem its files come from (the zip's provenance reads it) and says which project it was copied from */
    put("cars/kit/mod.ini", "id=kit\nname=Kit\ntype=car\nstem=KIT\n");
    put("cars/kit/model/near/a.obj", "o");
    put("cars/kit/studio/origin.ini", "origin=clone\nbase=DVIPER\n");
    CHECK(project_clone(at("cars/kit"), "kit-two", "Kit two", made, sizeof made, why, sizeof why) == 1);
    CHECK(strstr(text("cars/kit-two/studio/origin.ini"), "base=DVIPER\n") != NULL && strstr(text("cars/kit-two/studio/origin.ini"), "base=kit\n") == NULL);
    CHECK(strstr(text("cars/kit-two/studio/origin.ini"), "cloned_from=kit\n") != NULL);
    CHECK(strstr(text("cars/kit-two/mod.ini"), "stem=KIT\n") == NULL && strstr(text("cars/kit-two/mod.ini"), "stem=") != NULL);

    /* a name and an id are needed, the id must be free and be an id; a refusal leaves nothing */
    CHECK(project_clone(at("tracks/mine"), "coast-two", "Again", made, sizeof made, why, sizeof why) == 0 && strstr(why, "already") != NULL);
    CHECK(project_clone(at("tracks/mine"), "Not An Id", "Name", made, sizeof made, why, sizeof why) == 0 && why[0] != '\0');
    CHECK(project_clone(at("tracks/mine"), "fine", "  ", made, sizeof made, why, sizeof why) == 0 && strstr(why, "name") != NULL);
    CHECK(!there("tracks/fine") && !there("tracks/fine.making") && !there("tracks/Not An Id"));
    /* a name the card cannot hold (the game refuses that mod.ini): over 48 characters, or not printable ASCII */
    CHECK(project_clone(at("cars/kit"), "kit-long", "A name of fifty characters, which no card holds ok", made, sizeof made, why, sizeof why) == 0 && strstr(why, "48") != NULL);
    CHECK(project_clone(at("cars/kit"), "kit-coupe", "Coup\xc3\xa9", made, sizeof made, why, sizeof why) == 0 && strstr(why, "ASCII") != NULL);
    CHECK(project_clone(at("cars/kit"), "kit-tab", "Kit\ttwo", made, sizeof made, why, sizeof why) == 0 && strstr(why, "ASCII") != NULL);
    CHECK(!there("cars/kit-long") && !there("cars/kit-coupe") && !there("cars/kit-tab") && !there("cars/kit-long.making"));
}

int main(void)
{
    snprintf(root, sizeof root, "%s/sd-dup-XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(root) == NULL) { perror("mkdtemp"); return 1; }
    a_track();
    a_car_kit();
    a_track_kit();
    a_long_id();
    repeated_keys();
    refused();
    cloned();
    char rm[640];
    snprintf(rm, sizeof rm, "rm -rf '%s'", root);
    if (system(rm) != 0) fprintf(stderr, "left behind: %s\n", root);
    return failures != 0;
}

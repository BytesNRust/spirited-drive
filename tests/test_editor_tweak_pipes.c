#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* A car tweak carries the card's exhaust pipes and drawn pop-up headlights: car_pipes/<STEM>.txt and car_popup/<STEM>.txt, listed by Status and written into the game repo's
 * data/ by Apply. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tweak.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[300];

static void path_of(char *out, size_t cap, const char *rel) { snprintf(out, cap, "%s/%s", g_root, rel); }

static int text_is(const char *rel, const char *part)
{
    char path[512], text[600] = "";
    path_of(path, sizeof path, rel);
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    text[fread(text, 1, sizeof text - 1, f)] = '\0';
    fclose(f);
    return strstr(text, part) != NULL;
}

int main(void)
{
    snprintf(g_root, sizeof g_root, "%s/tnfs_tweak_pipes_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(g_root) == NULL) return perror("mkdtemp"), 2;
    static const char *const DIRS[] = { "masks", "repo", "repo/data", "repo/data/car_pipes", "repo/data/car_masks", "repo/data/car_masks/TSupra" };
    char path[512];
    for (int i = 0; i < 6; ++i) path_of(path, sizeof path, DIRS[i]), mkdir(path, 0777);
    path_of(path, sizeof path, "repo/data/car_pipes/TSupra.txt");
    FILE *f = fopen(path, "wb");
    if (f != NULL) fputs("# Exhaust pipes: the game's\npipes=0.45,0.22,0.55\n", f), fclose(f);

    ExportCar car = { 0 };
    car.folder = "TSupra", car.file = "TSUPRA", car.label = "Supra", car.kind = EXPORT_DRIVABLE, car.model = 5;
    char dir[512], masks[512], repo[512], why[300] = "";
    path_of(dir, sizeof dir, "tweak"), path_of(masks, sizeof masks, "masks"), path_of(repo, sizeof repo, "repo/data");
    CHECK(tweak_make_car(dir, &car, masks, NULL, masks, NULL, 0, "-0.5,0.2,0.6;0.5,0.2,0.6", "30,0;4-5", why, sizeof why), "make: %s", why);
    CHECK(text_is("tweak/car_popup/TSupra.txt", "popup=30,0;4-5\n"), "the tweak carries the lids");
    CHECK(text_is("tweak/car_pipes/TSupra.txt", "pipes=-0.5,0.2,0.6;0.5,0.2,0.6\n"), "the tweak carries the pipes");
    char report[300] = "";
    CHECK(tweak_check(dir, report, sizeof report), "check: %s", report);

    static TweakStatus st;
    CHECK(tweak_status(dir, repo, &st, why, sizeof why), "status: %s", why);
    int listed = 0;
    for (int i = 0; i < st.count; ++i) listed += st.item[i].state == TWEAK_CHANGED && strcmp(st.item[i].file, "car_pipes/TSupra.txt") == 0;
    CHECK(listed == 1, "status lists the pipes as changed (%d)", listed);
    int lids = 0;
    for (int i = 0; i < st.count; ++i) lids += st.item[i].state == TWEAK_NEW && strcmp(st.item[i].file, "car_popup/TSupra.txt") == 0;
    CHECK(lids == 1, "status lists the lids as new: the repo has no folder for them yet (%d)", lids);

    TweakApplied done;
    CHECK(tweak_apply_skipping(dir, repo, &done, why, sizeof why), "apply: %s", why);
    CHECK(text_is("repo/data/car_pipes/TSupra.txt", "pipes=-0.5,0.2,0.6;0.5,0.2,0.6\n"), "the repo has the tweak's pipes");
    CHECK(text_is("repo/data/car_popup/TSupra.txt", "popup=30,0;4-5\n"), "the repo has the tweak's lids");
    CHECK(done.pipes == 1 && done.popup == 1, "apply says both (%d %d)", done.pipes, done.popup);
    char value[400] = "";
    path_of(path, sizeof path, "repo/data/car_popup/TSupra.txt");
    CHECK(tweak_popup_read(path, value, sizeof value) && strcmp(value, "30,0;4-5") == 0, "the lids read back (%s)", value);

    CHECK(tweak_make_car(dir, &car, masks, NULL, masks, NULL, 0, "", "", why, sizeof why), "make again: %s", why);
    CHECK(!text_is("tweak/car_popup/TSupra.txt", "popup="), "no lids on the card, none in the tweak");
    CHECK(!text_is("tweak/car_pipes/TSupra.txt", "pipes="), "no pipes on the card, none in the tweak");

    {   // a track tweak carries the second light engine's file beside today's: listed, checked, zipped and applied
        static const char *const MORE[] = { "ws", "repo/data/track_light" };
        for (int i = 0; i < 2; ++i) path_of(path, sizeof path, MORE[i]), mkdir(path, 0777);
        static const char *const PUT[][2] = { { "repo/data/track_light/CL1.txt", "# tnfs track light 2\ntrack CL1\n" },
                                              { "ws/CL1.txt", "# tnfs track light 2\ntrack CL1\ntime B\n  sun 1 2 3\n" },
                                              { "ws/CL1.engine2.txt", "# tnfs track light 2\ntrack CL1\ntime B\n  sun 4 5 6\n" } };
        for (int i = 0; i < 3; ++i) {
            path_of(path, sizeof path, PUT[i][0]);
            f = fopen(path, "wb");
            if (f != NULL) fputs(PUT[i][1], f), fclose(f);
        }
        char light[512], zip[512];
        path_of(dir, sizeof dir, "cl1"), path_of(light, sizeof light, "ws/CL1.txt"), path_of(zip, sizeof zip, "cl1.zip");
        CHECK(tweak_make_track(dir, "CL1", light, masks, masks, why, sizeof why), "make track: %s", why);
        CHECK(text_is("cl1/track_light/CL1.engine2.txt", "sun 4 5 6"), "the tweak carries the engine's file");
        CHECK(tweak_check(dir, report, sizeof report), "check the track: %s", report);
        CHECK(tweak_status(dir, repo, &st, why, sizeof why), "status: %s", why);
        int both = 0;
        for (int i = 0; i < st.count; ++i) both += st.item[i].state != TWEAK_SAME && strncmp(st.item[i].file, "track_light/CL1", 15) == 0;
        CHECK(both == 2, "status lists both light files (%d)", both);
        CHECK(tweak_pack(dir, repo, zip, 0, report, sizeof report), "pack: %s", report);
        CHECK(tweak_apply_skipping(dir, repo, &done, why, sizeof why) && done.light == 2, "apply: %d %s", done.light, why);
        CHECK(text_is("repo/data/track_light/CL1.engine2.txt", "sun 4 5 6") && text_is("repo/data/track_light/CL1.txt", "sun 1 2 3"), "each in its own file");
    }

    if (g_fail == 0) puts("tweak pipes: ok");
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_root);
    if (system(cmd) != 0) return 2;
    return g_fail != 0;
}

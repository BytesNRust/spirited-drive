#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* Deliver > Game repo for a track tweak: a PSD whose mask layer was emptied (no pixel marked) takes the game repo's generated PNG away; a PSD that marks something leaves it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "psd_fixture.h"
#include "tweak.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[300];

static void path_of(char *out, size_t cap, const char *rel) { snprintf(out, cap, "%s/%s", g_root, rel); }

static void put(const char *rel, const uint8_t *b, size_t n)
{
    char path[512];
    path_of(path, sizeof path, rel);
    FILE *f = fopen(path, "wb");
    if (f != NULL) fwrite(b, 1, n, f), fclose(f);
}

static int exists(const char *rel)
{
    char path[512];
    struct stat st;
    path_of(path, sizeof path, rel);
    return stat(path, &st) == 0;
}

static void dirs(const char *list)
{
    for (const char *s = list; *s != '\0';) {
        char d[200], p[512];
        int n = 0;
        while (*s != '\0' && *s != ' ') d[n++] = *s++;
        d[n] = '\0';
        if (*s == ' ') ++s;
        path_of(p, sizeof p, d);
        mkdir(p, 0777);
    }
}

static void psd(const char *rel, const uint8_t mask[16])
{
    FxLayer l[1] = { { "mask", NULL, 0, 0, 0, 4, 1, mask, 0, 1, 0 } };
    FxBuf f = fx_psd(4, 1, l, 1, 8, 3, 1);
    put(rel, f.p, f.n);
    free(f.p);
}

int main(void)
{
    snprintf(g_root, sizeof g_root, "%s/tnfs_tweak_emptied_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(g_root) == NULL) return perror("mkdtemp"), 2;
    dirs("psd gen repo repo/data repo/data/track_masks repo/data/track_masks/CL1 tweak");
    static const uint8_t NONE[16] = { 0 };
    static const uint8_t PAINT[16] = { 255, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    static const uint8_t OLD[8] = { 'o', 'l', 'd', 0, 0, 0, 0, 0 };
    psd("psd/slot_04.psd", NONE);    /* emptied on purpose */
    psd("psd/slot_05.psd", PAINT);   /* still marks a texel */
    put("gen/slot_04.png", OLD, sizeof OLD);   /* the stale generated PNG */
    put("repo/data/track_masks/CL1/slot_04.png", OLD, sizeof OLD);
    put("repo/data/track_masks/CL1/slot_05.png", OLD, sizeof OLD);
    put("repo/data/track_masks/CL1/slot_06.png", OLD, sizeof OLD);   /* no PSD: left as it is */

    char dir[512], psd_dir[512], gen[512], repo[512], why[300] = "";
    path_of(dir, sizeof dir, "tweak"), path_of(psd_dir, sizeof psd_dir, "psd"), path_of(gen, sizeof gen, "gen"), path_of(repo, sizeof repo, "repo/data");
    CHECK(tweak_make_track(dir, "CL1", NULL, gen, psd_dir, why, sizeof why), "make: %s", why);
    CHECK(!exists("tweak/track_masks/CL1/slot_04.png"), "the tweak does not carry the stale PNG of an emptied PSD");
    CHECK(exists("tweak/studio/psd/slot_04.psd"), "the emptied PSD is kept in the tweak");

    static TweakStatus st;
    CHECK(tweak_status(dir, repo, &st, why, sizeof why), "status: %s", why);
    int removed = 0;
    for (int i = 0; i < st.count; ++i) removed += st.item[i].state == TWEAK_REMOVED && strcmp(st.item[i].file, "track_masks/CL1/slot_04.png") == 0;
    CHECK(removed == 1 && st.changed == 1, "status lists the removal once (removed %d, changed %d)", removed, st.changed);

    TweakApplied done;
    CHECK(tweak_apply_skipping(dir, repo, &done, why, sizeof why), "apply: %s", why);
    CHECK(done.removed == 1, "one file removed (%d)", done.removed);
    CHECK(!exists("repo/data/track_masks/CL1/slot_04.png"), "the emptied PSD's PNG is gone from the repo");
    CHECK(exists("repo/data/track_masks/CL1/slot_05.png"), "a PSD that marks a texel keeps its PNG");
    CHECK(exists("repo/data/track_masks/CL1/slot_06.png"), "a PNG with no PSD stays");
    CHECK(tweak_apply(dir, repo, &done, why, sizeof why) && done.removed == 0, "applied again: nothing left to remove");

    if (g_fail == 0) puts("tweak emptied mask: ok");
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_root);
    if (system(cmd) != 0) return 2;
    return g_fail != 0;
}

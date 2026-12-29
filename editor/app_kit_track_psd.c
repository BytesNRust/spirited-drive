/* See app_kit_track_psd.h. The same watch as a car kit's (app_kit_textures.c), over every stage's art-source/textures. */
#include "app_kit_track_psd.h"
#include "app_car.h"
#include "app_job.h"
#include "kit_track_psd.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define LOOK_SECONDS 1.0

static struct {
    char kit[APP_PATH];         /* the kit the state below is about */
    unsigned long long seen;    /* its PSDs as last followed */
    double next;
    AppJob job;
    int running;                /* work was started and its end not told yet */
    char root[APP_PATH];        /* the thread's own copy */
    int make_stage;             /* 0: follow the saved PSDs; else make that stage's missing ones */
    int written, ok;
    char why[APP_MSG];
} T;

/* the PSDs' names, sizes and times in one number (in no order); 0 when there is none. A name with a second dot is a saved copy. */
static unsigned long long look_psds(const char *kit)
{
    unsigned long long all = 0;
    char dir[APP_PATH + 64], path[APP_PATH + 340];
    for (int stage = 1; stage <= kit_art_stages(kit); ++stage) {
        snprintf(dir, sizeof dir, "%s/stage%d/art-source/textures", kit, stage);
        DIR *d = opendir(dir);
        if (d == NULL) continue;
        for (const struct dirent *e; (e = readdir(d)) != NULL;) {
            const char *const dot = strchr(e->d_name, '.');
            struct stat st;
            if (dot == NULL || strcasecmp(dot, ".psd") != 0) continue;
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            if (stat(path, &st) != 0) continue;
            unsigned long long h = 1469598103934665603ULL ^ (unsigned)stage;
            for (const char *c = e->d_name; *c != '\0'; ++c) h = (h ^ (unsigned char)*c) * 1099511628211ULL;
            h = (h ^ (unsigned long long)st.st_size) * 1099511628211ULL;
            h = (h ^ (unsigned long long)st.st_mtime) * 1099511628211ULL;
            all += h;
        }
        closedir(d);
    }
    return all;
}

static int old_masks(const char *kit)
{
    char dir[APP_PATH + 64];
    struct stat st;
    for (int stage = 1; stage <= kit_art_stages(kit); ++stage) {
        snprintf(dir, sizeof dir, "%s/stage%d/masks-psd", kit, stage);
        if (stat(dir, &st) == 0) return 1;
    }
    return 0;
}

static void work(void *unused)
{
    (void)unused;
    app_job_slow();
    T.written = 0, T.ok = 1, T.why[0] = '\0';
    if (T.make_stage == 0) {
        T.ok = kit_track_psd_sync(T.root, &T.written, T.why, sizeof T.why);
        return;
    }
    KitTrackTexture *const all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    if (all == NULL) {
        T.ok = 0;
        snprintf(T.why, sizeof T.why, "out of memory");
        return;
    }
    const int count = kit_track_psd_list(T.root, T.make_stage, all, KIT_TRACK_TEXTURES, T.why, sizeof T.why);
    T.ok = count >= 0;
    for (int i = 0; T.ok && i < count; ++i) {
        char path[1024];
        struct stat st;
        if (!kit_track_psd_path(T.root, T.make_stage, all[i].name, path, sizeof path) || stat(path, &st) == 0) continue;
        T.ok = kit_track_psd_make(T.root, T.make_stage, &all[i], T.why, sizeof T.why);
        T.written += T.ok;
    }
    free(all);
}

static void finish(App *a)
{
    app_job_wait(&T.job);
    T.running = 0;
    if (a->kind != APP_KIND_KIT || strcmp(a->dir, T.root) != 0) return;   /* another project was opened meanwhile */
    if (T.make_stage != 0) T.seen = look_psds(T.root);
    if (T.written > 0 && T.make_stage == 0) app_kit_art_reread(a);
    if (!T.ok) snprintf(a->status, sizeof a->status, "%s", T.why);
    else if (T.make_stage != 0) snprintf(a->status, sizeof a->status, "%d texture PSD%s made in stage%d/art-source/textures", T.written, T.written == 1 ? "" : "s", T.make_stage);
    else if (T.written > 0) snprintf(a->status, sizeof a->status, "A PSD changed: the track's pictures were made again");
}

static void start(App *a, int make_stage)
{
    snprintf(T.root, sizeof T.root, "%s", a->dir);
    T.make_stage = make_stage;
    T.running = 1;
    if (!app_job_start(&T.job, work, NULL)) work(NULL);
}

int app_kit_track_psd_working(void) { return T.running; }

void app_kit_track_psd_stop(App *a)
{
    if (T.running) finish(a);
}

int app_kit_track_psd_make_all(App *a, int stage)
{
    if (a->kind != APP_KIND_KIT) return snprintf(a->status, sizeof a->status, "texture PSDs: open a whole track first"), 0;
    app_kit_track_psd_stop(a);
    start(a, stage);
    return 1;
}

int app_kit_track_psd_make_one(App *a, int stage, const char *name, char *why, size_t why_cap)
{
    app_kit_track_psd_stop(a);
    KitTrackTexture *const all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    if (all == NULL) return snprintf(why, why_cap, "out of memory"), 0;
    const int count = kit_track_psd_list(a->dir, stage, all, KIT_TRACK_TEXTURES, why, why_cap);
    int i = 0, ok = 0;
    while (i < count && strcmp(all[i].name, name) != 0) ++i;
    if (i < count) ok = kit_track_psd_make(a->dir, stage, &all[i], why, why_cap);
    else if (count >= 0) snprintf(why, why_cap, "stage %d has no picture for %s", stage, name);
    free(all);
    return ok;
}

int app_kit_track_psd_poll(App *a, double now)
{
    if (T.running) {
        if (app_job_running(&T.job)) return 1;
        finish(a);
    }
    if (a->kind != APP_KIND_KIT) {
        T.kit[0] = '\0';
        return 0;
    }
    const int opened = strcmp(T.kit, a->dir) != 0;
    if (!opened && now < T.next) return 0;
    T.next = now + LOOK_SECONDS;
    if (a->tmasks_making || app_car_building(a) || car_race_busy(&a->race)) return 0;
    const unsigned long long sig = look_psds(a->dir);
    if (opened) {   /* a kit just opened: what a save or an older Studio left is followed */
        snprintf(T.kit, sizeof T.kit, "%s", a->dir);
        T.seen = 0;
        if (sig == 0 && !old_masks(a->dir)) return 0;
    } else if (sig == T.seen) return 0;
    T.seen = sig;
    start(a, 0);
    return 1;
}

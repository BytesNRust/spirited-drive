/* See app_kit_textures.h. art-source/textures is looked at about once a second; a change is converted by car_kit_apply_textures in a thread. */
#include "app_kit_textures.h"
#include "app_car.h"
#include "formats/car_kit_paths.h"
#include "studio/car_kit.h"

#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define LOOK_SECONDS 1.0

static struct {
    char kit[sizeof ((CarProject *)0)->root];   /* the kit the state below is about */
    unsigned long long seen;                    /* art-source/textures as last converted or looked at */
    double next;                                /* when it is looked at again */
    pthread_t thread;
    int running;                                /* a conversion was started and its end not told yet */
    int joined;                                 /* its thread is over and joined (app_kit_textures_stop) */
    int done;                                   /* set by the thread (atomic) */
    int ok;
    ExchangeError err;                          /* read after the join */
    char job[sizeof ((CarProject *)0)->root];   /* the thread's own copy of the kit's folder */
} T;

/* one folder of PSDs added to `all`, `salt` telling folders apart */
static void look_folder(const char *dir, unsigned long long salt, unsigned long long *all, time_t *newest)
{
    char path[1600];
    DIR *d = opendir(dir);
    if (d == NULL) return;
    for (const struct dirent *e; (e = readdir(d)) != NULL;) {
        const size_t n = strlen(e->d_name);
        struct stat st;
        if (n < 4 || strcasecmp(e->d_name + n - 4, ".psd") != 0) continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (stat(path, &st) != 0) continue;
        unsigned long long h = 1469598103934665603ULL ^ salt;
        for (const char *c = e->d_name; *c != '\0'; ++c) h = (h ^ (unsigned char)*c) * 1099511628211ULL;
        h = (h ^ (unsigned long long)st.st_size) * 1099511628211ULL;
        h = (h ^ (unsigned long long)st.st_mtime) * 1099511628211ULL;
        *all += h;
        if (st.st_mtime > *newest) *newest = st.st_mtime;
    }
    closedir(d);
}

static const char *const LEVEL[] = { "near", "far" };

/* the PSDs' names, sizes and times in one number (in no order: readdir's is not kept), and the newest of them; 0 when there is none */
static unsigned long long look_psds(const char *kit, time_t *newest)
{
    unsigned long long all = 0;
    char dir[1600];
    *newest = 0;
    for (int l = 0; l < 2; ++l) {
        snprintf(dir, sizeof dir, "%s/%s/%s", kit, car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[l]);
        look_folder(dir, (unsigned long long)l, &all, newest);
    }
    char names[CAR_PIECE_SKINS_MAX][CAR_PIECE_SKIN_NAME_MAX + 1];
    const int skins = car_kit_skins(kit, names, CAR_PIECE_SKINS_MAX);
    for (int s = 0; s < skins; ++s)
        for (int l = 0; l < 2; ++l) {
            snprintf(dir, sizeof dir, "%s/%s/%s/%s", kit, car_kit_path(CAR_KIT_SRC_SKINS), names[s], LEVEL[l]);
            unsigned long long salt = (unsigned long long)(2 + 2 * s + l);
            for (const char *c = names[s]; *c != '\0'; ++c) salt = (salt ^ (unsigned char)*c) * 1099511628211ULL;
            look_folder(dir, salt, &all, newest);
        }
    return all;
}

/* the newest file of `dir` */
static void look_newest(const char *dir, time_t *newest)
{
    char path[1600];
    DIR *d = opendir(dir);
    if (d == NULL) return;
    for (const struct dirent *e; (e = readdir(d)) != NULL;) {
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_mtime > *newest) *newest = st.st_mtime;
    }
    closedir(d);
}

/* the newest file of the two banks and of the skins made */
static time_t newest_bank(const char *kit)
{
    static const CarKitPath BANK[] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    time_t newest = 0;
    char dir[1600];
    for (int l = 0; l < 2; ++l) {
        snprintf(dir, sizeof dir, "%s/%s", kit, car_kit_path(BANK[l]));
        look_newest(dir, &newest);
    }
    char names[CAR_PIECE_SKINS_MAX][CAR_PIECE_SKIN_NAME_MAX + 1];
    const int skins = car_kit_skins(kit, names, CAR_PIECE_SKINS_MAX);
    for (int s = 0; s < skins; ++s) {
        snprintf(dir, sizeof dir, "%s/%s/%s", kit, car_kit_path(CAR_KIT_GEN_SKINS), names[s]);
        look_newest(dir, &newest);
    }
    return newest;
}

static void *convert(void *unused)
{
    (void)unused;
    T.ok = car_kit_apply_textures(T.job, &T.err);
    __atomic_store_n(&T.done, 1, __ATOMIC_RELEASE);
    return NULL;
}

void app_kit_textures_stop(App *a)
{
    (void)a;
    if (!T.running || T.joined) return;
    pthread_join(T.thread, NULL);
    T.joined = 1;
}

int app_kit_textures_writing(void) { return T.running && !T.joined; }

/* a finished conversion told: the car read again, or why nothing changed. A PSD that did not read is not tried again until one is saved (`seen` stays) */
static void finish(App *a)
{
    app_kit_textures_stop(a);
    T.running = T.joined = 0;
    if (a->kind != APP_KIND_CAR || strcmp(a->car.root, T.job) != 0) return;   /* another project was opened meanwhile */
    if (!T.ok) {
        snprintf(a->status, sizeof a->status, "%s", T.err.message);
        return;
    }
    app_car_reread(a);
    snprintf(a->status, sizeof a->status, "A PSD changed: the car's textures were made again");
}

int app_kit_textures_poll(App *a, double now)
{
    if (T.running) {
        if (!T.joined && !__atomic_load_n(&T.done, __ATOMIC_ACQUIRE)) return 1;
        /* a mask with paint not saved: reading the car again would close it */
        if (!mask_edit_modified(&a->mask.me)) finish(a);
        return T.running;
    }
    if (a->kind != APP_KIND_CAR || !app_car_is_kit(a)) {
        T.kit[0] = '\0';
        return 0;
    }
    const int opened = strcmp(T.kit, a->car.root) != 0;
    if (!opened && now < T.next) return 0;
    T.next = now + LOOK_SECONDS;
    if (mask_edit_modified(&a->mask.me) || a->dash.active || a->sheet_active || app_car_building(a) || car_race_busy(&a->race) || psd_job_busy(&a->psd)) return 0;
    time_t newest = 0;
    const unsigned long long sig = look_psds(a->car.root, &newest);
    if (opened) {   /* a kit just opened: converted only when a PSD was saved after its banks were written */
        snprintf(T.kit, sizeof T.kit, "%s", a->car.root);
        T.seen = newest > newest_bank(a->car.root) ? 0 : sig;
    }
    if (sig == 0 || sig == T.seen) return 0;
    T.seen = sig;
    snprintf(T.job, sizeof T.job, "%s", a->car.root);
    T.done = T.joined = 0;
    T.running = pthread_create(&T.thread, NULL, convert, NULL) == 0;
    return T.running;
}

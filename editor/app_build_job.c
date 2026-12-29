/* The build that Zip, Install, Drive, Live view and the A/B pair need of an own, a whole or an imported track (app.h): made in a thread, so the window goes on drawing, and what asked
 * for it goes on once it has ended. A car has its own job (car_build_job.h). */
#include "app.h"
#include "app_internal.h"
#include "app_kit_track_psd.h"

#include "aw6_import.h"
#include "build.h"
#include "kit_track_psd.h"
#include "studio_log.h"

#include <stdio.h>
#include <unistd.h>

static void build_work(void *arg)
{
    App *const a = arg;
    char zip[APP_PATH];
    app_job_slow();
    a->build_why[0] = '\0';
    a->build_masks = 0;
    if (a->kind == APP_KIND_TRACK) a->build_ok = build_project(a->dir, &a->project, &a->trace, a->build_zip, sizeof a->build_zip, a->build_why, sizeof a->build_why);
    else if (a->kind == APP_KIND_KIT) {
        int written = 0;   /* a PSD saved a moment ago is built as it is */
        a->build_ok = kit_track_psd_sync(a->dir, &written, a->build_why, sizeof a->build_why) && app_kit_make(a->dir, &a->build_masks, a->build_why, sizeof a->build_why);
    }
    else a->build_ok = aw6_project_build(a->dir, zip, sizeof zip, a->build_why, sizeof a->build_why);
}

int app_build_async(App *a, void (*again)(App *a))
{
    const int own = a->kind == APP_KIND_TRACK && app_track_open(a);
    if (!own && a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT) return app_build(a) ? APP_BUILT : APP_BUILD_FAILED;
    if (a->build_fresh) return APP_BUILT;
    studio_log_action("build", a->dir);
    if (!app_build_ready(a) || (a->kind == APP_KIND_IMPORT && a->aw6_edited && !app_import_save(a))) {
        studio_log_result("build", 0, a->status);
        return APP_BUILD_FAILED;
    }   /* the package holds the card as the panel shows it */
    a->build_again = again;
    app_kit_track_psd_stop(a);   /* one writer of the kit at a time */
    if (!app_job_start(&a->build_job, build_work, a)) {
        a->build_again = NULL;
        snprintf(a->status, sizeof a->status, "build: the build could not start");
        studio_log_result("build", 0, a->status);
        return APP_BUILD_FAILED;
    }
    snprintf(a->status, sizeof a->status, "building the track...");
    return APP_BUILD_STARTED;
}

int app_build_poll(App *a)
{
    if (a->build_again == NULL) return 0;
    if (app_job_running(&a->build_job)) return 1;
    void (*const again)(App *) = a->build_again;
    a->build_again = NULL;
    if (a->kind == APP_KIND_KIT) app_kit_checked(a, a->build_ok ? "" : a->build_why);
    if (!a->build_ok) {
        snprintf(a->status, sizeof a->status, "build refused: %s", a->build_why);
        studio_log_result("build", 0, a->status);
        return 0;
    }
    if (a->kind == APP_KIND_KIT) {
        if (a->build_masks > 0) a->tmasks_loaded = 0;   /* the panel reads the masks again */
        app_kit_built(a);
    } else if (a->kind == APP_KIND_IMPORT) app_import_built(a);
    else app_track_built(a, a->build_zip);
    studio_log_result("build", 1, a->status);
    a->build_fresh = 1;
    again(a);
    a->build_fresh = 0;
    return a->build_again != NULL;
}

int app_build_wait(App *a)
{
    while (app_build_poll(a)) usleep(5000);
    return a->build_ok;
}

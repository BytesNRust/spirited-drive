/* See app_create.h. */
#include "app_create.h"

#include "app.h"
#include "car_export_kit.h"
#include "car_new_kit.h"
#include "duplicate.h"
#include "library.h"
#include "original_track.h"
#include "original_track_trace.h"
#include "track_kit_project.h"
#include "wizard.h"

#include <stdio.h>
#include <string.h>

static void create_work(void *arg)
{
    AppCreate *c = &((App *)arg)->create;
    app_job_slow();
    c->why[0] = '\0';
    if (c->kind == APP_CREATE_CAR) c->ok = car_new_kit(c->cd, c->port, c->into, c->word, c->name, c->id, c->made, sizeof c->made, c->why, sizeof c->why);
    else if (c->kind == APP_CREATE_CLONE) c->ok = project_clone(c->source, c->id, c->name, c->made, sizeof c->made, c->why, sizeof c->why);
    else if (c->kind == APP_CREATE_KIT) c->ok = track_kit_new(c->cd, c->port, c->into, c->id, c->name, c->source, c->made, sizeof c->made, c->why, sizeof c->why);
    else if (c->kind == APP_CREATE_TWEAK_CAR) c->ok = car_export_kit(&((App *)arg)->export_src, c->index, c->made, c->why, sizeof c->why);
    else if (c->kind == APP_CREATE_TWEAK_TRACK) {   /* made when the workspace has none, an older one brought up to date; one that is there opens even when that fails */
        OriginalAdd add = { 0 };
        c->ok = original_track_add(c->into, c->word, c->port, c->source[0] != '\0' ? c->source : NULL, &add, c->why, sizeof c->why) || original_track_present(c->made);
    } else c->ok = original_track_export(c->cd, c->word, c->into, c->id, c->name, c->source[0] != '\0' ? c->source : NULL, c->made, sizeof c->made, c->why, sizeof c->why);
}

static int create_finish(App *a)
{
    const int kind = a->create.kind, car = a->create.car;
    char *const error = kind == APP_CREATE_CAR ? a->new_car_error : kind == APP_CREATE_CLONE ? a->clone_error : kind == APP_CREATE_KIT ? a->kit_error : a->export_track_error;
    a->create.busy = 0;
    if (kind == APP_CREATE_TWEAK_CAR || kind == APP_CREATE_TWEAK_TRACK) return a->create.finish(a);   /* Retouch's first opening: the files are a creation like the others */
    if (!a->create.ok) {
        const char *const why = a->create.why[0] != '\0' ? a->create.why : kind == APP_CREATE_CAR ? "the car was not made" : kind == APP_CREATE_CLONE ? "the clone was not made" : "the track was not made";
        snprintf(error, APP_MSG, "%s", why);
        snprintf(a->status, sizeof a->status, "%s", why);
        return 0;
    }
    error[0] = '\0';
    char made[APP_PATH];   /* opening the project made starts the App's state again */
    snprintf(made, sizeof made, "%s", a->create.made);
    if (kind == APP_CREATE_EXPORT) library_origin_save_clone(made, a->create.word);   /* the Library calls this track a Clone: a copy of the original's road */
    app_workspace_refresh(a);
    a->wizard.open = 0;
    return car ? app_open_car(a, made) : app_open_project(a, made);
}

int app_create_run(App *a, int kind)
{
    a->create.kind = kind;
    if (kind != APP_CREATE_CLONE && kind < APP_CREATE_TWEAK_CAR) a->create.car = kind == APP_CREATE_CAR;
    if (a->create.async) {
        a->create.busy = app_job_start(&a->create.job, create_work, a);
        if (!a->create.busy) snprintf(a->status, sizeof a->status, "it could not be started");
        return a->create.busy;
    }
    create_work(a);
    return create_finish(a);
}

int app_create_poll(App *a)
{
    if (!a->create.busy) return 0;
    if (app_job_running(&a->create.job)) return 1;
    a->opening.async = 1;   /* the window's: what was made is read off its thread too */
    (void)create_finish(a);
    a->opening.async = 0;
    return 0;
}

/* The builds of what is open: a car kit's build and check in its thread (and the first build of a kit as it opens), and a track's Build and Zip. */
#include "app.h"
#include "app_internal.h"

#include "app_kit_textures.h"
#include "build.h"
#include "edit_seq.h"
#include "library.h"
#include "studio_log.h"
#include "formats/car_kit_paths.h"
#include "formats/car_piece.h"
#include "studio/car_card.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

static void set_status(App *a, const char *text)
{
    snprintf(a->status, sizeof a->status, "%s", text);
}

/* a kit with no car file yet is built, in a thread, as it opens: the car file is the build's (a masks project has its own) */
void app_build_unbuilt_kit(App *a)
{
    char why[APP_MSG];
    if (a->kind != APP_KIND_CAR || a->car.masks_only || a->car.built) return;
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    if (!car_build_job_start(&a->car_build, a->car.root, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "the car file was not built: %s", why);
        return;
    }
    snprintf(a->status, sizeof a->status, "building the car from the kit...");
}

const char *app_car_wait(const App *a)
{
    if (a->kind != APP_KIND_CAR || a->car.masks_only || a->car.built || !car_build_job_busy(&a->car_build)) return NULL;
    return "Building the car from the kit...";
}

int app_car_building(const App *a)
{
    return car_build_job_busy(&a->car_build);
}

int app_car_build_poll(App *a)
{
    if (!car_build_job_busy(&a->car_build)) return 0;
    if (car_build_job_poll(&a->car_build)) return 1;
    library_changed();   // the job wrote into the project (a build, an import, a texture)
    if (a->car_build.checked) library_check_save(a->car.root, (int)a->car_build.list.count, (long)time(NULL));   // a Build runs the check too
    if (a->car_build.check) {   // the kit's check ended: the findings are the panel's, the status is the totals
        const size_t errors = car_check_count(&a->car_build.list, CAR_CHECK_ERROR), warnings = car_check_count(&a->car_build.list, CAR_CHECK_WARNING);
        if (!a->car_build.ok) snprintf(a->status, sizeof a->status, "the check could not run: %s", a->car_build.why);
        else snprintf(a->status, sizeof a->status, "checked: %zu error%s, %zu warning%s", errors, errors == 1 ? "" : "s", warnings, warnings == 1 ? "" : "s");
        return 0;
    }
    const int texture = a->car_build.import && a->car_build.texture, resized = texture && a->car_build.change.resize;
    const int wheels = a->car_build.import && a->car_build.wheels;
    if (a->car_build.imported) a->model_import_seq = edit_seq_next(), a->model_import_kind = wheels ? 2 : texture;
    if (wheels && !a->car_build.imported) snprintf(a->status, sizeof a->status, "the wheels were not changed: %s", a->car_build.why);
    else if (texture && !a->car_build.imported) snprintf(a->status, sizeof a->status, "the texture was not %s: %s", resized ? "resized" : "added", a->car_build.why);
    else if (a->car_build.import && !a->car_build.imported) snprintf(a->status, sizeof a->status, "the model was not imported: %s", a->car_build.why);
    else if (a->car_build.files_only) app_zip_files_built(a);
    else if (a->car_build.ok) {
        const size_t errors = car_check_count(&a->car_build.list, CAR_CHECK_ERROR), warnings = car_check_count(&a->car_build.list, CAR_CHECK_WARNING);
        snprintf(a->status, sizeof a->status, "built the car: build/piece and the zip are made again");
        if (a->car_build.moved > 0)
            snprintf(a->status + strlen(a->status), sizeof a->status - strlen(a->status), "; %u pixels took the nearest colour of the car's palette", (unsigned)a->car_build.moved);
        if (errors + warnings > 0)
            snprintf(a->status + strlen(a->status), sizeof a->status - strlen(a->status), "; the check found %zu error%s, %zu warning%s", errors, errors == 1 ? "" : "s", warnings, warnings == 1 ? "" : "s");
        char card[APP_PATH + 16];
        snprintf(card, sizeof card, "%s/%s", a->car.root, car_kit_path(CAR_KIT_CARD));
        if (car_card_is_generic(card)) snprintf(a->status + strlen(a->status), sizeof a->status - strlen(a->status), "; card.png is still the generic card");
        if (!app_car_zip_path(a, a->zip, sizeof a->zip)) a->zip[0] = '\0';
        if (a->zip_shared[0] != '\0') snprintf(a->status + strlen(a->status), sizeof a->status - strlen(a->status), "; to share: build/%s", a->zip_shared);
        if (texture)
            snprintf(a->status, sizeof a->status, "%s the texture %s: %zu error%s, %zu warning%s in Problems; export the OBJ from your 3D editor again; Undo takes it back", resized ? "resized" : "added",
                     a->car_build.name, errors, errors == 1 ? "" : "s", warnings, warnings == 1 ? "" : "s");
        else if (wheels) snprintf(a->status, sizeof a->status, "changed the wheels: %zu error%s, %zu warning%s in Problems; Undo takes it back", errors, errors == 1 ? "" : "s", warnings, warnings == 1 ? "" : "s");
        else if (a->car_build.imported) snprintf(a->status, sizeof a->status, "imported the model: %zu error%s, %zu warning%s in Problems; Undo takes it back", errors, errors == 1 ? "" : "s", warnings, warnings == 1 ? "" : "s");
    }
    else snprintf(a->status, sizeof a->status, "the car could not be built: %s", a->car_build.why);
    a->zip_shared[0] = '\0';
    studio_log_result("build", a->car_build.ok, a->status);
    app_car_reread(a);
    app_drive_refresh(a);   /* a new zip: the Tested flag is worked out again */
    return 0;
}

/* 1 when a track project is open: the track's actions say so when it is not */
int app_track_open(App *a)
{
    if (a->kind == APP_KIND_TRACK) return 1;
    set_status(a, a->kind == APP_KIND_CAR ? "Build and Install are for a car kit: this project is a masks project or a car as exported, which has no build" : "open a track first");
    return 0;
}

/* a car kit in the current layout is open (not a masks project, not an exported original's piece folder): the one shape Build and Install are for */
static int car_kit_open(const App *a)
{
    return a->kind == APP_KIND_CAR && !a->car.masks_only && !a->car.legacy;
}

int app_car_is_kit(const App *a)
{
    return car_kit_open(a);
}

/* the package car build writes: build/<id>.zip (the stem when the card has no id: as studio's write_build names it) */
int app_car_zip_path(const App *a, char *out, size_t cap)
{
    const char *name = a->car.info.id[0] != '\0' ? a->car.info.id : a->car.info.stem;
    return snprintf(out, cap, "%s/build/%s.zip", a->car.root, name) < (int)cap;
}

int app_car_is_original(const App *a)
{
    return app_car_is_kit(a) && car_piece_stem_is_original(a->car.info.stem);
}

/* Build on a kit: car build's work, in a thread; app_car_build_poll tells its end. The sources are read from disk, so what is not saved is saved first */
static int build_car(App *a, int files_only);

int app_build_car(App *a, int files_only)
{
    studio_log_action("build", a->car.root);
    if (build_car(a, files_only)) return 1;   /* its end is logged by app_car_build_poll */
    return studio_log_result("build", 0, a->status);
}

static int build_car(App *a, int files_only)
{
    char why[APP_MSG];
    if (car_piece_stem_is_original(a->car.info.stem)) return set_status(a, "build: an original car is the game's own: it has no package to build (its car file is made for the Preview when it opens); Install does not take it either"), 0;
    if (app_install_busy(a) || car_race_installing(&a->race)) return set_status(a, "build: the game is installing the package: wait for it to end"), 0;   /* it reads the zip */
    if (car_edit_modified(&a->edit)) return set_status(a, "build: mod.ini has changes that are not saved: save them first"), 0;
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    if (!(files_only ? car_build_job_start_files : car_build_job_start)(&a->car_build, a->car.root, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "build: %s", why);
        return 0;
    }
    set_status(a, "building the car from the kit...");
    return 1;
}

/* Check on a kit: the report of studio/car_kit_check.h, in the build's thread (one at a time with a build); app_car_build_poll tells its end */
int app_check(App *a)
{
    char why[APP_MSG];
    if (!car_kit_open(a)) return set_status(a, "check: this is not a car kit"), 0;
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    if (!car_build_job_start_check(&a->car_build, a->car.root, why, sizeof why)) return snprintf(a->status, sizeof a->status, "check: %s", why), 0;
    set_status(a, "checking the kit...");
    return 1;
}

int app_build_files(App *a)
{
    return car_kit_open(a) && app_build_car(a, 1);
}

int app_build_ready(App *a)
{
    if (a->build_again != NULL) return set_status(a, "build: the track is being built: wait for it to end"), 0;
    if (app_install_busy(a) || car_race_installing(&a->race)) return set_status(a, "build: the game is installing the package: wait for it to end"), 0;   /* it reads the zip */
    if (app_light_here(a) && light_track_session_dirty(&a->light.session) && !app_light_save(a)) return set_status(a, a->light.error), 0;   /* the piece holds the light as the panel shows it */
    return 1;
}

void app_track_built(App *a, const char *zip)
{
    snprintf(a->zip, sizeof a->zip, "%s", zip);
    snprintf(a->status, sizeof a->status, "built %s", strrchr(zip, '/') != NULL ? strrchr(zip, '/') + 1 : zip);
    app_drive_refresh(a);   /* a new zip: the Tested flag is worked out again */
}

static int build_track(App *a);

int app_build(App *a)
{
    if (car_kit_open(a)) return app_build_car(a, 0);
    studio_log_action("build", a->dir);
    return studio_log_result("build", build_track(a), a->status);
}

static int build_track(App *a)
{
    char why[APP_MSG], zip[APP_PATH];
    if (a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT && !app_track_open(a)) return 0;
    if (!app_build_ready(a)) return 0;
    if (a->kind == APP_KIND_KIT) return app_kit_build(a);
    if (a->kind == APP_KIND_IMPORT) return app_import_build(a);
    if (!build_project(a->dir, &a->project, &a->trace, zip, sizeof zip, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "build refused: %s", why);
        return 0;
    }
    app_track_built(a, zip);
    return 1;
}

static void track_zip_again(App *a) { (void)app_track_zip(a); }

int app_track_zip(App *a)
{
    if (a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT) return app_zip_ask(a);   /* made from the CD's files: the table of them comes first */
    const int b = app_build_async(a, track_zip_again);   /* 1 too while it builds: the rest is done once it ends */
    if (b != APP_BUILT) return b == APP_BUILD_STARTED;
    const char *slash = strrchr(a->zip, '/');
    library_packed_save(a->dir, slash != NULL ? slash + 1 : a->zip, (long)time(NULL));
    return 1;
}

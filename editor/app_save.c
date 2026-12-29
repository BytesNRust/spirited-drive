/* Save the project and what a track's records changed (split from app.c) */
#include "kit_unsaved.h"
#include "app.h"
#include "app_internal.h"
#include "aw6_import.h"
#include "track_tex.h"
#include "edit_seq.h"
#include "track_kit_project.h"
#include "studio_log.h"

#include "build.h"
#include "library.h"
#include "game_find.h"
#include "car_export_kit.h"
#include "formats/car_kit_paths.h"
#include "formats/car_piece.h"
#include "studio/car_card.h"

#include <sys/stat.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void set_status(App *a, const char *text)
{
    snprintf(a->status, sizeof a->status, "%s", text);
}

int app_records_change(const App *a)
{
    const Project *now = &a->project, *was = &a->saved_project;
    return a->kind == APP_KIND_TRACK && (strcmp(now->road, was->road) != 0 || strcmp(now->edge, was->edge) != 0 || strcmp(now->traits_from, was->traits_from) != 0 ||
                                        strcmp(now->traffic, was->traffic) != 0 || strcmp(now->police, was->police) != 0 || strcmp(now->ground, was->ground) != 0 ||
                                        strcmp(now->sound_gravel, was->sound_gravel) != 0 || strcmp(now->sound_water, was->sound_water) != 0 ||
                                        strcmp(now->rally_dust, was->rally_dust) != 0 ||
                                        strcmp(now->start, was->start) != 0 || strcmp(now->run_off, was->run_off) != 0 || strcmp(now->splits, was->splits) != 0);
}

static int app_save_inner(App *a);

int app_save(App *a)
{
    studio_log_action("save", a->dir);
    const int ok = studio_log_result("save", app_save_inner(a), a->status);
    if (ok) app_record_track_check(a);
    if (ok) library_changed();
    if (ok) a->tweak_stale = 1;   /* the Tweak panel makes the tweak again from what was just saved, once (app.c is linked by unit tests that have no tweak code) */
    return ok;
}

static int app_save_inner(App *a)
{
    char why[APP_MSG];
    if (a->kind == APP_KIND_LIGHT) return app_light_save(a);
    if (a->kind == APP_KIND_IMPORT) return a->aw6_edited ? app_import_save(a) : (set_status(a, "nothing to save"), 1);
    if (a->kind == APP_KIND_KIT) {   /* its files are written as they are edited: Save keeps them (kit_unsaved.h); the light has its own file */
        if (!app_modified(a)) return set_status(a, "nothing to save"), 1;
        if (app_light_here(a) && light_track_session_dirty(&a->light.session) && !app_light_save(a)) return 0;
        kit_unsaved_save(a->dir);
        return set_status(a, "saved"), 1;
    }
    if (a->kind == APP_KIND_TRACK && app_light_here(a) && light_track_session_dirty(&a->light.session) && !app_light_save(a)) return set_status(a, a->light.error), 0;
    if (a->kind == APP_KIND_CAR && a->car.masks_only) return set_status(a, "a masks project has no card to save: paint the masks in your picture editor, on the PNG files in car_masks/"), 0;
    if (a->kind == APP_KIND_CAR) {   /* the card: only mod.ini, only the lines that changed */
        const int changed = car_edit_modified(&a->edit);
        if (changed && !app_card_save_ok(a)) return 0;
        if (changed && app_photos_missing(a, why, sizeof why)) return set_status(a, why), 0;
        if (!car_edit_save(&a->edit, why, sizeof why)) {
            set_status(a, why);
            return 0;
        }
        if (changed) app_card_keep_mine(a);   /* our own write is not a change on disk */
        app_photos_swept(a);
        set_status(a, changed ? "saved mod.ini" : "nothing to save: mod.ini is as it was");
        return 1;
    }
    if (!app_track_open(a)) return 0;
    if (a->project.name[strspn(a->project.name, " ")] == '\0') {   /* before anything is written: project.ini takes no empty name */
        set_status(a, "the track needs a name: type one in the Name box on the Card step");
        return 0;
    }
    if (!project_save_trace(a->dir, &a->trace, why, sizeof why)) {
        set_status(a, why);
        return 0;
    }
    if (strcmp(a->project.edge, a->saved_project.edge) != 0 && !project_set_edge(a->dir, a->project.edge, why, sizeof why)) {
        set_status(a, why);
        return 0;
    }
    const struct {
        const char *key, *now, *was;
    } keys[] = { { "road", a->project.road, a->saved_project.road }, { "traits_from", a->project.traits_from, a->saved_project.traits_from },
                 { "times", a->project.times, a->saved_project.times }, { "length", a->project.length, a->saved_project.length },
                 { "laps", a->project.laps, a->saved_project.laps }, { "traffic", a->project.traffic, a->saved_project.traffic },
                 { "police", a->project.police, a->saved_project.police }, { "police_car", a->project.police_car, a->saved_project.police_car },
                 { "ground", a->project.ground, a->saved_project.ground },
                 { "sound_gravel", a->project.sound_gravel, a->saved_project.sound_gravel }, { "sound_water", a->project.sound_water, a->saved_project.sound_water },
                 { "rally_dust", a->project.rally_dust, a->saved_project.rally_dust }, { "start", a->project.start, a->saved_project.start },
                 { "run_off", a->project.run_off, a->saved_project.run_off }, { "splits", a->project.splits, a->saved_project.splits },
                 { "models_removed", a->project.models_removed, a->saved_project.models_removed } };
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i)
        if (strcmp(keys[i].now, keys[i].was) != 0 && !project_set_key(a->dir, keys[i].key, keys[i].now, why, sizeof why)) {
            set_status(a, why);
            return 0;
        }
    if (strcmp(a->project.name, a->saved_project.name) != 0 && !project_set_name(a->dir, a->project.name, why, sizeof why)) {
        set_status(a, why);
        return 0;
    }
    const struct {
        const char *key, *now, *was;
    } texts[] = { { "author", a->project.author, a->saved_project.author }, { "licence", a->project.licence, a->saved_project.licence },
                  { "description", a->project.description, a->saved_project.description } };
    for (size_t i = 0; i < sizeof texts / sizeof texts[0]; ++i)
        if (strcmp(texts[i].now, texts[i].was) != 0 && !project_set_text(a->dir, texts[i].key, texts[i].now, why, sizeof why)) {
            set_status(a, why);
            return 0;
        }
    a->saved_project = a->project;
    track_undo_saved(&a->track_undo, &a->project, &a->trace);
    set_status(a, "saved trace.json and project.ini");
    return 1;
}

/* A car kit's model jobs (import, texture, wheels, undo), re-reading it after a job and exporting a game car as a kit (split from app.c) */
#include "app.h"
#include "app_kit_textures.h"
#include "app_internal.h"
#include "aw6_import.h"
#include "track_tex.h"
#include "edit_seq.h"
#include "track_kit_project.h"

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

/* whether a change to the kit's model (Import a model, a texture) may start now; 0 with the status saying why */
static int model_change_ready(App *a, const char *verb)
{
    if (!app_car_is_kit(a)) return snprintf(a->status, sizeof a->status, "%s: this is not a car kit", verb), 0;
    if (car_piece_stem_is_original(a->car.info.stem)) return snprintf(a->status, sizeof a->status, "%s: an original car is the game's own: use a New car or a Clone of one", verb), 0;
    if (app_install_busy(a) || car_race_installing(&a->race)) return snprintf(a->status, sizeof a->status, "%s: the game is installing the package: wait for it to end", verb), 0;
    if (car_edit_modified(&a->edit)) return snprintf(a->status, sizeof a->status, "%s: mod.ini has changes that are not saved: save them first", verb), 0;
    return 1;
}

int app_model_import(App *a)
{
    char why[APP_MSG];
    if (!model_change_ready(a, "import")) return 0;
    if (a->import_obj[0] == '\0') return set_status(a, "import: no OBJ chosen"), 0;
    const CarModelImport in = { a->import_obj, a->import_low, a->import_textures, a->import_keep_size };
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    if (!car_build_job_start_import(&a->car_build, a->car.root, a->export_src.cd, &in, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "import: %s", why);
        return 0;
    }
    set_status(a, "importing the model...");
    return 1;
}

int app_model_texture(App *a, int resize)
{
    char why[APP_MSG];
    if (!model_change_ready(a, "texture")) return 0;
    CarTextureChange c = { resize, a->tex_name, a->tex_png, a->tex_size, a->tex_far };
    if (resize) {
        if (a->tex_pick < 0 || a->tex_pick >= a->mask.tex_count) return set_status(a, "texture: none chosen"), 0;
        c.name = a->mask.tex[a->tex_pick].name;
        c.far_model = a->mask.tex[a->tex_pick].level != 0;
    }
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    if (!car_build_job_start_texture(&a->car_build, a->car.root, &c, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "texture: %s", why);
        return 0;
    }
    set_status(a, resize ? "resizing the texture..." : "adding the texture...");
    return 1;
}

int app_model_wheels(App *a)
{
    char why[APP_MSG];
    if (!model_change_ready(a, "wheels")) return 0;
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    if (!car_build_job_start_wheels(&a->car_build, a->car.root, a->wheel_png, a->wheel_percent, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "wheels: %s", why);
        return 0;
    }
    set_status(a, "changing the wheels...");
    return 1;
}

int app_model_import_undo(App *a)
{
    char why[APP_MSG];
    if (car_build_job_busy(&a->car_build)) return set_status(a, "undo: wait for the build to end"), 0;
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    if (!car_model_import_undo(a->car.root, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "undo: %s", why);
        return 0;
    }
    a->model_import_seq = 0;
    const int built = app_build_car(a, 0);
    app_car_reread(a);
    static const char *const TAKEN[3] = { "the imported model", "the texture change", "the wheels change" };
    if (built) {
        char status[96];
        snprintf(status, sizeof status, "%s is taken back; building the car from the kit...", TAKEN[a->model_import_kind]);
        set_status(a, status);
    }
    library_changed();
    return 1;
}

int app_export_car(App *a, const char *parent)
{
    char name[96], dir[APP_PATH], why[APP_MSG];
    const ExportCar *car = car_export_car(a->export_pick);
    car_export_kit_folder(a->export_pick, name, sizeof name);
    const size_t n = strlen(parent);
    if (car == NULL || snprintf(dir, sizeof dir, "%s%s%s", parent, n > 0 && parent[n - 1] == '/' ? "" : "/", name) >= (int)sizeof dir) {
        set_status(a, "no car was chosen to export");
        snprintf(a->open_error, sizeof a->open_error, "%s", a->status);
        return 0;
    }
    if (!car_export_kit(&a->export_src, a->export_pick, dir, why, sizeof why)) {   /* the kit in the current layout: the migration of the originals makes the same */
        snprintf(a->open_error, sizeof a->open_error, "Could not export %s: %s", car->label, why);
        set_status(a, a->open_error);
        return 0;
    }
    if (!app_open_car(a, dir)) return 0;   /* it says why in open_error, and the files stay where they were made */
    snprintf(a->status, sizeof a->status, "exported %s into %s: made from the game's files, for your own use, do not share", car->label, dir);
    char cut[256];
    if (car_export_cut_names(a->export_pick, cut, sizeof cut) > 0) {   // the card cuts a long colour name: say so, the person would not see it
        const size_t used = strlen(a->status);
        snprintf(a->status + used, sizeof a->status - used, ". Note: %s", cut);
    }
    return 1;
}

/* the car as a job left it (Convert PSD): the lists of textures and masks, and the card (nothing on screen was edited while it ran) */
void app_car_reread(App *a)
{
    CarProject *fresh = malloc(sizeof *fresh);
    char why[APP_MSG], card[CAR_PROJECT_PATH + 16];
    if (fresh == NULL) return;
    if (!car_project_detect(a->dir, fresh, why, sizeof why)) {
        snprintf(a->status + strlen(a->status), sizeof a->status - strlen(a->status), "; the car no longer reads: %s", why);
    } else {
        a->car = *fresh;
    }
    free(fresh);
    snprintf(card, sizeof card, "%s/mod.ini", a->car.root);
    CarEdit next;
    if (!car_edit_modified(&a->edit) && car_edit_open(&next, card, why, sizeof why)) {
        car_edit_free(&a->edit);
        a->edit = next;
    }
    char shown[sizeof a->mask.tex[0].file] = "";   /* the mask on screen: the scan closes it, and it is opened again, by name */
    if (a->mask.sel >= 0 && !mask_edit_modified(&a->mask.me)) snprintf(shown, sizeof shown, "%s", a->mask.tex[a->mask.sel].file);
    app_mask_scan(a);   /* the job may have changed the textures and the masks */
    for (int i = 0; shown[0] != '\0' && i < a->mask.tex_count; ++i) {
        if (strcmp(a->mask.tex[i].file, shown) != 0 || !a->mask.has_mask[i]) continue;
        char status[sizeof a->status];
        snprintf(status, sizeof status, "%s", a->status);   /* what the job said stays */
        app_mask_open(a, i);
        snprintf(a->status, sizeof a->status, "%s", status);
        break;
    }
    const MaskStamp kept = a->cdisk.card;
    const int edits = car_edit_modified(&a->edit);
    app_card_arm(a);
    if (edits) a->cdisk.card = kept;   /* edits kept over a card the job wrote: the next look says «Changed on disk» */
    a->cdisk.serial++;   /* the Model reads the car file again */
}

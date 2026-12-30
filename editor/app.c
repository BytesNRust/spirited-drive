#include "kit_unsaved.h"
#include "app.h"
#include "app_kit_textures.h"
#include "app_drive_settings.h"
#include "app_internal.h"
#include "studio_log.h"
#include "duplicate.h"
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

/* the last component of `dir` without trailing slashes: the id a new project takes */
static void folder_name(const char *dir, char *out, size_t cap)
{
    size_t n = strlen(dir);
    while (n > 1 && dir[n - 1] == '/') --n;
    size_t start = n;
    while (start > 0 && dir[start - 1] != '/') --start;
    const size_t len = n - start < cap - 1 ? n - start : cap - 1;
    memcpy(out, dir + start, len);
    out[len] = '\0';
}

/* The picture and mask panels' data: the project's, not the road's, so a road made again keeps the list and what is chosen in it */
static void drop_art(App *a)
{
    free(a->tmask_rgba);
    a->tmask_rgba = NULL;
    kit_art_free(&a->kart.art);
    free(a->kart.sizes);
    a->kart.sizes = NULL, a->kart.size_count = a->kart.sizes_read = 0;
    free(a->kart.rgba);
    a->kart.rgba = NULL;
    a->kart.scanned = 0;
}

static void drop_road(App *a)
{
    free(a->kit_plan);
    a->kit_plan = NULL;
    free(a->kit_points);
    a->kit_points = NULL;
    if (a->kit_scenery != NULL) kit_scenery_close(a->kit_scenery);
    free(a->kit_scenery);
    a->kit_scenery = NULL;
    if (a->kit_road != NULL) kit_road_history_free(a->kit_road);
    free(a->kit_road);
    a->kit_road = NULL;
    free(a->nodes);
    free(a->flags);
    free(a->node_class);
    a->node_class = NULL;
    a->nodes = NULL;
    a->flags = NULL;
    a->node_count = 0;
    a->road_made = 0;
    free(a->node_dist);
    free(a->point_dist);
    free(a->point_turn);
    free(a->point_width);
    free(a->point_bank);
    a->node_dist = a->point_dist = a->point_turn = a->point_width = a->point_bank = NULL;
    free(a->point_sides);
    a->point_sides = NULL;
    a->point_count = 0;
    a->node_for = -2;   // what the Node window shows is taken again from the selected point once the road is made again
    free(a->problems);
    a->problems = NULL;
    a->problem_count = 0;
    a->summary_count = 0;
    a->stage_short = 0;
    a->stage_text[0] = '\0';
}

void app_begin(App *a, const char *game, const char *user, const char *generic_art)
{
    memset(a, 0, sizeof *a);
    snprintf(a->game, sizeof a->game, "%s", game);
    snprintf(a->user, sizeof a->user, "%s", user);
    if (user[0] != '\0') car_race_set_player(user);   /* the interactive test drives show the game as this player set it up; a start without --user keeps the game's own folder main.c found (every project open, new or close begins again) */
    snprintf(a->generic, sizeof a->generic, "%s", generic_art != NULL ? generic_art : "");
    a->selected = a->scenery_sel = -1;
    sel_init(&a->sel);
    a->node = a->node_for = -1;
    a->race_look = car_race_look_default();
    a->dash.cur = -1;
    install_job_init(&a->install);
    psd_job_init(&a->psd);
    a->export_pick = -1;
    a->tweak_pick = -1;
    a->preview_paint = -1;
    a->photo_view_open = 0;   /* the large photo belongs to the car that took it */
    a->night = night_settings_default();
    a->race.run.fd = -1;   /* no output pipe: a zero is a descriptor (stdin) */
    install_job_init(&a->race.install);
    a->light.photo.run.fd = -1;
}

// what a track's Problems panel shows (panels.cpp): Build's refusal, a stage too short and the red rows are red; the other rows and notes amber
int track_problem_total(App *a, int *red)
{
    const int lines = (app_road_refusal(a) != NULL) + a->stage_short;
    char note[APP_MSG];
    int notes = 0;
    notes += app_tarmac_art_note(a, note, sizeof note) != 0;
    notes += app_lane_width_note(a, note, sizeof note) != 0;
    notes += app_barrier_custom_note(a, note, sizeof note) != 0;
    notes += app_scenery_road_note(a, note, sizeof note) != 0;
    const int refused = app_scenery_note(a, note, sizeof note) != 0;   /* an object Build refuses */
    *red = lines + refused;
    for (int i = 0; i < a->problem_count; ++i) *red += a->problems[i].red;
    return a->problem_count + lines + notes + refused;
}

void app_keep_built_zip(App *a, const char *id)
{
    struct stat st;
    if (snprintf(a->zip, sizeof a->zip, "%s/build/%s.zip", a->dir, id) >= (int)sizeof a->zip || stat(a->zip, &st) != 0) a->zip[0] = '\0';
}

/* a track's check is live: what it shows is recorded when the track is opened or saved (library.h reads it: Valid) */
void app_record_track_check(App *a)
{
    int red = 0;
    if (a->kind == APP_KIND_TRACK) library_check_save(a->dir, track_problem_total(a, &red), (long)time(NULL));
}

int app_open(App *a, const char *dir, const char *game, const char *user, const char *generic_art)
{
    app_begin(a, game, user, generic_art);
    snprintf(a->dir, sizeof a->dir, "%s", dir);
    char id[MOD_INI_ID_MAX + 1], why[APP_MSG];
    folder_name(dir, id, sizeof id);
    if (!project_create(dir, id, generic_art, why, sizeof why) || !project_open(dir, &a->project, &a->trace, why, sizeof why)) {
        set_status(a, why);
        return 0;
    }
    if (project_art_refresh(dir, generic_art, PROJECT_OLD_ARTS, a->art_note, sizeof a->art_note)) fprintf(stderr, "%s (%s)\n", a->art_note, dir);
    a->art_generic = project_art_is_generic(dir, generic_art);
    a->kind = APP_KIND_TRACK;
    a->saved_project = a->project;
    if (!track_undo_open(&a->track_undo, &a->project, &a->trace)) {
        set_status(a, "out of memory for undo");
        return 0;
    }
    a->dirty = 1;
    app_recompute(a);
    view_fit(&a->view, a->trace.points, a->trace.count, 960, 600);
    set_status(a, "opened: arrows and keys are listed at the bottom");
    app_keep_built_zip(a, a->project.id);
    app_record_track_check(a);
    return 1;
}

/* the car at `dir` as the project of `a`, which has nothing open (app_begin) */
static void build_unbuilt_kit(App *a);

static int car_into(App *a, const char *dir)
{
    char why[APP_MSG];
    if (!car_project_detect(dir, &a->car, why, sizeof why)) {
        set_status(a, why);
        return 0;
    }
    char card[CAR_PROJECT_PATH + 16];
    snprintf(card, sizeof card, "%s/mod.ini", a->car.root);
    if (!a->car.masks_only && !car_edit_open(&a->edit, card, why, sizeof why)) {   /* a masks project has no card */
        set_status(a, why);
        return 0;
    }
    snprintf(a->dir, sizeof a->dir, "%s", a->car.root);
    a->kind = APP_KIND_CAR;
    static unsigned cars_opened;
    a->opened = ++cars_opened;
    a->race_track = car_race_default_track(car_race_original_of(&a->car));
    a->race_mod[0] = '\0';
    a->mask.opacity = 0;
    a->preview_paint = -1;
    a->photo_view_open = 0;   /* the large photo belongs to the car that took it */
    a->night = night_settings_default();
    app_mask_scan(a);
    app_card_arm(a);
    const ExportCar *own = app_car_is_original(a) ? car_race_original_of(&a->car) : NULL;
    set_status(a, a->car.masks_only ? "opened: a masks project (made from the game's files: for your own use, do not share)"
                  : own != NULL && own->kind != EXPORT_DRIVABLE ? "opened: edit the masks; the Tweak panel applies them to the game repo (a traffic or police car has no card or colors)"
                  : "opened: edit the card and the colors; Save writes mod.ini only");
    return 1;
}

static int open_any(App *a, const char *dir, const char *game, const char *user, const char *generic_art);

int app_open_any(App *a, const char *dir, const char *game, const char *user, const char *generic_art)
{
    studio_log_action("open", dir);
    const int ok = open_any(a, dir, game, user, generic_art);
    return studio_log_result("open", ok, a->status);
}

static int open_any(App *a, const char *dir, const char *game, const char *user, const char *generic_art)
{
    char mod[MOD_INI_ID_MAX + 1];
    if (installed_mod_of(dir, "", mod, sizeof mod)) {   /* an installed mod is no project: nothing is opened and nothing is written in it (no project.ini, trace.json, mod.ini) */
        app_begin(a, game, user, generic_art);
        snprintf(a->status, sizeof a->status, INSTALLED_MOD_REFUSAL, mod);
        snprintf(a->open_error, sizeof a->open_error, "%s", a->status);
        return 0;
    }
    if (aw6_project_present(dir)) {
        app_begin(a, game, user, generic_art);
        return app_import_into(a, dir);
    }
    if (track_kit_present(dir)) {
        app_begin(a, game, user, generic_art);
        return app_kit_into(a, dir);
    }
    if (!recent_is_project(dir) && car_project_present(dir)) {
        app_begin(a, game, user, generic_art);
        const int opened = car_into(a, dir);
        if (opened) build_unbuilt_kit(a);
        return opened;
    }
    return app_open(a, dir, game, user, generic_art);
}

void app_free(App *a)
{
    app_live_stop(a);
    app_mask_look_free(a);
    app_job_wait(&a->create.job);
    app_job_wait(&a->opening.job);
    if (a->opening.next != NULL) {
        app_free(a->opening.next);
        free(a->opening.next);
        a->opening.next = NULL;
    }
    app_job_wait(&a->build_job);
    a->build_again = NULL;
    app_zip_close(a);
    app_compare_clear(a);
    app_light_free(a);
    app_ab_close(a);
    car_race_free(&a->race);
    sheet_free(&a->sheet);
    for (int i = 0; i < DASH_PHOTOS; i++) free(a->dash.photo[i].rgba);
    install_job_free(&a->install);
    psd_job_free(&a->psd);
    app_drive_settings_close();
    car_build_job_free(&a->car_build);
    car_edit_free(&a->edit);
    car_handling_free(a->handling);
    mask_edit_free(&a->mask.me);
    track_undo_free(&a->track_undo);
    track_tex_close(a->scenery_art);
    sel_free(&a->sel);
    free(a->rotate_from);
    a->rotate_from = NULL, a->rotate_from_count = 0;
    free(a->clip_points), free(a->clip_keys);
    a->clip_points = NULL, a->clip_keys = NULL, a->clip_count = a->clip_key_count = 0;
    free(a->trace.points);
    free(a->trace.keys);
    free(a->trace.scenery);
    drop_art(a);
    drop_road(a);
    a->trace.points = NULL;
    a->trace.keys = NULL;
    a->trace.scenery = NULL;
    a->trace.count = a->trace.key_count = a->trace.key_cap = a->trace.scenery_count = 0;
}

/* the node nearest control point `i`: by its distance along the curve over the road's (equal, to a few centimetres) node spacing */
int app_nearest_node(const App *a, int i)
{
    if (a->node_count < 2 || a->point_dist == NULL || i < 0 || i >= a->point_count) return 0;
    const double step = a->node_dist != NULL ? a->node_dist[a->node_count - 1] / (a->node_count - 1) : 0;
    const int node = step > 0 ? (int)lround(a->point_dist[i] / step) : 0;
    return node < 0 ? 0 : node >= a->node_count ? a->node_count - 1 : node;
}

void app_recompute(App *a)
{
    if (!a->dirty) return;
    a->dirty = 0;
    drop_road(a);
    a->length = track_trace_length(a->trace.points, a->trace.count);
    a->stage_short = 0;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    a->road_text[0] = a->build_text[0] = '\0';
    if (!(a->trace.closed ? track_trace_ring_nodes_keyed : track_trace_nodes_keyed)(a->trace.points, a->trace.count, a->trace.width, a->trace.keys,
                                                                                   a->trace.key_count, &a->nodes, &a->node_count, &err)) {
        snprintf(a->road_text, sizeof a->road_text, "%s", err.message);
        return;
    }
    a->flags = calloc((size_t)a->node_count, sizeof *a->flags);
    if (a->flags == NULL) {
        drop_road(a);
        snprintf(a->road_text, sizeof a->road_text, "out of memory");
        return;
    }
    a->road_made = 1;
    if (build_road_check(a->nodes, a->node_count, a->trace.closed, a->build_text, sizeof a->build_text)) a->build_text[0] = '\0';
    if (!a->trace.closed) a->stage_short = track_trace_stage_short_at(a->node_count, atoi(a->project.start), atoi(a->project.run_off), a->stage_text, sizeof a->stage_text);
    track_trace_flags(a->nodes, a->node_count, a->flags);
    a->node_dist = calloc((size_t)a->node_count, sizeof *a->node_dist);
    a->point_dist = calloc((size_t)a->trace.count, sizeof *a->point_dist);
    a->point_turn = calloc((size_t)a->trace.count, sizeof *a->point_turn);
    a->point_width = calloc((size_t)a->trace.count, sizeof *a->point_width);
    a->point_sides = calloc((size_t)a->trace.count, sizeof *a->point_sides);
    a->point_bank = calloc((size_t)a->trace.count, sizeof *a->point_bank);
    if (a->node_dist != NULL && a->point_dist != NULL && a->point_turn != NULL && a->point_width != NULL && a->point_sides != NULL && a->point_bank != NULL) {
        a->point_count = a->trace.count;
        track_trace_distances(a->nodes, a->node_count, a->node_dist);
        if (a->trace.closed) a->length = a->node_dist[a->node_count - 1];   /* the loop, the way back to point 0 with it */
        track_trace_point_distances(a->trace.points, a->trace.count, a->point_dist);
        track_trace_point_widths(a->trace.points, a->trace.count, a->trace.width, a->trace.keys, a->trace.key_count, a->point_width);
        track_trace_point_sides(a->trace.points, a->trace.count, a->trace.keys, a->trace.key_count, a->point_sides);
        track_trace_point_banks(a->trace.points, a->trace.count, a->trace.keys, a->trace.key_count, a->point_bank);
        for (int i = 0; i < a->trace.count; ++i) a->point_turn[i] = track_trace_signed_turn(a->nodes, app_nearest_node(a, i));
    } else {   // no memory for the figures: the road is as made, without them
        free(a->node_dist);
        free(a->point_dist);
        free(a->point_turn);
        free(a->point_width);
        free(a->point_bank);
        a->node_dist = a->point_dist = a->point_turn = a->point_width = a->point_bank = NULL;
        free(a->point_sides);
        a->point_sides = NULL;
    }
    a->summary_count = track_trace_summary(a->flags, a->node_count, a->summary);
    a->problem_count = track_trace_problems(a->nodes, a->node_count, a->flags, NULL, 0);
    if (a->problem_count > 0) {
        a->problems = calloc((size_t)a->problem_count, sizeof *a->problems);
        if (a->problems != NULL) track_trace_problems(a->nodes, a->node_count, a->flags, a->problems, a->problem_count);
        else a->problem_count = 0;
    }
}

const char *app_road_refusal(const App *a)
{
    if (a->road_text[0] != '\0') return a->road_text;
    for (int i = 0; i < a->problem_count; ++i)
        if (a->problems[i].red) return NULL;   /* Build stops at a red node first: Problems' row names it */
    return a->build_text[0] != '\0' ? a->build_text : NULL;
}

void app_sync_selection(App *a)
{
    if (a->selected != a->node_for) {
        a->node_for = a->selected;
        a->node = a->selected >= 0 && a->road_made && a->point_dist != NULL && a->selected < a->point_count ? app_nearest_node(a, a->selected) : -1;
    }
    if (a->node >= a->node_count || !a->road_made) a->node = a->road_made && a->node_count > 0 ? a->node_count - 1 : -1;
}

void app_select_node(App *a, int node)
{
    if (!a->road_made || node < 0 || node >= a->node_count) return;
    const double nx = a->nodes[node].position[0] / 65536.0, nz = a->nodes[node].position[2] / 65536.0;
    int best = 0;
    double best_d = HUGE_VAL;
    for (int i = 0; i < a->trace.count; ++i) {
        const double d = hypot(a->trace.points[i].x - nx, a->trace.points[i].z - nz);
        if (d < best_d) best_d = d, best = i;
    }
    a->selected = a->node_for = best;
    a->scenery_sel = -1;
    a->node = node;
}

void app_title(const App *a, char *out, size_t cap)
{
    const char *const engine = !a->light.open || a->light.engine == 0 ? "" : a->light.engine == 2 ? " [new light engine]" : " [old light engine]";
    const char *name = a->kind == APP_KIND_TRACK ? a->project.id : a->kind == APP_KIND_CAR ? (a->car.info.id[0] != '\0' ? a->car.info.id : a->car.folder) : a->kind == APP_KIND_LIGHT ? "Track light" : a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT ? a->kit_info.id : "";
    if (name[0] == '\0') snprintf(out, cap, "Spirited Drive Studio");
    else snprintf(out, cap, "Spirited Drive Studio \xe2\x80\x94 %s%s%s", name, app_modified(a) ? " *" : "", engine);
}

void app_track_commit(App *a)
{
    if (a->kind == APP_KIND_TRACK) track_undo_commit(&a->track_undo, &a->project, &a->trace);
}

int app_track_undo(App *a, int redo)
{
    if (a->kind != APP_KIND_TRACK) return 0;
    const uint64_t removed = project_models_removed(&a->project);
    if (!(redo ? track_undo_redo : track_undo_undo)(&a->track_undo, &a->project, &a->trace)) return 0;
    if (removed != project_models_removed(&a->project)) app_track_pictures_changed(a);
    if (a->selected >= a->trace.count) a->selected = a->trace.count - 1;
    a->dirty = 1;
    app_recompute(a);
    set_status(a, redo ? "redone" : "undone");
    return 1;
}

int app_modified(const App *a)
{
    if (a->kind == APP_KIND_CAR) return car_edit_modified(&a->edit);
    if (a->kind == APP_KIND_LIGHT) return light_track_session_dirty(&a->light.session);
    if (a->kind == APP_KIND_IMPORT) return a->aw6_edited;
    if (a->kind == APP_KIND_KIT) return kit_unsaved_pending(a->dir) || (app_light_here(a) && light_track_session_dirty(&a->light.session));
    if (a->kind != APP_KIND_TRACK) return 0;
    return track_undo_modified(&a->track_undo, &a->project, &a->trace) || (app_light_here(a) && light_track_session_dirty(&a->light.session));
}

void app_ask(App *a, AppAction act, const char *path)
{
    if (act == APP_ACT_NONE) return;
    static const char *const ASKED[] = { "none", "quit", "new", "open", "open recent", "new project", "open folder", "open car", "open car folder", "track light", "choose light folder", "light folder", "main menu" };
    const char *const what = (size_t)act < sizeof ASKED / sizeof *ASKED ? ASKED[act] : NULL;   /* the rest are file pickers */
    if (what != NULL) studio_log_action(what, path);
    if (a->confirm != APP_ACT_NONE || a->go != APP_ACT_NONE) {
        if (what != NULL) studio_log_result(what, 0, "another question is waiting for its answer");
        return;
    }
    if (install_job_busy(&a->install)) {   /* the game's installer is writing the player folder: nothing else until it ends */
        set_status(a, "An install is running: wait for it to end");
        if (what != NULL) studio_log_result(what, 0, a->status);
        return;
    }
    if (car_race_busy(&a->race)) {   /* the game is running on this project's masks: nothing else until it ends */
        set_status(a, "A race is running: wait for it to end, or press Stop");
        if (what != NULL) studio_log_result(what, 0, a->status);
        return;
    }
    const int gives = act == APP_ACT_NEW_AT || act == APP_ACT_OPEN_AT || act == APP_ACT_OPEN_CAR_AT || act == APP_ACT_LIGHT_AT;
    const int answered = gives && a->discard_accepted;   /* the question was answered before the picker: Save or Discard stands for the open it gave */
    if (gives) a->discard_accepted = 0;
    if ((app_modified(a) || act == APP_ACT_QUIT) && !answered) {   /* leaving Studio is asked every time, the rest only with something unsaved */
        a->confirm = act;
        snprintf(a->confirm_path, sizeof a->confirm_path, "%s", path != NULL ? path : "");
    } else {
        a->go = act;
        snprintf(a->go_path, sizeof a->go_path, "%s", path != NULL ? path : "");
    }
}

void app_answer(App *a, int answer)
{
    if (a->confirm == APP_ACT_NONE) return;
    studio_log_action(answer == APP_ANSWER_SAVE ? "answer: save" : answer == APP_ANSWER_DISCARD ? "answer: discard" : "answer: cancel", "");
    if (answer == APP_ANSWER_SAVE && !app_save(a)) return;   // it stays waiting: the status says why
    if (answer == APP_ANSWER_DISCARD && a->kind == APP_KIND_KIT && !kit_unsaved_discard(a->dir)) {
        snprintf(a->status, sizeof a->status, "discard: a file cannot be written back");
        return;
    }
    if (answer == APP_ANSWER_SAVE || answer == APP_ANSWER_DISCARD) {
        a->go = a->confirm;
        memcpy(a->go_path, a->confirm_path, sizeof a->go_path);
        a->discard_accepted = a->confirm == APP_ACT_NEW || a->confirm == APP_ACT_OPEN || a->confirm == APP_ACT_OPEN_CAR
                              || a->confirm == APP_ACT_LIGHT_PICK;   /* a folder picker follows: the open it gives is not asked about again */
    }
    a->confirm = APP_ACT_NONE;
}

void app_pick_cancelled(App *a)
{
    a->discard_accepted = 0;
    a->new_circuit = 0;
}

/* puts the open project first in the recent list, by its real path (a relative one or one with a slash at its end would be another entry, and
 * greyed from another folder), and keeps the list */
static void remember(App *a)
{
    if (a->kind == APP_KIND_NONE) return;
    const int kind = a->kind == APP_KIND_CAR ? RECENT_CAR : RECENT_TRACK;
    char real[PATH_MAX];
    if (realpath(a->dir, real) != NULL) recent_push(&a->recent, real, kind);
    else recent_push(&a->recent, a->dir, kind);
    if (a->recent_file[0] != '\0') recent_save(&a->recent, a->recent_file);
}

void app_recent_remove(App *a, int index)
{
    recent_remove(&a->recent, index);
    if (a->recent_file[0] != '\0') recent_save(&a->recent, a->recent_file);
}

void app_recent_clear(App *a, int kind)
{
    recent_clear(&a->recent, kind, a->workspace);
    if (a->recent_file[0] != '\0') recent_save(&a->recent, a->recent_file);
}

void app_carry_window(App *to, const App *from)
{
    to->recent = from->recent;
    memcpy(to->recent_file, from->recent_file, sizeof to->recent_file);
    memcpy(to->workspace, from->workspace, sizeof to->workspace);
    memcpy(to->workspace_default, from->workspace_default, sizeof to->workspace_default);
    to->workspace_put_aside = from->workspace_put_aside;
    memcpy(to->workspace_file, from->workspace_file, sizeof to->workspace_file);
    to->workspace_list = from->workspace_list;
    to->developer = from->developer;   /* Settings' choice: it is the window's, not the project's */
    memcpy(to->game_tried, from->game_tried, sizeof to->game_tried);   /* what the game lookup found stays with the window, not with a project */
    memcpy(to->game_memo, from->game_memo, sizeof to->game_memo);
    memcpy(to->source, from->source, sizeof to->source);
    memcpy(to->cd_auto, from->cd_auto, sizeof to->cd_auto);
    to->cd_given = from->cd_given;
    to->cd_found = from->cd_found;
    to->cd_put_aside = from->cd_put_aside;
    to->export_src = from->export_src;   /* so does where the game's files are */
    to->export_pick = from->export_pick;
    to->tweak_list = from->tweak_list;   /* the main menu comes back on the list the tweak was opened from */
    to->drive_pick = from->drive_pick;   /* the editor's setting, not the project's */
    to->handling_noticed = from->handling_noticed;   /* said once a session */
    memcpy(to->light_dir, from->original_dir[0] != '\0' ? from->data_dir : from->light_dir, sizeof to->light_dir);   /* an original track's own light folder stays with it */
    memcpy(to->data_dir, from->data_dir, sizeof to->data_dir);
    to->data_dir_ok = from->data_dir_ok;
    memcpy(to->repo_arg, from->repo_arg, sizeof to->repo_arg);
    memcpy(to->repo_cfg, from->repo_cfg, sizeof to->repo_cfg);
    memcpy(to->art_dir, from->art_dir, sizeof to->art_dir);
    memcpy(to->psd_root, from->psd_root, sizeof to->psd_root);
}

/* a kit with no car file yet is built, in a thread, as it opens: the car file is the build's (a masks project has its own) */
static void build_unbuilt_kit(App *a)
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

/* the project at `dir` into `next`, which is all this writes: it runs in the open's thread too */
static int open_read(App *next, const App *a, const char *dir, AppKind kind)
{
    const char *const generic = a->generic[0] != '\0' ? a->generic : NULL;
    if (kind == APP_KIND_LIGHT) return app_original_read(next, a, dir);   /* an original track's folder: its Track light window */
    if (kind == APP_KIND_CAR) {
        app_begin(next, a->game, a->user, generic);
        return car_into(next, dir);
    }
    if (aw6_project_present(dir)) {
        app_begin(next, a->game, a->user, generic);
        return app_import_into(next, dir);
    }
    if (track_kit_present(dir)) {
        app_begin(next, a->game, a->user, generic);
        return app_kit_into(next, dir);
    }
    return app_open(next, dir, a->game, a->user, generic);
}

/* what open_read made takes `a`'s place, or `a` says why it could not; `next` is freed */
static int open_take(App *a, App *next, int opened)
{
    if (!opened) {
        studio_log_result("open", 0, next->status);
        set_status(a, next->status);
        snprintf(a->open_error, sizeof a->open_error, "%s", next->status);
        app_free(next);
        free(next);
        return 0;
    }
    if (next->kind == APP_KIND_LIGHT) {
        app_original_take(a, next);
        return studio_log_result("open", 1, a->status);
    }
    app_carry_window(next, a);
    app_free(a);
    *a = *next;   // the new project's arrays belong to `a` now
    free(next);
    a->fit_pending = 1;
    remember(a);
    studio_log_result("open", 1, a->status);
    build_unbuilt_kit(a);
    return 1;
}

static void open_work(void *arg)
{
    App *a = arg;
    app_job_slow();
    a->opening.ok = open_read(a->opening.next, a, a->opening.dir, (AppKind)a->opening.kind);
}

static int open_in(App *a, const char *dir, AppKind kind)
{
    char mod[MOD_INI_ID_MAX + 1];
    if (installed_mod_of(dir, a->workspace, mod, sizeof mod)) {
        snprintf(a->status, sizeof a->status, INSTALLED_MOD_REFUSAL, mod);
        snprintf(a->open_error, sizeof a->open_error, "%s", a->status);
        return studio_log_result("open", 0, a->status);
    }
    if (a->opening.busy) return 0;
    App *next = calloc(1, sizeof *next);
    if (next == NULL) {
        set_status(a, "out of memory");
        return 0;
    }
    if (a->opening.async) {
        snprintf(a->opening.dir, sizeof a->opening.dir, "%s", dir);
        a->opening.kind = (int)kind;
        a->opening.next = next;
        if (app_job_start(&a->opening.job, open_work, a)) return a->opening.busy = 1;
        a->opening.next = NULL;   /* no thread: here and now */
    }
    return open_take(a, next, open_read(next, a, dir, kind));
}

static void duplicate_work(void *arg)
{
    App *a = arg;
    app_job_slow();
    a->opening.ok = project_duplicate(a->opening.dir, a->opening.copy, sizeof a->opening.copy, a->opening.copy_why, sizeof a->opening.copy_why);
}

void app_duplicate_start(App *a, const char *dir)
{
    if (a->opening.busy) return;
    snprintf(a->opening.dir, sizeof a->opening.dir, "%s", dir);
    a->opening.copying = a->opening.busy = 1;
    if (app_job_start(&a->opening.job, duplicate_work, a)) return;
    duplicate_work(a);   /* no thread: here and now */
}

int app_open_poll(App *a)
{
    if (!a->opening.busy) return 0;
    if (app_job_running(&a->opening.job)) return 1;
    if (a->opening.copying) {
        a->opening.copying = a->opening.busy = 0;
        a->opening.copied = 1;
        return 0;
    }
    App *const next = a->opening.next;
    int (*const then)(App *, const char *) = a->opening.then;
    char said[sizeof a->opening.said];
    snprintf(said, sizeof said, "%s", a->opening.said);
    a->opening.next = NULL;   /* open_take frees `a` as it was, and this with it */
    a->opening.then = NULL;
    a->opening.busy = 0;
    if (open_take(a, next, a->opening.ok) && then != NULL) then(a, said);
    return 0;
}

const char *app_open_wait(const App *a)
{
    return !a->opening.busy ? NULL : a->opening.copying ? "Duplicating..." : "Opening...";
}

AppRoom app_room(const App *a)
{
    return a->kind == APP_KIND_CAR ? APP_ROOM_CARS : a->kind == APP_KIND_NONE ? APP_ROOM_HUB : APP_ROOM_TRACKS;
}

int app_close_project(App *a)
{
    studio_log_action("close", a->dir);
    App *next = calloc(1, sizeof *next);
    if (next == NULL) {
        set_status(a, "out of memory");
        return studio_log_result("close", 0, a->status);
    }
    app_begin(next, a->game, a->user, a->generic[0] != '\0' ? a->generic : NULL);
    app_carry_window(next, a);
    app_free(a);
    *a = *next;
    free(next);
    app_workspace_refresh(a);   /* what came into the workspace while the project was open (the window's list is from before) */
    return studio_log_result("close", 1, "");
}

int app_open_project(App *a, const char *dir)
{
    studio_log_action("open", dir);
    char mod[MOD_INI_ID_MAX + 1];
    if (installed_mod_of(dir, a->workspace, mod, sizeof mod)) {   /* not "use New to start one there": New would write a project inside the mod */
        snprintf(a->status, sizeof a->status, INSTALLED_MOD_REFUSAL, mod);
        snprintf(a->open_error, sizeof a->open_error, "%s", a->status);
        return studio_log_result("open", 0, a->status);
    }
    if (original_track_present(dir)) return open_in(a, dir, APP_KIND_LIGHT);
    if (!recent_is_project(dir) && !track_kit_present(dir)) {
        set_status(a, "that folder holds no project (no project.ini): use New to start one there");
        snprintf(a->open_error, sizeof a->open_error, "%s", a->status);
        return studio_log_result("open", 0, a->status);
    }
    return open_in(a, dir, APP_KIND_TRACK);
}

int app_open_car(App *a, const char *dir)
{
    studio_log_action("open", dir);
    return open_in(a, dir, APP_KIND_CAR);
}

int app_open_recent(App *a, const char *dir)
{
    for (int i = 0; i < a->recent.count; ++i)
        if (strcmp(a->recent.dir[i], dir) == 0 && a->recent.kind[i] == RECENT_CAR) return app_open_car(a, dir);
    return app_open_project(a, dir);
}

int app_new_project(App *a, const char *dir)
{
    studio_log_action("new", dir);
    if (recent_is_project(dir) || track_kit_present(dir)) {
        set_status(a, "that folder already holds a project: use Open");
        snprintf(a->open_error, sizeof a->open_error, "%s", a->status);
        return studio_log_result("open", 0, a->status);
    }
    const int circuit = a->new_circuit;
    a->new_circuit = 0;
    if (circuit) {   /* the loop written first: the open below keeps the files that are there */
        char id[MOD_INI_ID_MAX + 1], why[APP_MSG];
        folder_name(dir, id, sizeof id);
        char road[APP_PATH + 16];
        snprintf(road, sizeof road, "%s/trace.json", dir);
        struct stat st;
        const int had_road = stat(road, &st) == 0;   /* a road already there stays, as a stage's does */
        if (!project_create(dir, id, a->generic[0] != '\0' ? a->generic : NULL, why, sizeof why) || (!had_road && !project_save_loop(dir, why, sizeof why))) {
            set_status(a, why);
            snprintf(a->open_error, sizeof a->open_error, "%s", why);
            return studio_log_result("open", 0, a->status);
        }
    }
    return open_in(a, dir, APP_KIND_TRACK);
}

void app_keep_recent(App *a, const char *file)
{
    snprintf(a->recent_file, sizeof a->recent_file, "%s", file != NULL ? file : "");
    recent_load(&a->recent, a->recent_file);
    remember(a);
}

int app_node_count(const App *a)
{
    return a->road_made ? a->node_count : 4 * track_trace_segments(a->length) + 1;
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

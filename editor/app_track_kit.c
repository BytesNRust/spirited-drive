/* See app.h: whole clones of a CD track, kept as track kits (track_kit_project.h). */
#include "app_kit_track_psd.h"
#include "kit_track_psd.h"
#include "kit_unsaved.h"
#include "app.h"
#include "aw6_import.h"
#include "build.h"

#include "formats/mod_ini.h"
#include "formats/png.h"
#include "formats/track_piece.h"
#include "formats/validate.h"
#include "kit_art.h"
#include "kit_reshape.h"
#include "project_art.h"
#include "studio/car_kit.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"
#include "track_masks.h"
#include "track_kit_project.h"
#include "wizard.h"
#include "library.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int app_new_track_kit(App *a, const char *from, const char *name, const char *id)
{
    char made[MOD_INI_ID_MAX + 1], tracks[APP_PATH], text[APP_MSG];
    text[0] = '\0';
    if (a->workspace[0] == '\0') snprintf(text, sizeof text, "no workspace: the track is made in the workspace's tracks/ folder");
    else if (from == NULL) snprintf(text, sizeof text, "choose the original track");
    else if (a->export_src.cd[0] == '\0') snprintf(text, sizeof text, "the game's files were not found (start the editor with --cd DIR)");
    else {
        if (id == NULL || id[0] == '\0') id = name != NULL && workspace_id_from_name(name, made, sizeof made, MOD_INI_ID_MAX) ? made : "";
        if (snprintf(tracks, sizeof tracks, "%s/tracks", a->workspace) >= (int)sizeof tracks) snprintf(text, sizeof text, "the workspace's path is too long");
        else (void)app_workspace_ready(a, text, sizeof text);
    }
    if (text[0] != '\0') {
        snprintf(a->kit_error, sizeof a->kit_error, "%s", text);
        snprintf(a->status, sizeof a->status, "%s", text);
        return 0;
    }
    AppCreate *const c = &a->create;
    snprintf(c->cd, sizeof c->cd, "%s", a->export_src.cd);
    snprintf(c->port, sizeof c->port, "%s", a->data_dir[0] != '\0' ? a->data_dir : a->export_src.cd);
    snprintf(c->into, sizeof c->into, "%s", tracks);
    snprintf(c->source, sizeof c->source, "%s", from);
    snprintf(c->name, sizeof c->name, "%s", name != NULL ? name : "");
    snprintf(c->id, sizeof c->id, "%s", id);
    return app_create_run(a, APP_CREATE_KIT);
}

/* dir/mod.ini into a->kit_info: 0 with why in the status */
static int read_card(App *a, const char *dir)
{
    char path[APP_PATH], why[160];
    size_t n = 0;
    FILE *f = snprintf(path, sizeof path, "%s/mod.ini", dir) < (int)sizeof path ? fopen(path, "rb") : NULL;
    char card[MOD_INI_MAX_SIZE];
    if (f != NULL) n = fread(card, 1, sizeof card, f), fclose(f);
    if (f == NULL || !mod_ini_parse((const uint8_t *)card, n, &a->kit_info, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "mod.ini: %s", f == NULL ? "cannot read it" : why);
        return 0;
    }
    char from[MOD_INI_STEM_MAX + 1];
    a->kit_made_from = car_kit_base(dir, from, sizeof from) ? wizard_whole_name_of(from) : NULL;
    return 1;
}

int app_kit_circuit(const App *a)
{
    TrackPieceSpec spec;
    Report r;
    report_init(&r);
    const int ok = track_piece_spec(&a->kit_info, &spec, &r);
    report_free(&r);
    return ok && spec.kind == TRACK_KIND_CIRCUIT;
}

int app_kit_into(App *a, const char *dir)
{
    if (!read_card(a, dir)) return 0;
    snprintf(a->dir, sizeof a->dir, "%s", dir);
    a->kind = APP_KIND_KIT;
    a->kit_checked = 0, a->kit_check_why[0] = '\0';
    memset(&a->ksky, 0, sizeof a->ksky);
    free(a->kit_plan);
    free(a->kit_points);
    a->kit_points = NULL;
    a->kit_plan = NULL;
    if (a->kit_road != NULL) kit_road_history_free(a->kit_road);
    a->kit_from = a->kit_to = 0;
    a->kit_scenery_stage = 0, a->kit_sel = -1, a->kit_place = 0, a->kit_kind = 0;
    app_keep_built_zip(a, a->kit_info.id);
    snprintf(a->status, sizeof a->status, "opened: a whole track; Drive builds it first");
    return 1;
}

/* the card as it was and as it became, a step of the kit's Undo; without memory for it, the edit stays and there is no step */
static void remember_card(App *a, const char *path, const uint8_t *before, size_t before_size, const char *after, size_t after_size)
{
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return;
    KitRoadStep step = { .path = strdup(path), .before = malloc(before_size ? before_size : 1), .after = malloc(after_size), .before_size = before_size, .after_size = after_size };
    if (step.path == NULL || step.before == NULL || step.after == NULL) {
        free(step.path), free(step.before), free(step.after);
        return;
    }
    memcpy(step.before, before, before_size);
    memcpy(step.after, after, after_size);
    kit_road_remember(a->kit_road, step);
}

/* 1 for the card's version line, spaced as a hand may have written it */
static int is_version_line(const char *p, const char *end)
{
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    if (end - p < 7 || memcmp(p, "version", 7) != 0) return 0;
    for (p += 7; p < end && (*p == ' ' || *p == '\t'); ++p) {}
    return p < end && *p == '=';
}

/* the card with its version= line saying `version`, into `text`; its length, `cap` or more when it does not fit */
static size_t with_version(const uint8_t *card, size_t size, const char *version, char *text, size_t cap)
{
    size_t n = 0;
    for (const char *p = (const char *)card, *const end = p + size; p < end && n < cap;) {
        const char *eol = memchr(p, '\n', (size_t)(end - p));
        const char *next = eol != NULL ? eol + 1 : end;
        if (is_version_line(p, next)) n += (size_t)snprintf(text + n, cap - n, "version=%s\n", version);
        else n += (size_t)snprintf(text + n, cap - n, "%.*s", (int)(next - p), p);
        p = next;
    }
    return n;
}

/* a kept copy of the card says the new version too, or Undo would take the file for one changed outside; without memory it stays, and is refused */
static void reversion(uint8_t **card, size_t *size, const char *version)
{
    char text[MOD_INI_MAX_SIZE];
    const size_t n = with_version(*card, *size, version, text, sizeof text);
    uint8_t *made = n < sizeof text ? malloc(n ? n : 1) : NULL;
    if (made == NULL) return;
    memcpy(made, text, n);
    free(*card);
    *card = made, *size = n;
}

int app_kit_version_set(App *a, const char *version)
{
    char path[APP_PATH], text[MOD_INI_MAX_SIZE], why[160];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    size_t size = 0;
    uint8_t *card = snprintf(path, sizeof path, "%s/mod.ini", a->dir) < (int)sizeof path ? fsio_read_file(path, &size, &err) : NULL;
    if (card == NULL) return snprintf(a->status, sizeof a->status, "mod.ini: %s", err.message), 0;
    const size_t n = with_version(card, size, version, text, sizeof text);
    free(card);
    ModInfo info;
    if (n >= sizeof text || !mod_ini_parse((const uint8_t *)text, n, &info, why, sizeof why))
        return snprintf(a->status, sizeof a->status, "mod.ini: %s", n >= sizeof text ? "the card does not fit" : why), 0;
    if (strcmp(info.version, version) != 0) return snprintf(a->status, sizeof a->status, "mod.ini: it has no version= line to write %s in", version), 0;
    if (!fsio_write_atomic(path, (const uint8_t *)text, n, &err)) return snprintf(a->status, sizeof a->status, "mod.ini: %s", err.message), 0;
    a->kit_info = info;
    for (int i = 0; a->kit_road != NULL && i < a->kit_road->count; ++i) {
        KitRoadStep *s = &a->kit_road->step[i];
        if (strcmp(s->path, path) != 0) continue;
        reversion(&s->before, &s->before_size, version);
        reversion(&s->after, &s->after_size, version);
    }
    return 1;
}

int app_kit_card_set(App *a, const char *key, const char *value, char *why, size_t why_cap)
{
    char path[APP_PATH], text[MOD_INI_MAX_SIZE + 1];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    size_t size = 0, len = 0;
    uint8_t *card = snprintf(path, sizeof path, "%s/mod.ini", a->dir) < (int)sizeof path ? fsio_read_file(path, &size, &err) : NULL;
    if (card == NULL) return snprintf(why, why_cap, "mod.ini: cannot read it"), 0;
    int ok = mod_ini_set((const char *)card, size, key, value, text, sizeof text, &len, NULL, why, why_cap);
    ModInfo info;
    if (ok) ok = mod_ini_parse((const uint8_t *)text, len, &info, why, why_cap);
    if (ok) {   /* the game's own rules for a track's card */
        TrackPieceSpec spec;
        Report r;
        report_init(&r);
        ok = track_piece_spec(&info, &spec, &r);
        if (!ok) snprintf(why, why_cap, "%s", r.count > 0 ? r.item[0].item : "the game refuses the card");
        report_free(&r);
    }
    if (ok && !kit_unsaved_write_atomic(path, (const uint8_t *)text, len, &err)) ok = 0, snprintf(why, why_cap, "mod.ini: %s", err.message);
    if (ok) a->kit_info = info, library_changed();
    if (ok && (len != size || memcmp(text, card, len) != 0)) remember_card(a, path, card, size, text, len);
    free(card);
    return ok;
}

int app_import_into(App *a, const char *dir)
{
    static Aw6Project p;   // big: not on the stack
    char why[APP_MSG] = "";
    if (!aw6_project_open(dir, &p, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "imported track: %s", why);
        return 0;
    }
    snprintf(a->dir, sizeof a->dir, "%s", dir);
    a->kind = APP_KIND_IMPORT;
    a->kit_info = p.card;
    a->aw6_clamped = p.clamped, a->aw6_ring_gap_m = p.ring_gap_m;
    a->aw6_dusk = p.dusk, a->aw6_edited = 0;
    app_keep_built_zip(a, a->kit_info.id);
    snprintf(a->status, sizeof a->status, "opened: an imported track; Drive builds it first");
    return 1;
}

int app_import_save(App *a)
{
    char why[APP_MSG] = "";
    if (!aw6_project_save(a->dir, a->kit_info.name, a->kit_info.description, a->kit_info.times, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "not saved: %s", why);
        return 0;
    }
    a->aw6_edited = 0;
    snprintf(a->status, sizeof a->status, "saved");
    return 1;
}

void app_import_built(App *a)
{
    snprintf(a->zip, sizeof a->zip, "%s/build/%s.zip", a->dir, a->kit_info.id);
    snprintf(a->status, sizeof a->status, "built %s.zip", a->kit_info.id);
    app_drive_refresh(a);
}

int app_import_build(App *a)
{
    char why[APP_MSG] = "", zip[APP_PATH];
    if (a->aw6_edited && !app_import_save(a)) return 0;   /* the package holds the card as the panel shows it */
    if (!aw6_project_build(a->dir, zip, sizeof zip, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "build refused: %s", why);
        return 0;
    }
    app_import_built(a);
    return 1;
}

/* The PNGs of every stage's PSDs, also of the stages the panel is not showing; a PNG painted by hand is carried into its PSD. 0 with `why`; *written how many it wrote. */
static int stage_masks(const char *kit, int *written_all, char *why, size_t why_cap)
{
    static TrackMasks m;   // big: not on the stack; one build at a time
    for (int i = 1; i <= kit_art_stages(kit); ++i) {
        char dir[APP_PATH], step[APP_MSG] = "";
        int written = 0;
        if (snprintf(dir, sizeof dir, "%s/stage%d", kit, i) >= (int)sizeof dir) continue;
        if (!track_masks_scan(dir, NULL, 0, &m, step, sizeof step)) continue;   // the stage has no masks
        if (!track_masks_generate(dir, &m, &written, step, sizeof step)) {
            snprintf(why, why_cap, "stage %d masks: %s", i, step);
            return 0;
        }
        *written_all += written;
    }
    return 1;
}

/* the plan on show read again, the view as it was */
// the points of the plan's stage, again: after the plan is read, so that no frame reads the disk
static void points_read(App *a)
{
    char why[APP_MSG] = "";
    if (a->kit_points == NULL && (a->kit_points = calloc(1, sizeof *a->kit_points)) == NULL) return;
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0 || a->kind != APP_KIND_KIT || !kit_points_load(a->dir, a->kit_plan->stage, a->kit_points, why, sizeof why))
        a->kit_points->count = 0;
    if (why[0] != '\0') snprintf(a->status, sizeof a->status, "points: %s", why);
    if (a->kit_point_sel >= a->kit_points->count) a->kit_point_sel = -1;
}

static void plan_reread(App *a)
{
    char why[APP_MSG] = "";
    a->kit_scenery_stage = 0;
    library_changed();   // every road or object write ends here
    if (a->kit_plan != NULL && a->kit_plan->nodes > 0) kit_plan_load(a->dir, a->kit_plan->stage, a->kit_plan, why, sizeof why);
    points_read(a);
}

int app_kit_road_set(App *a, KitRoadField field, int value)
{
    static const char *const NAME[KIT_ROAD_FIELDS] = { "left wall", "right wall", "left shoulder", "right shoulder", "left lanes", "right lanes", "left wall kind",
                                                        "right wall kind", "left ground", "right ground", "road property", "left fence", "right fence", "low fence",
                                                        "fence picture", "computer speed limit", "police chase speed", "computer speed cap", "right texture 1", "right texture 2",
                                                        "right texture 3", "right texture 4", "right texture 5", "left texture 1", "left texture 2", "left texture 3",
                                                        "left texture 4", "left texture 5" };
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    if (!kit_road_set(a->dir, a->kit_plan->stage, field, a->kit_from, a->kit_to, value, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    char shown[24];
    if (field >= KIT_ROAD_TEXTURE) kit_road_texture_name(value, shown, sizeof shown);
    else if (field < KIT_ROAD_LEFT_LANES) snprintf(shown, sizeof shown, "%.3f m", value * KIT_ROAD_UNIT);
    else snprintf(shown, sizeof shown, "%d", value);
    const int span = kit_road_span(field);   /* a segment's field reaches the whole segments the stretch touches */
    snprintf(a->status, sizeof a->status, "nodes %d to %d: %s %s; a changed road starts its records anew", a->kit_from / span * span, a->kit_to / span * span + span - 1,
             NAME[field], shown);
    plan_reread(a);
    return 1;
}

int app_kit_reshape_drag(App *a, int first, int at, int last, double dx, double dz)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    if (!kit_reshape_drag(a->dir, a->kit_plan->stage, first, at, last, dx, dz, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "nodes %d to %d reshaped, node %d moved %.1f m; a changed road starts its records anew", first, last, at, hypot(dx, dz));
    plan_reread(a);
    return 1;
}

// the history, made with the first edit; NULL with no road on show or no memory
static KitRoadHistory *road_history(App *a)
{
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0 || a->kit_points == NULL) return NULL;
    if (a->kit_road == NULL) a->kit_road = calloc(1, sizeof *a->kit_road);
    return a->kit_road;
}

int app_kit_point_move(App *a, int i, double dx, double dz)
{
    char why[APP_MSG] = "";
    if (road_history(a) == NULL) return 0;
    if (!kit_points_move(a->dir, a->kit_plan->stage, i, dx, dz, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "point %d moved %.1f m; a changed road starts its records anew", i, hypot(dx, dz));
    plan_reread(a);
    return 1;
}

int app_kit_point_shape(App *a, int i, double dy, double bank, double width)
{
    char why[APP_MSG] = "";
    if (road_history(a) == NULL) return 0;
    if (!kit_points_shape(a->dir, a->kit_plan->stage, i, dy, bank, width, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "point %d changed; a changed road starts its records anew", i);
    plan_reread(a);
    return 1;
}

int app_kit_road_width(App *a, double metres)
{
    char why[APP_MSG] = "";
    if (road_history(a) == NULL) return 0;
    if (!kit_reshape_width(a->dir, a->kit_plan->stage, a->kit_from, a->kit_to, metres, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "nodes %d to %d are %.2f m wide; a changed road starts its records anew", a->kit_from, a->kit_to, metres);
    plan_reread(a);
    return 1;
}

int app_kit_point_insert(App *a)
{
    char why[APP_MSG] = "";
    const int i = a->kit_point_sel;
    if (i < 0 || road_history(a) == NULL) return 0;
    if (!kit_points_insert(a->dir, a->kit_plan->stage, i, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "points: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "a point put after point %d", i);
    a->kit_point_sel = i + 1;
    plan_reread(a);
    return 1;
}

int app_kit_point_remove(App *a)
{
    char why[APP_MSG] = "";
    const int i = a->kit_point_sel;
    if (i < 0 || road_history(a) == NULL) return 0;
    if (!kit_points_remove(a->dir, a->kit_plan->stage, i, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "points: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "point %d removed", i);
    a->kit_point_sel = -1;
    plan_reread(a);
    return 1;
}

int app_kit_reshape_splice(App *a, int repeat)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    const int stage = a->kit_plan->stage, before = a->kit_plan->built_nodes;
    if (!(repeat != 0 ? kit_reshape_splice(a->dir, stage, a->kit_from, a->kit_to, repeat, a->kit_road, why, sizeof why)
                      : kit_reshape_unsplice(a->dir, stage, a->kit_from, a->kit_to, a->kit_road, why, sizeof why))) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    const int from = a->kit_from / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT, to = a->kit_to / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT + TRI_NODES_PER_SEGMENT - 1;
    plan_reread(a);
    const int left = repeat > 0 && a->kit_plan != NULL ? a->kit_plan->scenery_left : 0;
    char missed[96] = "";
    if (left > 0) snprintf(missed, sizeof missed, "; %d objects of the repeated stretch did not fit (a road holds %d)", left, TRI_SCENERY_MAX);
    snprintf(a->status, sizeof a->status, "nodes %d to %d %s: the road has %d nodes (%d before); a changed road starts its records anew%s", from, to,
             repeat > 0 ? "repeated" : repeat < 0 ? "cut" : "as before the cuts and repeats", a->kit_plan != NULL ? a->kit_plan->built_nodes : 0, before, missed);
    return 1;
}

int app_kit_redraw(App *a, int remove)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    const int stage = a->kit_plan->stage, before = a->kit_plan->built_nodes;
    const int ok = remove ? kit_redraw_remove(a->dir, stage, a->kit_from, a->kit_to, a->kit_road, why, sizeof why)
                          : kit_redraw_set(a->dir, stage, a->kit_draw_first, a->kit_draw_last, (const double(*)[2])a->kit_draw, a->kit_draw_count, a->kit_road, why, sizeof why);
    if (!ok) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    a->kit_drawing = 0;
    plan_reread(a);
    const int after = a->kit_plan != NULL ? a->kit_plan->built_nodes : 0;
    if (remove) snprintf(a->status, sizeof a->status, "the stretch is the road's own again: %d nodes (%d before); a changed road starts its records anew", after, before);
    else snprintf(a->status, sizeof a->status, "nodes %d to %d drawn anew: the road has %d nodes (%d before); a changed road starts its records anew", a->kit_draw_first, a->kit_draw_last, after, before);
    return 1;
}

int app_kit_mirror(App *a, int how)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    const int stage = a->kit_plan->stage, from = a->kit_from, to = a->kit_to;
    if (!kit_redraw_mirror(a->dir, stage, from, to, how, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    a->kit_drawing = 0;
    plan_reread(a);
    const int now = kit_redraw_mirrored(a->dir, stage, from, to);
    snprintf(a->status, sizeof a->status, "nodes %d to %d %s", from / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT,
             (to + TRI_NODES_PER_SEGMENT - 1) / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT,
             now == (ROAD_MIRROR_LEFT_RIGHT | ROAD_MIRROR_FRONT_BACK) ? "mirrored left/right and front/back"
             : now == ROAD_MIRROR_LEFT_RIGHT ? "mirrored left/right" : now == ROAD_MIRROR_FRONT_BACK ? "mirrored front/back" : "as before the mirroring");
    return 1;
}

int app_kit_road_raise(App *a, double metres)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0 || a->kit_point < 1) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    const int steps = (int)lround(fmin(fmax(metres / KIT_ROAD_HEIGHT_UNIT, INT16_MIN), INT16_MAX));
    if (!kit_road_raise(a->dir, a->kit_plan->stage, a->kit_point, a->kit_from, a->kit_to, steps, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "nodes %d to %d: terrain %s %d raised %.3f m; a changed road starts its records anew", a->kit_from, a->kit_to,
             a->kit_point <= 5 ? "right" : "left", (a->kit_point - 1) % 5 + 1, steps * KIT_ROAD_HEIGHT_UNIT);
    plan_reread(a);
    return 1;
}

int app_kit_road_smooth(App *a)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0 || a->kit_point < 1) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    if (!kit_road_smooth(a->dir, a->kit_plan->stage, a->kit_point, a->kit_from, a->kit_to, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "road: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "nodes %d to %d: terrain %s %d smoothed; a changed road starts its records anew", a->kit_from, a->kit_to,
             a->kit_point <= 5 ? "right" : "left", (a->kit_point - 1) % 5 + 1);
    plan_reread(a);
    return 1;
}

int app_kit_road_step(App *a, int redo)
{
    char why[APP_MSG] = "";
    if (a->kit_road == NULL || !kit_road_step(a->kit_road, redo, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "%s", why[0] != '\0' ? why : "nothing to take back");
        return 0;
    }
    snprintf(a->status, sizeof a->status, redo ? "redone" : "undone");
    a->kit_sel = -1;   /* the list changes under it: the same place can be another object */
    read_card(a, a->dir);   /* the step may be the card's */
    plan_reread(a);
    return 1;
}

static KitScenery *scenery(App *a)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL || a->kit_plan->nodes == 0) return NULL;
    if (a->kit_scenery == NULL && (a->kit_scenery = calloc(1, sizeof *a->kit_scenery)) == NULL) return NULL;
    if (a->kit_scenery_stage != a->kit_plan->stage) {
        a->kit_scenery_stage = a->kit_plan->stage;   /* also when it fails: not again at each frame */
        if (!kit_scenery_open(a->dir, a->kit_plan->stage, a->kit_scenery, why, sizeof why)) snprintf(a->status, sizeof a->status, "objects: %s", why);
    }
    return a->kit_scenery->tri != NULL ? a->kit_scenery : NULL;
}

const KitScenery *app_kit_scenery(App *a) { return scenery(a); }

void app_kit_scenery_select(App *a, int i, int centre)
{
    const KitScenery *s = scenery(a);
    KitSceneryItem it;
    a->kit_sel = -1;
    if (s == NULL || !kit_scenery_item(s, i, &it)) return;
    a->kit_sel = i;
    if (centre) view_centre_on(&a->kit_view, it.x, it.z, 4.0), a->kit_view_moved = 1;
}

/* after an edit of the list in memory (ok, or `why` says what was refused): into the table, the plan read again, object `sel` picked */
static int scenery_done(App *a, int ok, int sel, char *why)
{
    if (ok && a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) ok = 0;
    if (ok) ok = kit_scenery_commit(a->kit_scenery, a->kit_road, why, APP_MSG);
    if (!ok) {
        a->kit_sel = -1;
        plan_reread(a);   /* what is in memory is read again from the table */
        snprintf(a->status, sizeof a->status, "objects: %s", why);
        return 0;
    }
    const int room = a->kit_scenery->room, count = a->kit_scenery->count;
    plan_reread(a);
    a->kit_sel = sel;
    snprintf(a->status, sizeof a->status, "%d of %d objects; a changed road starts its records anew", count, room);
    return 1;
}

int app_kit_scenery_add(App *a, double x, double z)
{
    if (a->kit_plan != NULL) kit_plan_to_base(a->kit_plan, &x, &z);
    KitScenery *s = scenery(a);
    char why[APP_MSG] = "";
    if (s == NULL) return 0;
    const int at = kit_scenery_add(s, a->kit_kind, x, z, why, sizeof why);
    return scenery_done(a, at >= 0, at, why);
}

int app_kit_scenery_add_model(App *a)
{
    char why[APP_MSG] = "";
    if (scenery(a) == NULL) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    const int kind = kit_scenery_add_model(a->dir, a->kit_plan->stage, a->kit_obj, a->kit_road, why, sizeof why);
    if (kind < 0) {
        snprintf(a->status, sizeof a->status, "model: %s", why);
        return 0;
    }
    plan_reread(a);
    a->kit_kind = kind;
    if (why[0] != '\0') snprintf(a->status, sizeof a->status, "%s", why);   /* added, but something to say: it may name a file */
    else snprintf(a->status, sizeof a->status, "the model is kind %d: place it by clicking", kind);
    return 1;
}

int app_kit_scenery_take_out(App *a, int kind)
{
    char why[APP_MSG] = "";
    if (scenery(a) == NULL) return 0;
    if (a->kit_road == NULL && (a->kit_road = calloc(1, sizeof *a->kit_road)) == NULL) return 0;
    if (!kit_scenery_take_out(a->dir, a->kit_plan->stage, kind, a->kit_road, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "model: %s", why);
        return 0;
    }
    plan_reread(a);
    a->kit_sel = -1;
    snprintf(a->status, sizeof a->status, "%s", why[0] != '\0' ? why : "the model was taken out of the track; Undo brings it back");
    return 1;
}

int app_kit_scenery_move(App *a, int i, double x, double z)
{
    if (a->kit_plan != NULL) kit_plan_to_base(a->kit_plan, &x, &z);
    KitScenery *s = scenery(a);
    char why[APP_MSG] = "";
    if (s == NULL) return 0;
    const int at = kit_scenery_move(s, i, x, z, why, sizeof why);
    return scenery_done(a, at >= 0, at, why);
}

int app_kit_scenery_copy(App *a, int i)
{
    KitScenery *s = scenery(a);
    char why[APP_MSG] = "";
    if (s == NULL) return 0;
    const int at = kit_scenery_copy(s, i, why, sizeof why);
    return scenery_done(a, at >= 0, at, why);
}

int app_kit_scenery_remove(App *a, int i)
{
    KitScenery *s = scenery(a);
    char why[APP_MSG] = "";
    if (s == NULL) return 0;
    return scenery_done(a, kit_scenery_remove(s, i), -1, why);
}

int app_kit_scenery_set(App *a, int i, int descriptor, int orientation, double height_m)
{
    KitScenery *s = scenery(a);
    char why[APP_MSG] = "";
    if (s == NULL) return 0;
    return scenery_done(a, kit_scenery_set(s, i, descriptor, orientation, height_m, why, sizeof why), i, why);
}

int app_kit_make(const char *dir, int *masks_written, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    *masks_written = 0;
    if (!stage_masks(dir, masks_written, why, why_cap)) return 0;
    if (!track_kit_build_dir(dir, &err)) {
        snprintf(why, why_cap, "%s", err.message);
        return 0;
    }
    return 1;
}

int app_kit_built(App *a)
{
    plan_reread(a);   /* the road's tables may have been changed outside */
    if (!read_card(a, a->dir)) return 0;   /* the card the build took, should it have been edited outside since the open */
    snprintf(a->zip, sizeof a->zip, "%s/build/%s.zip", a->dir, a->kit_info.id);
    snprintf(a->status, sizeof a->status, "built %s.zip", a->kit_info.id);
    app_drive_refresh(a);
    return 1;
}

void app_kit_checked(App *a, const char *why)
{
    a->kit_checked = 1;
    snprintf(a->kit_check_why, sizeof a->kit_check_why, "%s", why);
    library_check_save(a->dir, why[0] != '\0', (long)time(NULL));
}

static void checked_only(App *a) { (void)a; }   // a Check wants the build and nothing after it

void app_kit_check(App *a) { (void)app_build_async(a, checked_only); }

int app_kit_build(App *a)
{
    char why[APP_MSG] = "";
    int written = 0;
    const int ok = app_kit_make(a->dir, &written, why, sizeof why);
    if (written > 0) a->tmasks_loaded = 0;   // the panel reads its folder again
    app_kit_checked(a, ok ? "" : why);
    if (!ok) return snprintf(a->status, sizeof a->status, "build refused: %s", why), 0;
    return app_kit_built(a);
}

int app_kit_plan_show(App *a, int stage)
{
    char why[APP_MSG] = "";
    if (a->kit_plan == NULL && (a->kit_plan = calloc(1, sizeof *a->kit_plan)) == NULL) return 0;
    const int ok = kit_plan_load(a->dir, stage, a->kit_plan, why, sizeof why);
    a->kit_scenery_stage = 0, a->kit_sel = -1;
    a->kit_view.scale = 0;   /* the window fits it when it draws */
    a->kit_view_moved = 0;
    if (!ok) snprintf(a->status, sizeof a->status, "plan: %s", why);
    a->kit_point_sel = -1;
    points_read(a);
    if (!a->light.open || !light_track_session_dirty(&a->light.session)) (void)app_light_kit_stage(a, stage - 1);   /* the Light step shows the same stage (it counts from 0) */
    return ok;
}

int app_kit_sky_show(App *a, int stage)
{
    char why[200] = "";
    if (a->ksky.scanned && a->ksky.stage == stage) return a->ksky.ok;
    a->ksky.stage = stage, a->ksky.scanned = 1;   /* scanned even when it fails: not again at each frame */
    a->ksky.ok = 0;
    if (a->kind == APP_KIND_TRACK && !project_sky_make(a->dir, why, sizeof why)) {   /* a track made from scratch: its info.txt in the project first */
        snprintf(a->status, sizeof a->status, "sky: %s", why);
        return 0;
    }
    a->ksky.ok = kit_sky_read(a->dir, stage, &a->ksky.sky, why, sizeof why);
    if (!a->ksky.ok) {
        snprintf(a->status, sizeof a->status, "sky: %s", why);
        return 0;
    }
    memcpy(a->ksky.edit, a->ksky.sky.value, sizeof a->ksky.edit);
    if (stage >= 1 && stage <= KIT_SKY_STAGES && a->ksky.first_size[stage - 1] == 0) {
        memcpy(a->ksky.first[stage - 1], a->ksky.sky.text, a->ksky.sky.size);
        a->ksky.first_size[stage - 1] = a->ksky.sky.size;
    }
    return 1;
}

void app_kit_sky_reread(App *a) { a->ksky.scanned = 0; }

int app_kit_sky_set(App *a, KitSkyField field, int value)
{
    char why[200] = "";
    if (!kit_sky_set(a->dir, a->ksky.stage, field, value, &a->ksky.sky, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "sky: %s", why);
        app_kit_sky_reread(a);
        return 0;
    }
    memcpy(a->ksky.edit, a->ksky.sky.value, sizeof a->ksky.edit);
    snprintf(a->status, sizeof a->status, "sky of stage %d saved", a->ksky.stage);
    library_changed();
    app_live_art_changed(a);
    return 1;
}

int app_kit_sky_back(App *a)
{
    char why[200] = "";
    const int i = a->ksky.stage - 1;
    if (i < 0 || i >= KIT_SKY_STAGES || a->ksky.first_size[i] == 0) return 0;
    if (!kit_sky_put_back(a->dir, a->ksky.stage, a->ksky.first[i], a->ksky.first_size[i], why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "sky: %s", why);
        return 0;
    }
    app_kit_sky_reread(a);
    snprintf(a->status, sizeof a->status, "sky of stage %d put back", a->ksky.stage);
    library_changed();
    app_live_art_changed(a);
    return 1;
}

/* the path of an own track's art=; 0 when it has none */
static int own_art(const App *a, char *out, size_t cap)
{
    if (a->project.art[0] == '\0') return 0;
    if (a->project.art[0] == '/') return snprintf(out, cap, "%s", a->project.art) < (int)cap;
    return snprintf(out, cap, "%s/%s", a->dir, a->project.art) < (int)cap;
}

/* an own track's pictures were written: what shows them reads them again */
void app_track_pictures_changed(App *a)
{
    library_changed();
    app_live_art_changed(a);
    if (a->kind != APP_KIND_TRACK) return;
    a->scenery_art_path[0] = '\0';
    a->scenery_art_serial++;
    char why[200] = "";
    a->live_art_count = build_scenery_pictures(&a->project, a->dir, a->live_art, TRACK_SCENERY_OWN_MAX, why, sizeof why);
    if (a->live_art_count < 0) a->live_art_count = 0;
}

int app_kit_art_show(App *a, int stage, int part)
{
    char why[200] = "";
    if (a->kart.scanned && a->kart.stage == stage && a->kart.part == part) return 1;
    kit_art_free(&a->kart.art);
    png_free(a->kart.rgba);
    a->kart.rgba = NULL;
    a->kart.stage = stage, a->kart.part = part, a->kart.sel = -1, a->kart.scanned = 1;   /* scanned even when it fails: not again at each frame */
    if (a->kind == APP_KIND_TRACK) {   /* a track made from scratch: its art= unpacked in the project first */
        char art[APP_PATH];
        if (!own_art(a, art, sizeof art) || !project_art_unpack(a->dir, art, why, sizeof why)) {
            snprintf(a->status, sizeof a->status, "pictures: %s", why);
            return 0;
        }
    }
    if (kit_art_scan(a->dir, stage, part, &a->kart.art, why, sizeof why)) return 1;
    snprintf(a->status, sizeof a->status, "pictures: %s", why);
    return 0;
}

/* The file's pixels as RGBA; NULL when it is no PNG. */
static uint8_t *rgba_of(const char *path, int *w, int *h)
{
    ExchangeError err = { { 0 } };
    size_t size = 0;
    PngImage img;
    uint8_t *data = fsio_read_file(path, &size, &err), *out = NULL;
    if (data != NULL && png_read(data, size, &img) == PNG_OK) {
        const size_t n = (size_t)img.width * img.height;
        out = img.indexed ? malloc(n * 4) : img.pixels;
        for (size_t i = 0; img.indexed && out != NULL && i < n; ++i) memcpy(out + i * 4, img.palette + img.pixels[i] * 3, 3), out[i * 4 + 3] = 255;
        if (img.indexed) png_free(img.pixels);
        *w = (int)img.width, *h = (int)img.height;
    }
    free(data);
    return out;
}

static int picked_path(App *a, char *path, size_t cap)
{
    return a->kart.sel >= 0 && a->kart.sel < a->kart.art.count && kit_art_path(a->dir, a->kart.stage, a->kart.part, a->kart.art.item[a->kart.sel].name, path, cap);
}

int app_kit_art_pick(App *a, int i)
{
    char path[APP_PATH];
    a->kart.sel = i;
    png_free(a->kart.rgba);
    a->kart.rgba = NULL;
    if (!picked_path(a, path, sizeof path)) return 0;
    a->kart.rgba = rgba_of(path, &a->kart.w, &a->kart.h);
    a->kart.new_w = a->kart.w, a->kart.new_h = a->kart.h;
    a->kart.serial++;
    return a->kart.rgba != NULL;
}

const KitSizeNote *app_kit_size_notes(App *a, int *count)
{
    if (!a->kart.sizes_read) {
        free(a->kart.sizes);
        a->kart.sizes = malloc(KIT_ART_SIZE_NOTES * sizeof *a->kart.sizes);
        a->kart.size_count = a->kart.sizes != NULL ? kit_art_size_notes(a->dir, a->kart.sizes, KIT_ART_SIZE_NOTES) : 0;
        a->kart.sizes_read = 1;
    }
    *count = a->kart.size_count;
    return a->kart.sizes;
}

void app_kit_art_reread(App *a)
{
    app_live_art_changed(a);
    a->kart.sizes_read = 0;
    char name[KIT_ART_NAME] = "";
    if (!a->kart.scanned) return;
    if (a->kind == APP_KIND_TRACK) app_track_pictures_changed(a);   /* painted outside: what shows them elsewhere reads them again too */
    if (a->kart.sel >= 0 && a->kart.sel < a->kart.art.count) snprintf(name, sizeof name, "%s", a->kart.art.item[a->kart.sel].name);
    a->kart.scanned = 0;
    app_kit_art_show(a, a->kart.stage, a->kart.part);
    for (int i = 0; name[0] != '\0' && i < a->kart.art.count; ++i)
        if (strcmp(a->kart.art.item[i].name, name) == 0) app_kit_art_pick(a, i);
}

/* a picture of the day bank put in or back: its texture PSD takes it, or the next save of that PSD would bring the old one back */
static void psd_follows(App *a, const char *name, int all_banks)
{
    char why[200] = "";
    if (a->kind != APP_KIND_KIT || (!all_banks && strcmp(TRACK_KIT_PARTS[a->kart.part].kit, "art/day-english") != 0)) return;
    if (!kit_track_psd_follow(a->dir, a->kart.stage, name, why, sizeof why)) snprintf(a->status, sizeof a->status, "%s", why);
}

int app_kit_art_revert(App *a)
{
    a->kart.sizes_read = 0;
    char why[200] = "";
    const int i = a->kart.sel;
    if (i < 0 || i >= a->kart.art.count) return 0;
    const int added = a->kart.art.item[i].added;
    char name[KIT_ART_NAME];
    snprintf(name, sizeof name, "%s", a->kart.art.item[i].name);
    if (added && a->kind == APP_KIND_TRACK && strncmp(name, "c1/c", 4) == 0) {   /* an own track's objects name the picture by its bank */
        const int picture = atoi(name + 4);
        for (int k = 0; k < a->trace.scenery_count; ++k)
            if (a->trace.scenery[k].picture == picture) {
                snprintf(a->status, sizeof a->status, "revert: object %d shows this picture: remove it first", k + 1);
                return 0;
            }
    }
    if (added && a->kind == APP_KIND_TRACK && strncmp(name, "c0/c", 4) == 0) {   /* an own track's points name a road texture by its bank */
        const int texture = atoi(name + 4);
        for (int k = 0; k < a->trace.key_count; ++k)
            if ((a->trace.keys[k].has & TRACE_KEY_ROAD_PICTURE) && a->trace.keys[k].road_picture == texture) {
                snprintf(a->status, sizeof a->status, "revert: the road shows this texture from point %d: give it another first", a->trace.keys[k].point + 1);
                return 0;
            }
    }
    app_kit_track_psd_stop(a);   /* one writer of the kit at a time */
    if (!kit_art_revert(a->dir, a->kart.stage, a->kart.part, name, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "revert: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    if (added) {   /* it is gone from the list: read the bank again */
        a->kart.scanned = 0;
        app_kit_art_show(a, a->kart.stage, a->kart.part);
        plan_reread(a);
        snprintf(a->status, sizeof a->status, "%s is taken out", name);
        return 1;
    }
    snprintf(a->status, sizeof a->status, "%s is the original's again", a->kart.art.item[i].name);
    a->kart.art.changed -= a->kart.art.item[i].changed;
    a->kart.art.item[i].changed = 0;
    psd_follows(a, name, 0);
    app_kit_art_pick(a, i);
    return 1;
}

int app_kit_art_set(App *a, int png, int w, int h)
{
    a->kart.sizes_read = 0;
    char why[200] = "";
    const int i = a->kart.sel;
    if (i < 0 || i >= a->kart.art.count) return 0;
    char name[KIT_ART_NAME];
    snprintf(name, sizeof name, "%s", a->kart.art.item[i].name);
    int banks = 1;
    app_kit_track_psd_stop(a);
    const int ok = a->kart.all_banks ? kit_art_set_all(a->dir, a->kart.stage, name, png ? a->tex_png : NULL, w, h, &banks, why, sizeof why)
                                     : kit_art_set(a->dir, a->kart.stage, a->kart.part, name, png ? a->tex_png : NULL, w, h, why, sizeof why);
    if (!ok) {
        snprintf(a->status, sizeof a->status, "picture: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    app_kit_art_reread(a);
    if (banks > 1) snprintf(a->status, sizeof a->status, "%s is %d x %d in %d banks", name, a->kart.w, a->kart.h, banks);
    else snprintf(a->status, sizeof a->status, "%s is %d x %d", name, a->kart.w, a->kart.h);
    psd_follows(a, name, a->kart.all_banks);
    return 1;
}

int app_kit_art_add(App *a)
{
    a->kart.sizes_read = 0;
    char why[200] = "";
    int id = 0, kind = 0;
    if (!kit_art_add(a->dir, a->kart.stage, a->tex_png, 0, 0, &id, &kind, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "add: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    a->kart.scanned = 0;
    app_kit_art_show(a, a->kart.stage, a->kart.part);
    plan_reread(a);
    char folder[32], end[32];   /* a bank of its own (c1/c<id>/...), or an entry NN00 of the one bank */
    snprintf(folder, sizeof folder, "c1/c%d/", id);
    snprintf(end, sizeof end, "_%02d00.png", id);
    for (int i = 0; i < a->kart.art.count; ++i) {
        const KitPicture *p = &a->kart.art.item[i];
        const size_t n = strlen(p->name), e = strlen(end);
        if (p->added && (strncmp(p->name, folder, strlen(folder)) == 0 || (n > e && strcmp(p->name + n - e, end) == 0))) app_kit_art_pick(a, i);
    }
    if (kind < 0) snprintf(a->status, sizeof a->status, "added: roadside picture %d", id + 1);
    else snprintf(a->status, sizeof a->status, "added: texture %d, object kind %d", id, kind);
    return 1;
}

int app_kit_art_add_road(App *a)
{
    a->kart.sizes_read = 0;
    char why[200] = "", like[KIT_ART_NAME];
    int id = 0;
    if (a->kart.sel < 0 || a->kart.sel >= a->kart.art.count) return 0;
    snprintf(like, sizeof like, "%s", a->kart.art.item[a->kart.sel].name);
    if (!kit_art_add_road(a->dir, a->kart.stage, like, a->tex_png, &id, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "add road texture: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    a->kart.scanned = 0;
    app_kit_art_show(a, a->kart.stage, a->kart.part);
    plan_reread(a);
    char folder[32];
    snprintf(folder, sizeof folder, "c0/c%d/", id);
    const char *file = strrchr(like, '/');   /* the new group's picture of the same letter and size */
    for (int i = 0; file != NULL && i < a->kart.art.count; ++i) {
        const char *name = a->kart.art.item[i].name;
        if (strncmp(name, folder, strlen(folder)) == 0 && strcmp(name + strlen(folder) - 1, file) == 0) app_kit_art_pick(a, i);
    }
    snprintf(a->status, sizeof a->status, "added: road texture %d", id);
    return 1;
}

int app_kit_art_open(App *a)
{
    char path[APP_PATH];
    if (!picked_path(a, path, sizeof path)) return 0;
    snprintf(a->open_file, sizeof a->open_file, "%s", path);
    return 1;
}

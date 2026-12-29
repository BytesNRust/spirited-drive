/* The objects beside an own track's road, as the window edits them (M9). */
#include "app.h"

#include "project_art.h"
#include "scenery_ops.h"
#include "studio/track_kit_object.h"
#include "track_tex.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int app_scenery_click(App *a, double x, double z, double reach_m)
{
    if (a->kind != APP_KIND_TRACK || !a->road_made) return 0;
    int near = -1;
    double near_d = reach_m * reach_m;
    for (int i = 0; i < a->trace.scenery_count; ++i) {
        double sx, sz;
        scenery_position(a->nodes, a->node_count, &a->trace.scenery[i], &sx, &sz);
        const double d = (sx - x) * (sx - x) + (sz - z) * (sz - z);
        if (d <= near_d) near = i, near_d = d;
    }
    if (near >= 0) return a->scenery_sel = near, 1;
    TrackSceneryItem item = { 0 };
    if (!scenery_place_at(a->nodes, a->node_count, x, z, &item.node, &item.side_m))
        return snprintf(a->status, sizeof a->status, "no object placed: an object goes at most %.0f m from the road", (double)TRACK_SCENERY_SIDE_MAX_M), 0;
    item.picture = a->scenery_picture;
    if (!scenery_add(&a->trace, &item)) return snprintf(a->status, sizeof a->status, "a track holds no more objects"), 0;
    a->scenery_sel = a->trace.scenery_count - 1;
    a->dirty = 1;
    return 1;
}

int app_scenery_move(App *a, int index, double x, double z)
{
    if (a->kind != APP_KIND_TRACK || !a->road_made || index < 0 || index >= a->trace.scenery_count) return 0;
    TrackSceneryItem *item = &a->trace.scenery[index];
    int node;
    double side_m;
    if (!scenery_place_at(a->nodes, a->node_count, x, z, &node, &side_m)) return 0;
    if (node == item->node && side_m == item->side_m) return 1;
    item->node = node;
    item->side_m = side_m;
    a->dirty = 1;
    return 1;
}

int app_scenery_copy(App *a, int index)
{
    const int made = scenery_copy(&a->trace, index, a->node_count);
    if (made < 0) return 0;
    a->scenery_sel = made;
    a->dirty = 1;
    return 1;
}

void app_scenery_remove(App *a, int index)
{
    scenery_remove(&a->trace, index);
    a->scenery_sel = -1;
    a->dirty = 1;
}

/* the art= file of the project: 0 for a build with no art, whose folder is no art file */
static int art_file(const App *a, char *out, size_t cap)
{
    if (a->project.art[0] == '\0') return 0;
    if (a->project.art[0] == '/') return snprintf(out, cap, "%s", a->project.art) < (int)cap;
    return snprintf(out, cap, "%s/%s", a->dir, a->project.art) < (int)cap;
}

const struct TrackTexSet *app_scenery_art(App *a)
{
    char path[sizeof a->scenery_art_path];
    if (!art_file(a, path, sizeof path)) {
        track_tex_close(a->scenery_art);
        a->scenery_art = NULL;
        a->scenery_picture_count = 0;
        a->scenery_model_count = 0;
        a->scenery_art_path[0] = '\0';
        return NULL;
    }
    if (strcmp(path, a->scenery_art_path) == 0) return a->scenery_art;   /* read once, a failure too */
    snprintf(a->scenery_art_path, sizeof a->scenery_art_path, "%s", path);
    track_tex_close(a->scenery_art);
    size_t size = 0;
    char why[1];
    uint8_t *fam = project_art_fam(a->dir, path, &size, why, sizeof why);   /* the project's own pictures, when it has changed some */
    a->scenery_art = fam != NULL ? track_tex_open_bytes(fam, size, NULL, 0) : NULL;
    a->scenery_picture_count = 0;
    a->scenery_model_count = track_kit_object_count(a->dir, 1);
    for (int i = 0; a->scenery_art != NULL && i < track_tex_count(a->scenery_art); ++i) {
        int n;
        if (sscanf(track_tex_info(a->scenery_art, i)->name, "scenery_%d", &n) == 1 && n + 1 > a->scenery_picture_count) a->scenery_picture_count = n + 1;
    }
    return a->scenery_art;
}

int app_scenery_pictures(App *a)
{
    app_scenery_art(a);
    return a->scenery_picture_count;
}

int app_scenery_note(App *a, char *out, size_t cap)
{
    if (a->trace.scenery_count == 0 || !a->road_made) return 0;
    for (int i = 0; i < a->trace.scenery_count; ++i) {
        const TrackSceneryItem *it = &a->trace.scenery[i];
        if (it->node >= a->node_count) return snprintf(out, cap, "object %d is past the road's end: move it or remove it", i + 1), 1;
        if (app_scenery_has_picture(a, it->picture)) continue;
        if (it->picture >= TRACK_SCENERY_BITMAPS_MAX) return snprintf(out, cap, "object %d: the track has no 3D model %d", i + 1, it->picture - TRACK_SCENERY_BITMAPS_MAX + 1), 1;
        return snprintf(out, cap, "object %d: the track's art has no scenery picture %d", i + 1, it->picture + 1), 1;
    }
    return 0;
}

int app_scenery_road_note(const App *a, char *out, size_t cap)
{
    if (!a->road_made) return 0;
    int first = -1, on = 0;
    double half_m = 0;
    for (int i = 0; i < a->trace.scenery_count; ++i) {
        const TrackSceneryItem *it = &a->trace.scenery[i];
        if (it->node >= a->node_count) continue;   /* app_scenery_note says it */
        const TrackGenNode *n = &a->nodes[it->node];
        const double width = it->side_m > 0 && n->width_r > 0 ? n->width_r : n->width;   /* a lane stretch's halves differ */
        if (fabs(it->side_m) >= width / (2 * TRACE_WIDTH_PER_METRE)) continue;
        if (first < 0) first = i, half_m = width / (2 * TRACE_WIDTH_PER_METRE);
        ++on;
    }
    if (on == 0) return 0;
    char more[32] = "";
    if (on > 1) snprintf(more, sizeof more, " (and %d more)", on - 1);
    snprintf(out, cap, "object %d stands on the road%s: the road reaches %.1f m to that side", first + 1, more, half_m);
    return 1;
}

int app_scenery_models(App *a)
{
    app_scenery_art(a);
    return a->scenery_model_count;
}

int app_scenery_has_picture(App *a, int picture)
{
    if (picture >= TRACK_SCENERY_BITMAPS_MAX) return picture - TRACK_SCENERY_BITMAPS_MAX < app_scenery_models(a) && !project_model_removed(&a->project, picture - TRACK_SCENERY_BITMAPS_MAX);
    return picture >= 0 && picture < app_scenery_pictures(a);
}

int app_scenery_add_model(App *a)
{
    char path[sizeof a->scenery_art_path], why[200] = "";
    if (!art_file(a, path, sizeof path)) return snprintf(a->status, sizeof a->status, "the track has no art to take a model"), 0;
    const int picture = project_art_add_model(a->dir, path, a->kit_obj, why, sizeof why);
    if (picture < 0) return snprintf(a->status, sizeof a->status, "%s", why), 0;
    app_track_pictures_changed(a);
    a->scenery_picture = picture;
    snprintf(a->status, sizeof a->status, "Model %d added: place it like a picture", picture - TRACK_SCENERY_BITMAPS_MAX + 1);
    return 1;
}

int app_scenery_remove_model(App *a, int picture)
{
    if (picture < TRACK_SCENERY_BITMAPS_MAX || !app_scenery_has_picture(a, picture)) return 0;
    const int number = picture - TRACK_SCENERY_BITMAPS_MAX + 1;
    for (int i = 0; i < a->trace.scenery_count; ++i)
        if (a->trace.scenery[i].picture == picture)
            return snprintf(a->status, sizeof a->status, "object %d shows model %d: remove it first", i + 1, number), 0;
    project_model_set_removed(&a->project, number - 1, 1);
    app_track_pictures_changed(a);
    a->scenery_picture = 0;
    a->dirty = 1;
    snprintf(a->status, sizeof a->status, "Model %d taken out: Undo brings it back", number);
    return 1;
}

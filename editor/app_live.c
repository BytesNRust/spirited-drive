/* The Live view of the open track (app.h): the session (live_view.h) fed with what the person edits. */
#include "app.h"
#include "build.h"
#include "car_race.h"
#include "game/race/view_pick_id.h"
#include "game/sys/port_settings.h"

#include <stdio.h>
#include <string.h>

#ifndef environ   /* MinGW's is a macro of <stdlib.h> */
extern char **environ;
#endif

static unsigned long long mix(unsigned long long h, const void *data, size_t size)
{
    const unsigned char *const p = data;
    for (size_t i = 0; i < size; ++i) h = (h ^ p[i]) * 1099511628211ull;   /* FNV-1a */
    return h;
}

/* what the road is made of: equal hashes, no road to make (a struct's padding can only make one that live_view_road then finds equal) */
static unsigned long long trace_hash(const Trace *t)
{
    unsigned long long h = 14695981039346656037ull;
    h = mix(h, &t->count, sizeof t->count), h = mix(h, &t->width, sizeof t->width), h = mix(h, &t->closed, sizeof t->closed);
    h = mix(h, t->points, (size_t)t->count * sizeof *t->points);
    h = mix(h, t->keys, (size_t)t->key_count * sizeof *t->keys);
    return mix(h, t->scenery, (size_t)t->scenery_count * sizeof *t->scenery);
}

int app_live_start(App *a)
{
    char why[APP_MSG];
    app_live_stop(a);
    if (a->kind != APP_KIND_TRACK) return 0;
    if (!app_check_game(a)) return a->settings_dialog = 1, 0;
    if (!car_race_piece_id_ok(a->project.id)) return snprintf(a->status, sizeof a->status, "live view: the id %s has more than letters, digits, - and _", a->project.id), 0;
    if (a->export_src.cd[0] == '\0') return snprintf(a->status, sizeof a->status, "live view: the game's files were not found (start the editor with --cd DIR)"), 0;
    if (!app_build(a)) return 0;
    a->live_art_count = build_scenery_pictures(&a->project, a->dir, a->live_art, TRACK_SCENERY_PICTURES_MAX, why, sizeof why);
    if (a->live_art_count < 0) a->live_art_count = 0;
    if (!live_view_start(&a->live, a->game, a->export_src.cd, a->zip, a->project.id, environ, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "live view: %s", why);
        return 0;
    }
    snprintf(a->live_dir, sizeof a->live_dir, "%s", a->dir);
    a->live_road = trace_hash(&a->trace);
    a->live_node = -1;
    return 1;
}

void app_live_stop(App *a)
{
    live_view_stop(&a->live);
    a->live_frames = a->live_asked = a->live_picked = 0;
    a->live_picture = 0;
}

void app_live_pick(App *a, int x, int y)
{
    if (a->live.state == LIVE_VIEW_RUNNING && live_client_pick(&a->live.client, x, y)) ++a->live_asked;
}

int app_live_poll(App *a, double now)
{
    if (a->live.state == LIVE_VIEW_OFF) return 0;
    if (a->kind != APP_KIND_TRACK || strcmp(a->live_dir, a->dir) != 0) return app_live_stop(a), 0;
    const unsigned long long road = trace_hash(&a->trace);
    if (road != a->live_road && a->road_made) {   /* a trace that makes no road keeps the last one shown */
        uint8_t *tri = NULL;
        size_t len = 0;
        char why[APP_MSG];
        a->live_road = road;
        if (build_road_tri(&a->trace, a->live_art, a->live_art_count, &tri, &len, why, sizeof why)) live_view_road(&a->live, tri, len, now);
    }
    /* the time of day the Track light window has (the Light step of this track); day before it was opened */
    static const int GAME_TIME[LIGHT_UI_TIMES] = { LIGHT_TIME_DAWN, LIGHT_TIME_DAY, LIGHT_TIME_DUSK, LIGHT_TIME_NIGHT };
    live_view_time(&a->live, a->light.open && a->light.time >= 0 && a->light.time < LIGHT_UI_TIMES ? GAME_TIME[a->light.time] : LIGHT_TIME_DAY);
    const unsigned frames = a->live.client.frames;
    live_view_poll(&a->live, now);
    if (a->live.state == LIVE_VIEW_RUNNING) {
        if (a->live.client.picks != a->live_picked) {   /* the answer to a click: the road, a fence or an object, all on a node; sky and ground past them select nothing */
            a->live_picked = a->live.client.picks;
            if (a->live.client.pick_kind != VIEW_PICK_ID_NONE) app_select_node(a, a->live.client.pick_node);
        }
        const int node = a->road_made && a->node >= 0 ? a->node : 0;
        if (node != a->live_node && live_client_chase(&a->live.client, node, 0)) a->live_node = node;
    }
    const int fresh = a->live.client.frames != frames || a->live.client.frames != a->live_frames;
    a->live_frames = a->live.client.frames;
    return a->live.state == LIVE_VIEW_INSTALLING || a->live.waiting || a->live.stale || a->live_asked != a->live_picked || fresh;
}

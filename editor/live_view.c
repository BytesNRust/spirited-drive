/* The live view's session (live_view.h). */
#include "live_view.h"

#include "car_race.h"
#include "drive_session.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const double SEND_EVERY = 0.05, STILL = 0.3;   /* seconds */

int live_view_start(LiveView *v, const char *game, const char *data, const char *zip, const char *id, int stage, char *const *base, char *why, size_t why_cap)
{
    memset(v, 0, sizeof *v);
    install_job_init(&v->install);
    v->base = base;
    if (snprintf(v->game, sizeof v->game, "%s", game) >= (int)sizeof v->game || snprintf(v->data, sizeof v->data, "%s", data) >= (int)sizeof v->data ||
        snprintf(v->id, sizeof v->id, "%s", id) >= (int)sizeof v->id) {
        snprintf(why, why_cap, "a path is too long");
        return 0;
    }
    v->stage = stage;
    if (!car_race_temp(v->temp, sizeof v->temp, v->user, sizeof v->user, why, why_cap)) return 0;
    if (!car_race_user_files(v->user, 0, NULL, why, why_cap) || !car_race_studio_settings(v->user, why, why_cap) ||
        !install_job_start(&v->install, v->game, zip, v->user, why, why_cap)) {
        live_view_stop(v);
        return 0;
    }
    v->state = LIVE_VIEW_INSTALLING;
    return 1;
}

static void failed(LiveView *v, const char *why)
{
    v->state = LIVE_VIEW_FAILED;
    v->waiting = v->stale = v->released = 0;   /* nothing is on its way: the editor rests */
    snprintf(v->why, sizeof v->why, "%s", why);
}

/* 1 when the piece installed has rally art (NTRACKFM/<STEM>n_R01.FAM), as the game's track page asks before it offers Rally */
static int has_rally_art(const LiveView *v)
{
    static const char END[] = "_R01.FAM";
    char dir[sizeof v->user + sizeof v->id + 32];
    snprintf(dir, sizeof dir, "%s/mods/%s/SIMDATA/NTRACKFM", v->user, v->id);
    DIR *d = opendir(dir);
    int found = 0;
    for (const struct dirent *e; !found && d != NULL && (e = readdir(d)) != NULL;) {
        const size_t len = strlen(e->d_name);
        found = len >= sizeof END && strcmp(e->d_name + len - (sizeof END - 1), END) == 0;
    }
    if (d != NULL) closedir(d);
    return found;
}

static void installing(LiveView *v)
{
    if (install_job_poll(&v->install)) return;
    if (!v->install.ok) {
        failed(v, v->install.why);
        return;
    }
    v->rally_art = has_rally_art(v);
    if (!v->rally_art) v->conditions.rally = 0;
    const LiveClientSetup setup = { v->game, v->data, v->user, NULL, v->id, v->stage, v->car, v->conditions };
    v->sent_time = v->conditions.time;
    char why[sizeof v->why] = "";
    DriveSession session;   /* the edition that names the piece: without it the game has no track of that id */
    memset(&session, 0, sizeof session);
    if (drive_session_add_track(&session, v->id, why, sizeof why) && drive_session_write(v->user, &session, why, sizeof why) &&
        live_client_start(&v->client, &setup, v->base, why, sizeof why)) v->state = LIVE_VIEW_RUNNING;
    else failed(v, why);
}

static void running(LiveView *v, double now)
{
    if (!live_client_poll(&v->client)) {
        char why[sizeof v->why];
        snprintf(why, sizeof why, "the game ended with status %d", v->client.run.exit_code);
        failed(v, why);
        return;
    }
    if (live_client_busy(&v->client)) return;
    if (v->time != v->sent_time && live_client_tod(&v->client, v->time)) v->sent_time = v->time;
    if (v->waiting) {
        if (now - v->sent_at >= SEND_EVERY && live_client_tri(&v->client, v->road, v->road_len)) v->waiting = 0, v->sent_at = now, ++v->sent;
    } else if (v->stale && (v->released || now - v->edited_at >= STILL)) {
        if (live_client_settle(&v->client)) v->stale = v->released = 0, ++v->settled;
    }
}

void live_view_poll(LiveView *v, double now)
{
    if (v->state == LIVE_VIEW_INSTALLING) installing(v);
    else if (v->state == LIVE_VIEW_RUNNING) running(v, now);
}

void live_view_road(LiveView *v, uint8_t *road, size_t len, double now)
{
    if (v->state == LIVE_VIEW_OFF || v->state == LIVE_VIEW_FAILED || (v->road != NULL && len == v->road_len && memcmp(road, v->road, len) == 0)) {
        free(road);
        return;
    }
    free(v->road);
    v->road = road;
    v->road_len = len;
    v->edited_at = now;
    v->released = 0;
    v->waiting = v->stale = 1;
}

void live_view_time(LiveView *v, int time) { v->time = time; }

void live_view_hold(LiveView *v, int held)
{
    if (v->held && !held && v->stale) v->released = 1;
    v->held = held;
}

void live_view_stop(LiveView *v)
{
    if (v->client.shm.data != NULL) live_client_stop(&v->client);
    install_job_free(&v->install);
    if (v->temp[0] != '\0') car_race_temp_remove(v->temp);
    free(v->road);
    memset(v, 0, sizeof *v);
}

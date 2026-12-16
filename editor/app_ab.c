#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the race job's photo, copied: it is freed by the job's next start */
static int keep(AbPhoto *to, const RaceJob *job)
{
    const size_t size = (size_t)job->photo_w * (size_t)job->photo_h * 4;
    uint8_t *rgba = malloc(size);
    if (rgba == NULL) return 0;
    memcpy(rgba, job->photo, size);
    free(to->rgba);
    to->rgba = rgba, to->w = job->photo_w, to->h = job->photo_h;
    return 1;
}

int app_ab_start(App *a)
{
    if (app_race_busy(a)) return snprintf(a->status, sizeof a->status, "the game is already running: wait for it, or stop it"), 0;
    app_ab_close(a);
    if (!app_race(a, 1)) return 0;
    a->ab.car = car_race_original_of(&a->car);
    a->ab.step = AB_PROJECT;
    return 1;
}

int app_ab_busy(const App *a)
{
    return a->ab.step != AB_IDLE;
}

/* the project's photo is in: the original's, on the same track, time and look */
static void shoot_original(App *a)
{
    char track[sizeof a->race.photo_track], why[APP_MSG];
    const RaceLook look = a->race.look;   /* the job's start clears the job */
    const int night = a->race.photo_night;
    snprintf(track, sizeof track, "%s", a->race.photo_track);
    if (!keep(&a->ab.photo[1], &a->race)) {
        app_ab_close(a);
        snprintf(a->status, sizeof a->status, "out of memory");
        return;
    }
    if (!car_race_start_photo_original(&a->race, a->game, a->export_src.cd, a->ab.car, track, night, &look, why, sizeof why)) {
        app_ab_close(a);
        snprintf(a->status, sizeof a->status, "%s", why);
        return;
    }
    a->ab.step = AB_ORIGINAL;
    snprintf(a->status, sizeof a->status, "A/B: taking the original's photo...");
}

/* both are in: the window opens, and the Drive window keeps showing the project's photo */
static void show(App *a)
{
    uint8_t *mine = malloc((size_t)a->ab.photo[1].w * (size_t)a->ab.photo[1].h * 4);
    if (!keep(&a->ab.photo[0], &a->race) || mine == NULL) {
        free(mine);
        app_ab_close(a);
        snprintf(a->status, sizeof a->status, "out of memory");
        return;
    }
    memcpy(mine, a->ab.photo[1].rgba, (size_t)a->ab.photo[1].w * (size_t)a->ab.photo[1].h * 4);
    free(a->race.photo);
    a->race.photo = mine, a->race.photo_w = a->ab.photo[1].w, a->race.photo_h = a->ab.photo[1].h;
    a->race.photo_serial++;
    a->ab.step = AB_IDLE;
    a->ab.open = 1, a->ab.project = 1;
    a->ab.serial++;
    snprintf(a->status, sizeof a->status, "A/B: the project and the original, same track and moment");
}

void app_ab_finished(App *a)
{
    if (a->ab.step == AB_IDLE) return;
    if (!a->race.ok || a->race.photo == NULL) {   /* the status already says why */
        app_ab_close(a);
        return;
    }
    if (a->ab.step == AB_PROJECT) shoot_original(a);
    else show(a);
}

void app_ab_flip(App *a)
{
    if (a->ab.open) a->ab.project = !a->ab.project;
}

void app_ab_close(App *a)
{
    free(a->ab.photo[0].rgba), free(a->ab.photo[1].rgba);
    const int serial = a->ab.serial;
    memset(&a->ab, 0, sizeof a->ab);
    a->ab.serial = serial + 1;
}

#include "preview_warm.h"

#include "app_job.h"

#include <SDL3/SDL_timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WARM_PATH = 1024, WARM_STEM = 64, WARM_STAMP = WARM_PATH + 64 };

struct PreviewWarm {
    AppJob job;
    PreviewIn in;   /* its strings are the copies below */
    char cfm[WARM_PATH], stem[WARM_STEM], masks[WARM_PATH], fallback[WARM_PATH];
    uint8_t paint[3];
    char reading[WARM_STAMP], held[WARM_STAMP];   /* the stamp the job reads for, and the one the files are kept for */
};

PreviewWarm *preview_warm_new(void)
{
    return calloc(1, sizeof(PreviewWarm));
}

void preview_warm_free(PreviewWarm *w)
{
    if (w == NULL) return;
    app_job_wait(&w->job);
    free(w);
}

/* the two readers the panels call, what they make thrown away: what is left is the files they looked at, and the ones that were not there */
static void read_work(void *arg)
{
    PreviewWarm *w = arg;
    app_job_slow();
    char why[256];
    uint8_t *cfm = NULL;
    size_t len = 0;
    if (car_preview_painted_cfm(&w->in, &cfm, &len, NULL, NULL, why, sizeof why)) free(cfm);
    CarPreview *p = calloc(1, sizeof *p);
    if (p != NULL && car_preview_make(&w->in, p, why, sizeof why)) car_preview_free(p);
    free(p);
}

static const char *copy(char *to, size_t cap, const char *from)
{
    if (from == NULL) return NULL;
    snprintf(to, cap, "%s", from);
    return to;
}

int preview_warm(PreviewWarm *w, PreviewFiles *files, const char *stamp, const PreviewIn *in)
{
    if (w == NULL || files == NULL) {
        if (files != NULL) preview_files_stamp(files, stamp);
        return 1;
    }
    if (app_job_running(&w->job)) return 0;
    if (w->reading[0] != '\0') {   /* a read has ended */
        memcpy(w->held, w->reading, sizeof w->held);
        w->reading[0] = '\0';
    }
    if (strcmp(w->held, stamp) == 0) {
        preview_files_stamp(files, stamp);
        return 1;
    }
    preview_files_stamp(files, stamp);
    w->in = *in;
    w->in.cfm = copy(w->cfm, sizeof w->cfm, in->cfm);
    w->in.stem = copy(w->stem, sizeof w->stem, in->stem);
    w->in.masks_dir = copy(w->masks, sizeof w->masks, in->masks_dir);
    w->in.fallback_dir = copy(w->fallback, sizeof w->fallback, in->fallback_dir);
    if (in->paint != NULL) memcpy(w->paint, in->paint, sizeof w->paint), w->in.paint = w->paint;
    w->in.edit = NULL;
    w->in.files = files;
    snprintf(w->reading, sizeof w->reading, "%s", stamp);
    if (!app_job_start(&w->job, read_work, w)) {
        w->reading[0] = '\0';
        return 1;   /* no thread: read as the picture is made */
    }
    for (int ms = 0; ms < 100 && app_job_running(&w->job); ms += 2) SDL_Delay(2);
    if (app_job_running(&w->job)) return 0;
    memcpy(w->held, w->reading, sizeof w->held);
    w->reading[0] = '\0';
    return 1;
}

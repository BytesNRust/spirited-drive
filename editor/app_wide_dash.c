/* See app_wide_dash.h. */
#include "app_wide_dash.h"

#include "studio/wide_dash_kit.h"

#include <stdio.h>
#include <string.h>

enum { LOOK_EVERY = 150 };   /* frames between looks at the files (about 2.5 s) */

void app_wide_dash_refresh(App *a)
{
    if (strcmp(a->wide_dir, a->dir) == 0 && --a->wide_ticks > 0) return;
    snprintf(a->wide_dir, sizeof a->wide_dir, "%s", a->dir);
    a->wide_ticks = LOOK_EVERY;
    char stem[16], path[APP_PATH];
    ExchangeError err = { { 0 } };
    a->wide_own = wide_dash_kit_stem(a->dir, stem, sizeof stem, &err);
    a->wide_has = a->wide_own && wide_dash_kit_picture(a->dir, path, sizeof path);
}

/* a step's end: what it did, or why not; the page looks again */
static int told(App *a, int ok, const char *done, const ExchangeError *err)
{
    snprintf(a->status, sizeof a->status, "%s", ok ? done : err->message);
    a->wide_dir[0] = '\0';
    return ok;
}

void app_wide_dash_template(App *a)
{
    ExchangeError err = { { 0 } };
    char path[APP_PATH];
    const int ok = wide_dash_kit_template(a->dir, path, sizeof path, &err);
    if (ok) snprintf(a->reveal, sizeof a->reveal, "%s", path);
    told(a, ok, "Wide dashboard: the template is in art-source/dash_wide", &err);
}

int app_wide_dash_apply(App *a, const char *png)
{
    ExchangeError err = { { 0 } };
    const int ok = wide_dash_kit_apply(a->dir, png, &err);
    return told(a, ok, "Wide dashboard: picture applied; Build puts it in the car", &err);
}

void app_wide_dash_remove(App *a)
{
    ExchangeError err = { { 0 } };
    const int ok = wide_dash_kit_remove(a->dir, &err);
    told(a, ok, "Wide dashboard: picture removed", &err);
}

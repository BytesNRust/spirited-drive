/* See app_wide_dash.h. */
#include "app_wide_dash.h"
#include "app_kit_textures.h"

#include "studio/dash_psd.h"
#include "studio/dash_piece.h"
#include "studio/wide_dash_kit.h"

#include <stdio.h>
#include <stdlib.h>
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
    char why[200] = "";
    const int made = a->wide_has ? dash_psd_wide_convert(a->dir, stem, why, sizeof why) : 0;   /* the mask PSD painted and saved */
    if (made > 0) snprintf(a->status, sizeof a->status, "Wide dashboard: the mask was made from %s.psd", stem);
    else if (made < 0) snprintf(a->status, sizeof a->status, "%s", why);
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
    app_kit_textures_stop(a);   /* one writer of art-generated at a time */
    const int ok = wide_dash_kit_apply(a->dir, png, &err);
    return told(a, ok, "Wide dashboard: picture applied; Build puts it in the car", &err);
}

void app_wide_dash_remove(App *a)
{
    ExchangeError err = { { 0 } };
    app_kit_textures_stop(a);
    const int ok = wide_dash_kit_remove(a->dir, &err);
    told(a, ok, "Wide dashboard: picture removed", &err);
}

void app_wide_dash_mask_psd(App *a)
{
    ExchangeError err = { { 0 } };
    char stem[16], why[200] = "";
    size_t size = 0;
    uint8_t *bank = wide_dash_kit_stem(a->dir, stem, sizeof stem, &err) ? piece_dash_bank(a->dir, a->export_src.cd, a->car.info.stem, a->car.info.dash_from, &size, &err) : NULL;
    const int ok = bank != NULL && dash_psd_wide_create(a->dir, stem, bank, size, why, sizeof why);
    free(bank);
    if (bank != NULL) snprintf(err.message, sizeof err.message, "%s", why);
    told(a, ok, "Wide dashboard: the PSD is in art-source/dash_wide: paint its mask layer", &err);
}

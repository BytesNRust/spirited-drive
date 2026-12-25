/* See app_dash_own.h. */
#include "app_dash_own.h"

#include "formats/png.h"
#include "studio/dash_new.h"
#include "studio/fsio.h"
#include "studio/wide_dash_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LOOK_EVERY = 150 };   /* frames between looks at the files (about 2.5 s) */

static unsigned serial;   /* never reset, though opening a project replaces the App: no two of its values name the same pictures */

static void read_again(App *a) { a->dash_own.changes = ++serial; }

static const char *const NAMES[] = { "dash.png", "wheel.png" };

void app_dash_own_path(const App *a, int which, char *out, size_t cap)
{
    snprintf(out, cap, "%s/art-source/dash_own/%s", a->dir, NAMES[which]);
}

static void ini_path(const App *a, char *out, size_t cap) { snprintf(out, cap, "%s/art-source/dash_own/dash.ini", a->dir); }

static void points_read(App *a)
{
    char path[APP_PATH + 64];
    ini_path(a, path, sizeof path);
    size_t len = 0;
    ExchangeError err = { { 0 } };
    char *text = (char *)fsio_read_file(path, &len, &err);
    if (text == NULL) dash_points_default(&a->dash_own.p);
    else if (!dash_points_read(text, len, &a->dash_own.p, &err)) {   /* the next save writes over it: what was there is kept */
        dash_points_default(&a->dash_own.p);
        char aside[APP_PATH + 72];
        snprintf(aside, sizeof aside, "%s.bak", path);
        ExchangeError kept = { { 0 } };
        const int ok = fsio_write_file(aside, (const uint8_t *)text, len, 1, &kept);
        snprintf(a->status, sizeof a->status, "dash.ini, %.200s: the points start over%s", err.message, ok ? "; the old file is dash.ini.bak" : "");
    }
    free(text);
}

static int there(const App *a, int which)
{
    char path[APP_PATH + 64];
    app_dash_own_path(a, which, path, sizeof path);
    FILE *f = fopen(path, "rb");
    return f != NULL && fclose(f) == 0;
}

void app_dash_own_refresh(App *a)
{
    const int other = strcmp(a->dash_own.dir, a->dir) != 0;
    if (!other && --a->dash_own.ticks > 0) return;
    if (other) {
        snprintf(a->dash_own.dir, sizeof a->dash_own.dir, "%s", a->dir);
        a->dash_own.open = a->dash_own.ask = 0;
        read_again(a);
        points_read(a);
    }
    a->dash_own.ticks = LOOK_EVERY;
    a->dash_own.has[DASH_OWN_SCREEN] = there(a, DASH_OWN_SCREEN);
    a->dash_own.has[DASH_OWN_WHEEL] = there(a, DASH_OWN_WHEEL);
}

void app_dash_own_open(App *a)
{
    a->dash_own.open = 1;
    read_again(a);
}

int app_dash_own_picture(App *a, int which, const char *png)
{
    app_dash_own_refresh(a);
    ExchangeError err = { { 0 } };
    size_t len = 0;
    uint8_t *bytes = fsio_read_file(png, &len, &err);
    uint32_t w = 0, h = 0;
    int ok = bytes != NULL;
    if (ok && png_size(bytes, len, &w, &h) != PNG_OK) ok = 0, exchange_fail(&err, "%s is not a PNG", png);
    if (ok && which == DASH_OWN_SCREEN && (w != COCKPIT_SCREEN_W || h != COCKPIT_SCREEN_H))
        ok = 0, exchange_fail(&err, "%s is %u x %u: it has to be %d x %d", png, w, h, COCKPIT_SCREEN_W, COCKPIT_SCREEN_H);
    char path[APP_PATH + 64];
    app_dash_own_path(a, which, path, sizeof path);
    ok = ok && fsio_write_file(path, bytes, len, 1, &err);
    free(bytes);
    snprintf(a->status, sizeof a->status, "%s", ok ? "Own dashboard: picture taken" : err.message);
    read_again(a);
    a->dash_own.ticks = 0;
    return ok;
}

int app_dash_own_save(App *a)
{
    char text[512], path[APP_PATH + 64];
    const size_t n = dash_points_write(&a->dash_own.p, text, sizeof text);
    ini_path(a, path, sizeof path);
    ExchangeError err = { { 0 } };
    DashPoints again;   /* a dial folded onto its own centre does not read back: the last file that does is kept */
    const int ok = n != 0 && dash_points_read(text, n, &again, &err) && fsio_write_file(path, (const uint8_t *)text, n, 1, &err);
    if (!ok) snprintf(a->status, sizeof a->status, "Own dashboard: not saved, %.200s", err.message);
    return ok;
}

int app_dash_own_make(App *a, int replace)
{
    ExchangeError err = { { 0 } };
    char stem[16];
    if (!replace && wide_dash_kit_stem(a->dir, stem, sizeof stem, &err)) return a->dash_own.ask = 1, 0;
    a->dash_own.ask = 0;
    if (car_edit_modified(&a->edit)) {   /* Make writes mod.ini: an unsaved card would ask to drop one or the other */
        snprintf(a->status, sizeof a->status, "Save the car first, then Make dashboard");
        return 0;
    }
    if (!app_dash_own_save(a)) return 0;
    char command[] = "dash-new", data_flag[] = "--data", force[] = "--force", dir[APP_PATH + 64], piece[APP_PATH], data[APP_PATH];
    snprintf(piece, sizeof piece, "%s", a->dir);
    snprintf(dir, sizeof dir, "%s/art-source/dash_own", a->dir);
    snprintf(data, sizeof data, "%s", a->export_src.cd);   /* where the donor cars' banks are */
    char *argv[] = { command, piece, dir, data_flag, data, force };
    err.message[0] = '\0';
    const int ok = dash_new_command((int)(sizeof argv / sizeof argv[0]), argv, &err);
    snprintf(a->status, sizeof a->status, "%s", ok ? "Own dashboard: made; Build puts it in the car" : err.message);
    a->wide_dir[0] = '\0';   /* the car has a dashboard of its own now */
    return ok;
}

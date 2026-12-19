#include <string.h>
#include "handheld.h"

enum { WINDOW_W = 960, WINDOW_H = 640, FULLSCREEN_H = 700 };   // the Manager's floating window: a screen that cannot hold it gets the whole screen

static int is(const char *a, const char *b) { return a != NULL && strcmp(a, b) == 0; }

int handheld_screen(const HandheldFacts *f)
{
    if (is(f->forced, "1")) return 1;
    if (is(f->forced, "0")) return 0;
    if (is(f->mode, "bigpicture")) return 1;
    if (is(f->steam_deck, "1")) return 1;
    if (is(f->vendor, "Valve") && (is(f->product, "Jupiter") || is(f->product, "Galileo"))) return 1;   // the Deck's two boards
    if (is(f->video_driver, "kmsdrm")) return 1;   // no window system: the handheld firmwares
    return f->screen_w > 0 && f->screen_h > 0 && (f->screen_w < WINDOW_W || f->screen_h < FULLSCREEN_H);   // the window plus its title bar and a margin
}

float handheld_fit(int screen_w, int screen_h)
{
    if (screen_w <= 0 || screen_h <= 0) return 1.0f;
    const float across = (float)screen_w / WINDOW_W, down = (float)screen_h / WINDOW_H;
    return across < down ? across : down;
}

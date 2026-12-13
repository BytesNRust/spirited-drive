/* See wizard.h. */
#include "wizard.h"

#include <string.h>

enum { GAME_CARS = 8, ORIGINAL_TRACKS = 16, WHOLE_TRACKS = 3 };

const char *wizard_whole_from(int index)
{
    static const char *const FROM[WHOLE_TRACKS] = { "AL", "CY", "CL" };
    return index >= 0 && index < WHOLE_TRACKS ? FROM[index] : NULL;
}

int wizard_bases(int type)
{
    return type == WIZARD_CAR ? GAME_CARS : type == WIZARD_TRACK ? ORIGINAL_TRACKS : 0;
}

void wizard_start(Wizard *w, int mode, int type, int base)
{
    memset(w, 0, sizeof *w);
    w->open = 1;
    w->mode = mode == WIZARD_CLONE ? WIZARD_CLONE : WIZARD_NEW;
    w->type = type == WIZARD_TRACK ? WIZARD_TRACK : WIZARD_CAR;
    w->base[w->type] = base >= 0 && base < wizard_bases(w->type) ? base : 0;
}

WizardCreate wizard_create(const Wizard *w)
{
    WizardCreate c = { WIZARD_NOTHING, 0, NULL };
    if (w->type < 0 || w->type >= WIZARD_TYPES) return c;
    if (w->mode == WIZARD_NEW) {
        c.act = w->type == WIZARD_TRACK ? WIZARD_NEW_TRACK : WIZARD_NEW_EMPTY_CAR;
        return c;
    }
    if (w->tab == WIZARD_MINE) {
        if (w->mine[w->type][0] != '\0') c.act = WIZARD_CLONE_MINE, c.id = w->mine[w->type];
        return c;
    }
    if (w->type == WIZARD_TRACK && w->whole) {
        if (wizard_whole_from(w->track) != NULL) c.act = WIZARD_TRACK_WHOLE, c.index = w->track;
        return c;
    }
    const int base = w->base[w->type];
    if (base < 0 || base >= wizard_bases(w->type)) return c;
    c.act = w->type == WIZARD_CAR ? WIZARD_NEW_CAR : WIZARD_TRACK_FROM_ORIGINAL;
    c.index = base;
    return c;
}

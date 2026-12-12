/* See wizard.h. */
#include "wizard.h"

#include <string.h>

enum { GAME_CARS = 8, ORIGINAL_TRACKS = 16 };

int wizard_bases(int type)
{
    return type == WIZARD_CAR ? GAME_CARS : type == WIZARD_TRACK ? ORIGINAL_TRACKS + 1 : 0;
}

void wizard_start(Wizard *w, int type, int base)
{
    memset(w, 0, sizeof *w);
    w->open = 1;
    w->type = type == WIZARD_TRACK ? WIZARD_TRACK : WIZARD_CAR;
    w->base[w->type] = base >= 0 && base < wizard_bases(w->type) ? base : 0;
}

WizardCreate wizard_create(const Wizard *w)
{
    WizardCreate c = { WIZARD_NOTHING, 0 };
    if (w->type < 0 || w->type >= WIZARD_TYPES) return c;
    const int base = w->base[w->type];
    if (base < 0 || base >= wizard_bases(w->type)) return c;
    if (w->type == WIZARD_CAR) c.act = WIZARD_NEW_CAR, c.index = base;
    else if (base == 0) c.act = WIZARD_NEW_TRACK;
    else c.act = WIZARD_TRACK_FROM_ORIGINAL, c.index = base - 1;
    return c;
}

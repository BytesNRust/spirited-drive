/* port: the Controls Setup's Calibrate page (not in the original's port pages; the original's joystick screen 0043bc00 is dropped): a wheel's steering and
 * pedals shown live as sliders while cal_record.h keeps what they did; a button of the wheel, or Done, stores it. controls_plus.c opens it from the hub and
 * owns its Done, Cancel and drawing around these. */
#ifndef TNFS_CONTROLS_CALIBRATE_H
#define TNFS_CONTROLS_CALIBRATE_H

#include "game/frontend/controls_menu.h"
#include "game/sys/cal_record.h"

enum { CAL_PAGE_PEDALS = 2 };

typedef struct CalPage {
    CalRecord record;
    RawPad now;          /* the last reading */
    int have;            /* a wheel was there to read */
    int primed;          /* `held` holds a reading */
    uint8_t held[RAW_MAX_BUTTONS];
    int pressed;         /* a button newly pressed, not yet released */
    int finished;        /* it was released: the player is done */
} CalPage;

/* 1 when `raw` is a device this page measures: a wheel or pedals, not a gamepad */
int calibrate_wheel(const RawPad *raw);
void calibrate_start(CalPage *p);
/* one reading of the device; 1 when something on the page changed */
int calibrate_poll(CalPage *p, const ControlsMenuOps *o);
/* the page's words and sliders over the background already drawn (`palette`: its colours) */
void calibrate_draw(const CalPage *p, const ControlsMenuOps *o, const uint8_t *palette);
/* what was measured, put in the screen's controls; a device left on Auto is chosen (the measures apply to the chosen one) */
void calibrate_store(const CalPage *p, const ControlsMenuState *st, const ControlsMenuOps *o);

#endif

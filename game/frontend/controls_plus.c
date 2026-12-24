/* port: the controls screen's additions; see controls_plus.h. Page 2 lists the keyboard's driving keys, page 3 the
 * game controller's actions with their sources and "Defaults", page 4 its dead zone, sensitivity, force feedback and "Defaults"; the
 * pages 2..4 say under the title which device they set. Each page is a loop over the same ops as
 * controls_menu.c (00413cb0) and behaves like it: the arrows move, Space / Enter / the left button choose, Escape
 * cancels, the idle deadline and the right button leave. */
#include "game/frontend/controls_plus.h"


#include "game/frontend/page_arrows.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/sys/port_log.h"

#include "game/frontend/controls_plus_private.h"

int wheel_buttons_page;

int controls_plus_bar(const PortControls *c, const RawPad *raw, int bar)
{
    if (c == NULL || raw == NULL || bar < 0 || bar >= BAR_COUNT) return 0;
    const VirtualPad v = control_map_apply(c, raw);
    if (bar == BAR_STEER && v.fine != VIRTUAL_NO_FINE) {   /* a wheel: its fine steering, as the race reads it, not the car's 33 steps (a few degrees from the centre read 0 until the first step, then jumped) */
        const long long f = v.fine;
        return (int)((f * 100 + (f < 0 ? -16383 : 16383)) / 32767);
    }
    if (bar == BAR_STEER) return (int)((v.axis[0] - 0x8000) * 100 / (v.axis[0] > 0x8000 ? 0x7fff : 0x8000));   /* the centre is 0x8000: a step less to the right than to the left */
    const int32_t released = 0xffff, at = v.axis[bar == BAR_GAS ? 2 : 3];
    return (int)((released - at) * 100 / (released - 1));   /* floored is 1, not 0: twice control_map's 0x7fff */
}

int controls_plus_travel(const PortControls *c, const RawPad *raw, int bar)
{
    if (c == NULL) return 0;
    PortControls plain = *c;
    plain.deadzone = 0, plain.sensitivity = 100, plain.endstop = 100, plain.speedsteer = 0, plain.curve = CURVE_ORIGINAL;
    for (int k = 0; k < PEDAL_COUNT; k++) plain.pedal[k].deadzone = 0, plain.pedal[k].endstop = 100, plain.pedal[k].linearity = 100;
    return controls_plus_bar(&plain, raw, bar);
}

/* a wheel's curve by place: Linear, Soft, Very soft (a saved Original or Auto: the first) */
static int wheel_curve(int curve) { return curve == CURVE_VERY_SOFT ? 2 : curve == CURVE_SOFT ? 1 : 0; }
static const int WHEEL_CURVE_AT[3] = { CURVE_LINEAR, CURVE_SOFT, CURVE_VERY_SOFT };

int controls_plus_tune_on(PortControls *c, int which, int direction, int wheel)
{
    if (!wheel || which != TUNE_CURVE) return controls_plus_tune(c, which, direction);
    const int now = wheel_curve(c->curve), next = now + (direction < 0 ? -1 : 1);
    if (next < 0 || next > 2) return 0;
    c->curve = WHEEL_CURVE_AT[next], c->custom = 1;
    return 1;
}

void controls_plus_tune_text_on(const PortControls *c, int which, int wheel, char out[16])
{
    if (!wheel || which != TUNE_CURVE) {
        controls_plus_tune_text(c, which, out);
        return;
    }
    snprintf(out, 16, "%s", CURVE_NAME[WHEEL_CURVE_AT[wheel_curve(c->curve)]]);
}

int controls_plus_tune(PortControls *c, int which, int direction)
{
    if (which < 0 || which >= TUNE_ALL) return 0;
    int *v = tune_field(c, which);
    const int fine = which == TUNE_FORCE && (direction < 0 ? *v <= FORCE_FINE : *v < FORCE_FINE);   /* port: the force moves 1 % at a time below 20 % */
    int next = *v + (direction < 0 ? -1 : 1) * (fine ? 1 : TUNE_STEP[which]);
    const int low = tune_low(c, which), high = tune_high(c, which);
    if (next < low) next = low;
    if (next > high) next = high;
    if (is_pedal_curve(which)) {
        const int name = pedal_curve(tune_value(c, which)) + (direction < 0 ? -1 : 1);
        next = name < 0 || name >= PEDAL_CURVES ? *v : PEDAL_CURVE_AT[name];
    }
    const int moved = next != *v;
    *v = next;
    if (moved) c->custom = 1;
    return moved;
}

void controls_plus_tune_text(const PortControls *c, int which, char out[16])
{
    out[0] = '\0';
    if (which < 0 || which >= TUNE_ALL) return;
    const int v = tune_value(c, which);
    if (which == TUNE_CURVE) snprintf(out, 16, "%s", CURVE_NAME[v]);
    else if (is_pedal_curve(which)) snprintf(out, 16, "%s", CURVE_NAME[CURVE_LINEAR + (pedal_curve(v) == 0 ? 0 : pedal_curve(v) + 1)]);   /* past Original */
    else if (which == TUNE_ROTATION) snprintf(out, 16, "%d deg", v);
    else snprintf(out, 16, "%d%%", v);
}


void controls_plus_nav(const ControlsMenuOps *o, int page, int lit)
{
    const PageNavOps nav = nav_ops(o, page > 0);
    page_nav_draw(&nav, page, PAGES, lit);
}

int controls_plus_nav_lit(const ControlsMenuOps *o, int page)
{
    const PageNavOps nav = nav_ops(o, page > 0);
    return page_nav_lit(&nav, page, PAGES);
}

int controls_plus_nav_hit(const ControlsMenuOps *o)
{
    return o->pointer_in_rect(o->ctx, CONTROLS_NAV_X0, CONTROLS_NAV_X1, CONTROLS_NAV_Y0, CONTROLS_NAV_Y1);
}

static void drain(const ControlsMenuOps *o)
{
    while (o->key(o->ctx) != 0) o->music(o->ctx);
}

/* an action's row asked for a source: Escape or CAPTURE_WAIT ticks of nothing leave it as it was. `add`: as a second
 * source (the row keeps its first); else it replaces both. */
static void capture(Run *r, int act, int add, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    RawPad rest, now;
    ControlsDevice list[DEVICES_MAX];
    const int devices = o->plus_device_raw != NULL ? device_list(o, list) : 0;
    const int several = devices >= 2;   /* with two or more, every one is watched and the one that moves is the one chosen */
    RawPad rests[DEVICES_MAX];
    int have_dev[DEVICES_MAX] = { 0 }, winner = -1;
    int have;
    if (several) {
        have = 0;
        for (int i = 0; i < devices; i++) have_dev[i] = o->plus_device_raw(o->ctx, i, &rests[i]) != 0, have |= have_dev[i];
    } else have = read_pad(st, o, &rest);
    r->have_pad = have;
    ControlSource got = { SRC_NONE, 0, 0, 0 };
    r->capturing = act;
    cp_draw(r, st, o);
    o->deadline_set(o->ctx, CAPTURE_WAIT);
    while (got.kind == SRC_NONE && !o->deadline_passed(o->ctx)) {
        o->music(o->ctx);
        if ((uint16_t)o->key(o->ctx) == ESCAPE) break;
        if (several) {
            for (int i = 0; i < devices && got.kind == SRC_NONE; i++)
                if (have_dev[i] && o->plus_device_raw(o->ctx, i, &now)) {
                    got = control_map_detect(&rests[i], &now, 0);
                    if (got.kind != SRC_NONE) winner = i;
                }
        } else if (have && read_pad(st, o, &now)) got = control_map_detect(&rest, &now, 0);
    }
    drain(o);
    o->deadline_set(o->ctx, WAIT);   /* the screen's idle wait again: a capture's may have run out */
    r->capturing = -1;
    if (got.kind != SRC_NONE) {
        PortControls *c = st->plus->port;
        int same_as_used = 0;   /* a twin entry of the device in use (a driver's second one) is not another device */
        for (int i = 0; winner >= 0 && i < devices; i++)
            if (list[i].in_use && strcmp(list[i].guid, list[winner].guid) == 0) same_as_used = 1;
        if (winner >= 0 && !same_as_used && strcmp(list[winner].guid, c->pad_guid) != 0) {   /* another device moved: it is the one the game plays with from now */
            snprintf(c->pad_guid, sizeof c->pad_guid, "%s", list[winner].guid), snprintf(c->pad_name, sizeof c->pad_name, "%s", list[winner].name);
            take_device(st, o);
        }
        PortControls base = *c;
        int slot = 0;
        ControlSource gave_up = { SRC_NONE, 0, 0, 0 };   /* what the row had: the action that had `got` is given it */
        if (add && c->bind[act][0].kind != SRC_NONE) slot = 1;
        else base.bind[act][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
        if (slot == 0) gave_up = c->bind[act][0], base.bind[act][0] = (ControlSource){ SRC_NONE, 0, 0, 0 };
        *c = control_map_swap(&base, (PortAction)act, slot, got, gave_up);
        *c = control_map_mirror_half(c, (PortAction)act, got);   /* a stick pushed one way binds the other half to the other side */
        c->custom = 1;
        o->sound(o->ctx, CHOSEN);
    }
    r->redraw = 1;
}

/* a key row asked for a key: any key that is not the game's own (port_controls_key_reserved: refused, the row says so)
 * pressed after the capture began, Escape or CAPTURE_WAIT ticks of nothing leave the row as it was. A key another row
 * had is taken from it. */
static void capture_key(Run *r, PortKey key, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    enum { FIRST_KEY = 1, LAST_KEY = 0x58 };
    uint8_t rest[LAST_KEY + 1] = { 0 };
    for (int code = FIRST_KEY; code <= LAST_KEY; code++) rest[code] = o->plus_key_down(o->ctx, code) != 0;
    int got = 0;
    r->capturing = (int)key;
    r->notice = NULL;
    cp_draw(r, st, o);
    o->deadline_set(o->ctx, CAPTURE_WAIT);
    while (got == 0 && !o->deadline_passed(o->ctx)) {
        o->music(o->ctx);
        if ((uint16_t)o->key(o->ctx) == ESCAPE) break;
        for (int code = FIRST_KEY; code <= LAST_KEY && got == 0; code++) {
            const int down = o->plus_key_down(o->ctx, code) != 0;
            if (down && !rest[code] && !port_controls_key_reserved(code)) got = code;
            else if (down && !rest[code] && r->notice == NULL) r->notice = "Key not available", cp_draw(r, st, o);
            rest[code] = down;
        }
    }
    drain(o);
    o->deadline_set(o->ctx, WAIT);   /* the screen's idle wait again: a capture's may have run out */
    r->capturing = -1;
    r->notice = NULL;
    if (got != 0) {
        port_controls_set_key(st->plus->port, r->key_defaults, key, got);
        o->sound(o->ctx, CHOSEN);
    }
    r->redraw = 1;
}

static void clear_action(Run *r, int act, const ControlsMenuState *st)
{
    PortControls *c = st->plus->port;
    c->bind[act][0] = c->bind[act][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    c->custom = 1;
    r->redraw = 1;
}

static void mark_page(int page)
{
    static const char *const NAME[HELP_PAGE + 1] = { "controls_hub", "controls_keyboard", "controls_actions", "controls_tune", "controls_pedals", "controls_force", "controls_hotkeys", "controls_help" };
    port_log("mark:screen=%s\n", NAME[page]);   /* port: the headless walk (tools/menu_walk.sh) waits for it */
}

/* level 2: one of the three pages, from the hub's row; the controls as they are now are what its Cancel puts back */
static void enter_page(Run *r, int page, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    r->entry = *st->plus->port;
    r->page = page;
    mark_page(page);
    r->selected = 0;
    r->redraw = 1;
    r->fade = 1;
    r->notice = NULL;
    if (has_bars(r) && r->test_have) r->selected = bar_row(r);   /* the tuning pages open on their test area */
    move_to(r, r->selected, o);
}

/* Controller tuning's next or previous page, round: the same visit, so what Cancel puts back stays */
static void turn_page(Run *r, int direction, const ControlsMenuOps *o)
{
    r->page = TUNE_PAGE + (r->page - TUNE_PAGE + direction + TUNE_PAGES) % TUNE_PAGES;
    mark_page(r->page);
    r->selected = nav_row(r);
    r->notice = NULL;
    r->redraw = 1;
    r->fade = 1;
    move_to(r, r->selected, o);
}

/* back to the hub, on the row that opened the page; `keep` 0 puts the page's changes back (its Cancel) */
static void leave_page(Run *r, int keep, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    int row = HUB_KEYBOARD;   /* a HUB_ id until the search is over */
    const int opened = tune_page(r) ? TUNE_PAGE : r->page;
    for (int i = 0; i < HUB_ROWS; i++)
        if (HUB_ROW_PAGE[i] == opened) row = i;
    if (!keep) {
        const int moved = strcmp(st->plus->port->pad_guid, r->entry.pad_guid) != 0;   /* a capture another device won chose it */
        if (moved && o->plus_choose != NULL) o->plus_choose(o->ctx, r->entry.pad_guid);
        *st->plus->port = r->entry;   /* after the choice: the page's controls are the entry device's */
    }
    r->page = HUB_PAGE;
    mark_page(HUB_PAGE);
    r->selected = row;
    r->redraw = 1;
    r->fade = 1;
    move_to(r, row, o);
}

/* Done keeps and Cancel undoes, and either goes up a level: on a page to the hub, at the hub out of the screen (the caller puts everything back on Cancel) */
static void done(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    if (r->page == HUB_PAGE) r->result = CONTROLS_PAGE_DONE;
    else leave_page(r, 1, st, o);
}

static void cancel(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    if (r->page == HUB_PAGE) {
        r->result = CONTROLS_PAGE_CANCEL;
        if (o->plus_choose != NULL && strcmp(st->plus->port->pad_guid, r->start_guid) != 0) o->plus_choose(o->ctx, r->start_guid);   /* the caller puts the setting back; the game plays with it again at once */
    }
    else leave_page(r, 0, st, o);
}

/* Restore all defaults: the keyboard, the bindings and the tuning (the device choice is not a default and stays) */
static void restore_all(Run *r, const ControlsMenuState *st)
{
    PortControls defaults = port_controls_defaults();   /* custom 0: as without a controls.cfg */
    memcpy(defaults.pad_guid, st->plus->port->pad_guid, sizeof defaults.pad_guid);   /* the device chosen is not a default */
    memcpy(defaults.pad_name, st->plus->port->pad_name, sizeof defaults.pad_name);
    *st->plus->port = defaults;
    port_controls_reset_keys(st->plus->port);     /* config.dat's keys again */
    r->redraw = 1;
}

/* one push lasts FORCE_PUSH deadline ticks; the music goes on */
static void force_wait(const ControlsMenuOps *o)
{
    o->deadline_set(o->ctx, FORCE_PUSH);
    while (!o->deadline_passed(o->ctx)) o->music(o->ctx);
}

/* a feedback row's Test: that effect alone, at the page's strengths (drive_joy_forces_test's steps; then 2, which lets the device go). The strength and a wheel's steering
 * force push one way and the other; -1: nothing to try on that device */
static void try_row(Run *r, int row, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    static const int WHEEL[][TRY_STEPS] = { { 0, 1 }, { 0, 1 }, { FORCE_STEP_CENTRING, -1 }, { FORCE_STEP_CENTRING + 1, -1 }, { FORCE_STEP_CENTRING + 2, -1 }, { FORCE_STEP_IMPACT, -1 }, { -1, -1 }, { FORCE_STEP_IMPACT + 1, -1 } };
    static const int PAD[][TRY_STEPS] = { { 0, 1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { FORCE_STEP_CENTRING + 2, -1 }, { FORCE_STEP_IMPACT, -1 }, { 0, 1 }, { -1, -1 } };
    const int *const steps = (r->wheel ? WHEEL : PAD)[row];
    r->test_note_row = row;
    r->test_note = steps[0] < 0 ? (r->wheel ? "Gamepad only" : "Wheel only") : NULL;
    r->redraw = 1;
    if (steps[0] < 0) return;
    if (o->plus_forces == NULL || o->plus_forces(o->ctx, st->plus->port, steps[0]) == 0) {
        r->test_note = "Not supported";
        return;
    }
    force_wait(o);
    for (int i = 1; i < TRY_STEPS && steps[i] >= 0; i++) {
        o->plus_forces(o->ctx, st->plus->port, steps[i]);
        force_wait(o);
    }
    o->plus_forces(o->ctx, st->plus->port, 2);
    drain(o);
    o->deadline_set(o->ctx, WAIT);   /* the screen's idle wait again: the push's ran out */
}

/* a tuning page's Defaults: its own values only */
static void page_defaults(Run *r, const ControlsMenuState *st)
{
    PortControls *const c = st->plus->port;
    const PortControls d = port_controls_defaults();
    if (r->page == TUNE_PAGE) c->deadzone = d.deadzone, c->sensitivity = d.sensitivity, c->endstop = d.endstop, c->curve = d.curve, c->speedsteer = d.speedsteer;
    else if (r->page == PEDALS_PAGE) memcpy(c->pedal, d.pedal, sizeof c->pedal);
    else c->ffb_strength = d.ffb_strength, c->rumble_strength = d.rumble_strength, c->ffb_road = d.ffb_road, c->ffb_impacts = d.ffb_impacts, c->ffb_invert = d.ffb_invert,
         c->ffb_steer = d.ffb_steer, c->ffb_centring = d.ffb_centring, c->ffb_slip = d.ffb_slip, c->ffb_weight = d.ffb_weight, c->ffb_min = d.ffb_min;
    if (!tuning_changed(c) && !pedals_changed(c) && !force_changed(c) && !buttons_changed(c) && !hotkeys_changed(c)) c->custom = 0;   /* nothing of the player's left: as without a controls.cfg */
    r->redraw = 1;
}

/* the mouse is on the selected row's "Test" word */
static int on_try_word(const Run *r, const ControlsMenuOps *o)
{
    const int top = row_y(r, r->selected) - 2;
    return o->pointer_in_rect(o->ctx, TRY_X - TRY_OUT, TRY_X + o->plus_text_width(o->ctx, "Test") + TRY_OUT, top, top + ROW_TALL + 2);
}

/* Space, Enter or the left button */
static void choose(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o, int by_mouse)
{
    o->pointer_click(o->ctx);
    if (r->armed) {
        o->sound(o->ctx, CHOSEN);
        if (r->selected == done_row(r)) done(r, st, o);
        else if (r->selected == cancel_row(r)) cancel(r, st, o);
        else if (r->selected == nav_row(r)) {
            const PageNavOps nav = nav_ops(o, r->bgnd->ready);
            turn_page(r, page_nav_lit(&nav, 1, TUNE_PAGES) == 1 ? -1 : 1, o);
        }
        else if (r->page == HUB_PAGE) {
            const int id = r->selected;
            if (id == HUB_TEST) {}   /* only a line to read */
            else if (id == HUB_RESTORE) restore_all(r, st);
            else if (id == HUB_FOLDER) {
                if (o->plus_open_folder != NULL) o->plus_open_folder(o->ctx);
            }
            else if (id == HUB_DEVICE) step_device(r, 1, st, o);
            else if (id == HUB_TYPE) step_type(r, 1, st);
            else enter_page(r, HUB_ROW_PAGE[id], st, o);
        } else if (r->page == KEYBOARD_PAGE && r->selected == key_rows(r)) {
            port_controls_reset_keys(st->plus->port);   /* config.dat's keys again */
            r->redraw = 1;
        } else if (r->page == KEYBOARD_PAGE) capture_key(r, (PortKey)r->selected, st, o);
        else if (bind_page(r) && r->selected == bind_rows(r)) {
            PortControls *const c = st->plus->port;   /* this page's bindings only: the tuning, the keyboard, the device and the other bindings' page are others' */
            const PortControls d = port_controls_defaults();   /* this page's actions only */
            for (int a = 0; a < ACT_COUNT; a++)
                if (is_hotkey(a) == (r->page == HOTKEY_PAGE)) memcpy(c->bind[a], d.bind[a], sizeof c->bind[a]);
            if (!tuning_changed(c) && !pedals_changed(c) && !buttons_changed(c) && !hotkeys_changed(c) && !force_changed(c)) c->custom = 0;   /* nothing of the player's left: as without a controls.cfg */
            r->redraw = 1;
        } else if (bind_page(r)) capture(r, (int)act_of(r, r->selected), 0, st, o);
        else if (r->selected == tune_rows(r)) {
            page_defaults(r, st);
        } else if (on_bars(r, r->selected)) {   /* the test area: nothing to choose */
        } else if (is_effect_row(r, r->selected) && (!by_mouse || on_try_word(r, o))) {
            try_row(r, r->selected, st, o);
        } else if (is_invert_row(r, r->selected)) {
            toggle_invert(r, st, o);
        } else {   /* a tuning row: one step up, from the top back to the bottom */
            if (!controls_plus_tune_on(st->plus->port, tune_id(r, r->selected), 1, r->wheel)) {
                *tune_field(st->plus->port, tune_id(r, r->selected)) = tune_low(st->plus->port, tune_id(r, r->selected));
                st->plus->port->custom = 1;
            }
            r->redraw = 1;
        }
    }
    o->ticks(o->ctx);
    r->released = r->armed = 0;
    r->rest = 0;
}

/* a gamepad's left stick held out with no D-pad button down: the menu's arrows come from it */
static int stick_held(const ControlsMenuOps *o)
{
    RawPad now;
    if (o->pad_raw(o->ctx, &now) == 0 || !now.gamepad) return 0;
    for (int b = DPAD_FIRST; b <= DPAD_LAST && b < now.buttons; b++)
        if (now.button[b]) return 0;
    return now.axis[0] > STICK_HELD || now.axis[0] < -STICK_HELD || now.axis[1] > STICK_HELD || now.axis[1] < -STICK_HELD;
}

/* a key other than the choosing ones */
static void step(Run *r, uint16_t k, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    const int on_item = r->selected >= done_row(r);
    if (on_bars(r, r->selected) && k != ESCAPE && stick_held(o)) return;   /* the test area: the stick's arrows are what is being tested */
    if (k == ESCAPE) {
        o->sound(o->ctx, CHOSEN);
        cancel(r, st, o);
    } else if (r->page == HELP_PAGE && (k == UP || k == DOWN)) {   /* the help page: Done and Cancel are its only rows */
        o->pointer_off(o->ctx);
        select_row(r, r->selected == done_row(r) ? cancel_row(r) : done_row(r), o);
        move_to(r, r->selected, o);
    } else if (k == UP || k == DOWN) {
        o->pointer_off(o->ctx);
        const int count = cancel_row(r);   /* the rows and Done; Cancel is reached from Done with Left / Right */
        const int from = r->selected >= done_row(r) ? done_row(r) : r->selected;
        select_row(r, k == DOWN ? (from + 1) % count : (from + count - 1) % count, o);
        move_to(r, r->selected, o);
    } else if (on_item && (k == LEFT || k == RIGHT)) {
        o->pointer_off(o->ctx);
        int next = r->selected == done_row(r) ? cancel_row(r) : done_row(r);
        if (tune_page(r)) {   /* Done, the page number, Cancel */
            const int order[3] = { done_row(r), nav_row(r), cancel_row(r) };
            const int at = r->selected == order[0] ? 0 : r->selected == order[1] ? 1 : 2;
            next = order[(at + (k == RIGHT ? 1 : 2)) % 3];
        }
        select_row(r, next, o);
        move_to(r, r->selected, o);
    } else if (r->page == HUB_PAGE && r->selected == HUB_DEVICE && (k == LEFT || k == RIGHT)) {
        step_device(r, k == RIGHT ? 1 : -1, st, o);
    } else if (r->page == HUB_PAGE && r->selected == HUB_TYPE && (k == LEFT || k == RIGHT)) {
        step_type(r, k == RIGHT ? 1 : -1, st);
        o->sound(o->ctx, CHOSEN);
    } else if (is_invert_row(r, r->selected) && (k == LEFT || k == RIGHT)) {
        toggle_invert(r, st, o);
        o->sound(o->ctx, CHOSEN);
    } else if (tune_page(r) && r->selected < tune_rows(r) && (k == LEFT || k == RIGHT)) {
        controls_plus_tune_on(st->plus->port, tune_id(r, r->selected), k == RIGHT ? 1 : -1, r->wheel);
        o->sound(o->ctx, CHOSEN);
        r->redraw = 1;
    } else if (r->page == KEYBOARD_PAGE && r->selected < key_rows(r) && k == DELETE) {
        port_controls_set_key(st->plus->port, r->key_defaults, (PortKey)r->selected, 0);   /* none */
        r->redraw = 1;
    } else if (bind_page(r) && r->selected < bind_rows(r) && (k == DELETE || k == INSERT)) {
        if (k == DELETE) clear_action(r, (int)act_of(r, r->selected), st);
        else capture(r, (int)act_of(r, r->selected), 1, st, o);
    }
    o->ticks(o->ctx);
    r->armed = 0;
    r->rest = 0;
}

static void apply_changes(const ControlsMenuState *st, const ControlsMenuOps *o, PortControls *applied)
{
    if (o->plus_apply == NULL || memcmp(applied, st->plus->port, sizeof *applied) == 0) return;
    memcpy(applied, st->plus->port, sizeof *applied);
    o->plus_apply(o->ctx, applied);
}

ControlsPageResult controls_plus_run(const ControlsMenuState *st, const ControlsMenuOps *o, int32_t bank)
{
    static Bgnd bgnd;   /* 300 KB: not on the stack */
    RawPad pad;
    bgnd.ready = o->plus_bgnd != NULL && o->plus_bgnd_shape != NULL &&
                 o->plus_bgnd(o->ctx, bgnd.pixels, bgnd.palette) != 0;
    const int32_t options = o->load_art(o->ctx, "option/options.qfs");
    /* not armed: the key that turned the page may still be down */
    Run r = { .page = HUB_PAGE, .redraw = 1, .released = *st->buttons == 0, .capturing = -1, .gamepad = 1,
              .result = -1, .bank = bank, .options = options, .bgnd = &bgnd,
              .three = st->plus->port_three_pages != 0, .hide_look_back = st->plus->hide_look_back != 0, .restomod = st->plus->restomod != 0 };
    snprintf(r.start_guid, sizeof r.start_guid, "%s", st->plus->port->pad_guid);
    mark_page(HUB_PAGE);
    if (read_pad(st, o, &pad)) r.gamepad = pad.gamepad, r.auto_linear = !pad.gamepad || pad.wheel, r.wheel = pad.wheel != 0, r.test_have = 1, r.test_rest = pad, r.menu_wheel = pad.wheel && !pad.gamepad;
    wheel_buttons_page = r.menu_wheel;
    if (st->controls != NULL && st->german != NULL) port_controls_key_defaults(st->controls, *st->german, r.key_defaults);
    move_to(&r, r.selected, o);
    PortControls applied;   /* what the game plays with: a change on a page is given to it at once, not when the screen is left */
    memcpy(&applied, st->plus->port, sizeof applied);
    do {
        apply_changes(st, o, &applied);
        follow(&r, o);
        if (r.redraw) cp_draw(&r, st, o);
        if (!r.armed) {
            r.rest += o->ticks(o->ctx);
            if ((int16_t)r.rest > REST) r.armed = 1;
        }
        if (*st->pointer_active) *st->buttons = (int16_t)o->pointer_buttons(o->ctx);
        if (*st->buttons == 0) r.released = 1;
        o->pointer_activate_if_moved(o->ctx);
        uint16_t k = (uint16_t)o->key(o->ctx);
        if (r.page == HUB_PAGE) poll_test(&r, o, st);
        else if (tune_page(&r)) poll_bars(&r, o, st);
        /* on Test the controller's accept and cancel (they arrive as Enter, Space and Escape, with a pad button held) only show on its line */
        if (r.page == HUB_PAGE && r.selected == HUB_TEST && r.pad_down && (k == SPACE || k == ENTER || k == ESCAPE)) {
            r.armed = 1;
        } else if (k == SPACE || k == ENTER || (*st->buttons == LEFT_BUTTON && r.released)) {
            choose(&r, st, o, k != SPACE && k != ENTER);
        } else if (k == 0) {
            r.armed = 1;
        } else if (r.armed) {
            step(&r, k, st, o);
        }
        o->music(o->ctx);
        if (*st->net_off == 0) o->net_sync(o->ctx);
        if (r.result < 0 && (*st->buttons == RIGHT_BUTTON && r.released)) {   /* the right button is the Done of the level */
            o->sound(o->ctx, CHOSEN);
            r.released = 0;
            done(&r, st, o);
        } else if (r.result < 0 && (o->deadline_passed(o->ctx) || *st->quit == 1)) {   /* the idle deadline and quit: Done for the whole screen */
            o->sound(o->ctx, CHOSEN);
            r.result = CONTROLS_PAGE_DONE;
        }
    } while (r.result < 0);
    apply_changes(st, o, &applied);
    if (options != 0) o->free(o->ctx, options);
    return (ControlsPageResult)r.result;
}

/* The controls screen's drawing: its words, the hub, the rows and the live bars (split out of controls_plus.c, which runs the pages;
 * controls_plus_private.h is what they share). */
#include "game/frontend/controls_plus_private.h"

/* the room a hub row's triangle takes at the right edge */
static int hub_arrow_room(const ControlsMenuOps *o)
{
    int32_t w = 0, h = 0;
    return o->plus_arrow != NULL && o->plus_arrow_size != NULL && o->plus_arrow_size(o->ctx, 1, &w, &h) ? w + HUB_ARROW_GAP + 4 : 16;
}

static void draw_hub(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    static const char *const LABEL[HUB_ROWS] = { "Assignments", "Hotkeys", "Device", "Device type", "Test", "Assignments", "Tuning", "Hotkeys", "Restore all defaults", "Open the controls folder" };
    char value[64];
    if (o->plus_header != NULL) {
        o->plus_header(o->ctx, "Keyboard", LABEL_X, HUB_HEADER_KEYBOARD_Y, VALUE_RIGHT - LABEL_X);
        o->plus_header(o->ctx, "Controller", LABEL_X, HUB_HEADER_CONTROLLER_Y, VALUE_RIGHT - LABEL_X);
    } else {
        words(o, STYLE_RED, "Keyboard", LABEL_X, HUB_HEADER_KEYBOARD_Y);
        words(o, STYLE_RED, "Controller", LABEL_X, HUB_HEADER_CONTROLLER_Y);
    }
    for (int shown = 0; shown < rows(r); shown++) {
        const int row = shown, lit = r->selected == shown, y = row_y(r, shown);
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, LABEL[row], LABEL_X, y);
        if (row == HUB_DEVICE) {
            const int good = device_text(st, o, value, sizeof value);
            if (!good) words(o, STYLE_RED, value, VALUE_RIGHT - o->plus_text_width(o->ctx, value), y);   /* none connected, or the chosen one not there */
            else text_right(o, lit, value, VALUE_RIGHT, y);
        } else if (row == HUB_TYPE) {
            static const char *const TYPE[DEVICE_TYPES] = { "Auto", "Wheel", "Gamepad" };
            const int type = st->plus->port->device_type;
            text_right(o, lit, TYPE[type >= 0 && type < DEVICE_TYPES ? type : DEVICE_AUTO], VALUE_RIGHT, y);
        } else if (row == HUB_TEST) {
            if (!r->test_have) {
                static const char NONE[] = "No controller";
                words(o, STYLE_RED, NONE, VALUE_RIGHT - o->plus_text_width(o->ctx, NONE), y);
            } else if (r->test_last.kind != SRC_NONE) {
                control_map_source_name(&r->test_last, r->gamepad, value, sizeof value);
                text_right(o, lit, value, VALUE_RIGHT, y);
            }
        } else if (row == HUB_HELP) {
            text_right(o, lit, "Default", VALUE_RIGHT - hub_arrow_room(o) + 12, y);   /* always Default: the race's keys are fixed */
            row_arrow(o, lit, y);   /* it opens the help page */
        } else if (row != HUB_RESTORE && row != HUB_FOLDER) {
            const char *const summary = hub_changed(st->plus->port, row) ? "Changed" : "Default";
            text_right(o, lit, summary, VALUE_RIGHT - hub_arrow_room(o) + 12, y);
            row_arrow(o, lit, y);
        }
    }
}

static void draw_row(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o, int row)
{
    char value[64];
    const int lit = r->selected == row, y = row_y(r, row);
    if (r->page == KEYBOARD_PAGE) {
        if (row == key_rows(r)) {
            words(o, lit ? STYLE_YELLOW : STYLE_CREAM, "Defaults", LABEL_X, y);
            return;
        }
        const char *const label = port_controls_key_name((PortKey)row);
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, label, LABEL_X, y);
        if (r->capturing != row) row_note(o, label, row == PKEY_NITRO ? NITRO_NOTE : row == PKEY_LOOK_BACK ? LOOK_BACK_NOTE : NULL, y);
        if (r->capturing == row) snprintf(value, sizeof value, "%s", r->notice != NULL ? r->notice : "Press a key...");
        else key_text(r, st, o, (PortKey)row, value, sizeof value);
        if (r->capturing != row && port_controls_key(st->plus->port, r->key_defaults, (PortKey)row) == 0)
            words(o, STYLE_RED, value, VALUE_RIGHT - o->plus_text_width(o->ctx, value), y);   /* a control with no key */
        else text_right(o, lit, value, VALUE_RIGHT, y);
    } else if (bind_page(r) && row == bind_rows(r)) {
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, "Defaults", LABEL_X, y);
    } else if (bind_page(r)) {
        const PortAction act = act_of(r, row);
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, control_map_action_name(act), LABEL_X, y);
        if (r->capturing != (int)act)
            row_note(o, control_map_action_name(act), act == ACT_NITRO ? NITRO_NOTE : act == ACT_LOOK_BACK ? LOOK_BACK_NOTE : (act == ACT_MIRROR || act == ACT_RADAR || act == ACT_STATS || act == ACT_TACH) && !r->restomod ? RESTOMOD_NOTE : NULL, y);
        if (r->capturing == (int)act) {
            /* the long prompt runs into a long label (Analog steering) from the right: the shorter one then */
            const char *const prompt = o->plus_text_width(o->ctx, control_map_action_name(act)) + o->plus_text_width(o->ctx, PROMPT_LONG) +
                                               PROMPT_GAP > VALUE_RIGHT - LABEL_X ? PROMPT_SHORT : PROMPT_LONG;
            snprintf(value, sizeof value, "%s", r->have_pad ? prompt : "No controller found");
        } else if ((act == ACT_MENU_ACCEPT || act == ACT_MENU_BACK) && st->plus->port->bind[act][0].kind == SRC_NONE && st->plus->port->bind[act][1].kind == SRC_NONE)
        {   /* none of its own: the wheel's first two buttons and the gear paddle (control_map_menu), shown as the defaults they are */
            char paddle[40];
            control_map_source_name(&st->plus->port->bind[act == ACT_MENU_ACCEPT ? ACT_GEAR_UP : ACT_GEAR_DOWN][0], r->gamepad, paddle, sizeof paddle);
            char first[16];
            snprintf(first, sizeof first, "Button %d", act == ACT_MENU_ACCEPT ? 0 : 1);
            if (st->plus->port->bind[act == ACT_MENU_ACCEPT ? ACT_GEAR_UP : ACT_GEAR_DOWN][0].kind == SRC_NONE || strcmp(first, paddle) == 0)
                snprintf(value, sizeof value, "%s", first);
            else
                snprintf(value, sizeof value, "%s, %s", first, paddle);
        }
        else
            control_map_binding_text(st->plus->port, act, r->gamepad, value, sizeof value);
        text_right(o, lit, value, VALUE_RIGHT, y);
    } else if (on_bars(r, row)) {
        return;   /* draw_bars' */
    } else if (is_invert_row(r, row)) {
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, "Invert FFB", LABEL_X, y);
        text_right(o, lit, control_map_ffb_inverted(st->plus->port, wheel_now(st, o)) ? "On" : "Off", PERCENT_RIGHT, y);
    } else if (row < tune_rows(r)) {
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, TUNE_LABEL[tune_id(r, row)], LABEL_X, y);
        controls_plus_tune_text_on(st->plus->port, tune_id(r, row), r->wheel, value);
        if (tune_id(r, row) == TUNE_CURVE && !r->wheel && tune_value(st->plus->port, TUNE_CURVE) == CURVE_AUTO && r->test_have)
            snprintf(value, sizeof value, "Auto (%s)", r->auto_linear ? "Linear" : "Original");
        text_right(o, lit, value, r->page == FORCE_PAGE ? PERCENT_RIGHT : VALUE_RIGHT, y);
        if (is_effect_row(r, row)) {
            if (r->test_note != NULL && r->test_note_row == row) words(o, STYLE_RED, r->test_note, TRY_X, y);
            else words(o, lit ? STYLE_YELLOW : STYLE_DIM, "Test", TRY_X, y);
        }
    } else {
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, "Defaults", LABEL_X, y);
    }
}

/* how far along its slider (0..100) a bar is filled: with the pad inside the dead zone, where the pad is; past it, what the game gets (out) laid between the dead zone and the end stop, where it stops */
static int filled(int travel, int out, int dead, int end)
{
    travel = abs(travel), out = abs(out);
    if (out == 0) return travel < dead ? travel : dead;
    return dead + out * (end - dead) / 100;
}

/* the input test: its title, and a slider for the steering (filled from the centre) or one each for the pedals, as the Audio screen's */
static void draw_bars(const Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    const int any = on_bars(r, r->selected);
    const char *const title = any ? "Input test: D-pad leaves" : "Input test";
    const int32_t top = r->page == PEDALS_PAGE ? PEDAL_TOP : BAR_TOP;   /* two pedals start higher */
    if (o->plus_header != NULL) o->plus_header(o->ctx, title, LABEL_X, top - BAR_HEADER_UP, VALUE_RIGHT - LABEL_X);
    else words(o, STYLE_RED, title, LABEL_X, top - BAR_HEADER_UP);
    if (!r->bgnd->ready || o->plus_panel == NULL) return;   /* with no pad to read: the same sliders, empty (poll_bars reads 0) */
    const PortControls *const c = st->plus->port;
    const uint8_t *const rgb = r->bgnd->palette;
    const int32_t mid = (BAR_X0 + BAR_X1) / 2, half = (BAR_X1 - BAR_X0) / 2, wide = BAR_X1 - BAR_X0;
    const int first = r->page == PEDALS_PAGE ? BAR_GAS : BAR_STEER, last = r->page == PEDALS_PAGE ? BAR_BRAKE : BAR_STEER;
    for (int b = first; b <= last; b++) {
        const int32_t y = top + (b - first) * (r->page == PEDALS_PAGE ? PEDAL_BAR_PITCH : BAR_PITCH), bottom = y + BAR_H;
        const int lit = r->test_have && r->selected == bar_row(r) + (b - first);
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, BAR_LABEL[b], LABEL_X, y - 1);
        o->plus_panel(o->ctx, rgb, BAR_X0 - BAR_OUT, y - BAR_OUT, BAR_X1 + BAR_OUT, bottom + BAR_OUT, lit ? PANEL_FOCUS : PANEL_OUTLINE);
        o->plus_panel(o->ctx, rgb, BAR_X0, y, BAR_X1, bottom, PANEL_SLIDER);
        const int pedal = b == BAR_BRAKE ? PEDAL_BRAKE : PEDAL_GAS;
        const int dead = tune_value(c, b == BAR_STEER ? TUNE_DEADZONE : pedal == PEDAL_GAS ? TUNE_GAS_DEADZONE : TUNE_BRAKE_DEADZONE);
        const int end = tune_value(c, b == BAR_STEER ? TUNE_ENDSTOP : pedal == PEDAL_GAS ? TUNE_GAS_ENDSTOP : TUNE_BRAKE_ENDSTOP);
        const int at = filled(r->travel[b], r->bar[b], dead, end);
        if (b == BAR_STEER) {
            const int left = (r->bar[b] != 0 ? r->bar[b] : r->travel[b]) < 0;
            if (at > 0) o->plus_panel(o->ctx, rgb, left ? mid - at * half / 100 : mid, y, left ? mid : mid + at * half / 100, bottom, PANEL_FILL);
        } else if (at > 0)
            o->plus_panel(o->ctx, rgb, BAR_X0, y, BAR_X0 + at * wide / 100, bottom, PANEL_FILL);
        if (dead > 0) {   /* over the fill: what of it the game does not count */
            const int32_t l = b == BAR_STEER ? mid - dead * half / 100 : BAR_X0;
            const int32_t rt = b == BAR_STEER ? mid + dead * half / 100 : BAR_X0 + dead * wide / 100;
            o->plus_panel(o->ctx, rgb, l, y, rt, bottom, PANEL_DEAD);
        }
        if (b == BAR_STEER) o->plus_panel(o->ctx, rgb, mid - 1, y, mid + 1, bottom, PANEL_MARK);
        if (end < 100) {   /* taller than the slider */
            const int32_t stop = b == BAR_STEER ? mid + end * half / 100 : BAR_X0 + end * wide / 100;
            o->plus_panel(o->ctx, rgb, stop - 1, y - BAR_MARK_OUT, stop + 1, bottom + BAR_MARK_OUT, PANEL_MARK);
            if (b == BAR_STEER) o->plus_panel(o->ctx, rgb, 2 * mid - stop - 1, y - BAR_MARK_OUT, 2 * mid - stop + 1, bottom + BAR_MARK_OUT, PANEL_MARK);
        }
        char game[16];
        snprintf(game, sizeof game, "%d%%", r->bar[b]);
        text_right(o, 0, game, VALUE_RIGHT, y - 1);
    }
}

void cp_draw(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    const int clean = r->bgnd->ready;
    o->select(o->ctx, *st->screen);
    if (clean) o->plus_bgnd_shape(o->ctx, r->bgnd->pixels, r->bgnd->palette);
    else o->blit_own(o->ctx, o->shape(o->ctx, r->bank, "bgnd"));
    const int page = r->page - KEYBOARD_PAGE;
    if (r->page == HUB_PAGE) {
        draw_hub(r, st, o);
    } else if (r->page == HELP_PAGE) {
        static const char HEADER_TEXT[] = "In-race hotkeys";
        if (o->plus_header != NULL) o->plus_header(o->ctx, HEADER_TEXT, LABEL_X, HOTKEY_HEADER_Y, VALUE_RIGHT - LABEL_X);
        else words(o, STYLE_RED, HEADER_TEXT, LABEL_X, HOTKEY_HEADER_Y);
        int line = 0;
        for (int i = 0; i < HOTKEY_COUNT; i++) {
            if (HOTKEYS[i].restomod && !r->restomod) continue;   /* the other modes: the key does nothing */
            const int y = HOTKEY_FIRST_Y + line++ * HOTKEY_PITCH;   /* the closer pitch: the rows end above DONE and CANCEL */
            words(o, STYLE_CREAM, HOTKEYS[i].other != NULL && !r->restomod ? HOTKEYS[i].other : HOTKEYS[i].what, LABEL_X, y);
            words(o, STYLE_DIM, HOTKEYS[i].key, VALUE_RIGHT - o->plus_text_width(o->ctx, HOTKEYS[i].key), y);   /* the value column's right edge, as the other pages; dimmed: nothing here can be changed */
        }
    } else {
        for (int group = 0; group < 2; group++)
            if (GROUP_HEADER[page][group] != NULL) header(r, o, GROUP_HEADER[page][group], page, group);
        for (int row = 0; row < rows(r); row++) draw_row(r, st, o, row);
        if (has_bars(r)) draw_bars(r, st, o);
    }
    if (o->plus_title != NULL) o->plus_title(o->ctx, TITLE, TITLE_X, TITLE_Y);
    else words(o, STYLE_CREAM, TITLE, TITLE_X, TITLE_Y);
    if (r->page != HUB_PAGE && r->page != HELP_PAGE) {
        const char *const device = SUBTITLE[r->page - KEYBOARD_PAGE];
        char name[80], line[100];
        if (tune_page(r) && device_name(o, name)) {   /* the label goes with the name, in small letters under the title */
            snprintf(line, sizeof line, "%s: %s", device, name);
            const char *const own = fitted(o, line, (VALUE_RIGHT - TITLE_X) * UI_NOTE_DEN / UI_NOTE_NUM);
            if (o->plus_note != NULL) o->plus_note(o->ctx, own, TITLE_X, DEVICE_NAME_Y);
            else words(o, STYLE_DIM, own, TITLE_X, DEVICE_NAME_Y);
        } else {
            const int device_x = SUBTITLE_RIGHT - o->plus_text_width(o->ctx, device);
            if (o->plus_subtitle != NULL) o->plus_subtitle(o->ctx, device, device_x, SUBTITLE_Y);
            else words(o, STYLE_YELLOW, device, device_x, SUBTITLE_Y);
        }
    }
    if (tune_page(r)) {
        const PageNavOps nav = nav_ops(o, clean);
        const int over = page_nav_lit(&nav, r->page - TUNE_PAGE, TUNE_PAGES);
        page_nav_draw(&nav, r->page - TUNE_PAGE, TUNE_PAGES, r->selected != nav_row(r) ? 0 : over != 0 ? over : 2);
    }
    /* DONE and CANCEL are the background's own words; their lit and dark art is Options' (OPTIONS.QFS's capitalised
     * names: shape_bank_find compares with memcmp) */
    if (r->options != 0) {
        const uint8_t *const done = o->shape(o->ctx, r->options, r->selected == done_row(r) ? "Donl" : "Dond");
        const uint8_t *const cancel = o->shape(o->ctx, r->options, r->selected == cancel_row(r) ? "Canl" : "Cand");
        if (done != NULL) o->blit_own(o->ctx, done);
        if (cancel != NULL) o->blit_own(o->ctx, cancel);
    }
    o->select_default(o->ctx);
    o->blit_own(o->ctx, (const uint8_t *)(intptr_t)o->picture_shape(o->ctx, *st->screen));
    /* the clean background's palette goes on the display once: fade the page the caller had out, put this one up on the
     * black display, and fade it in. A change of page (the hub, a page, the hub) goes through black the same way, as the other menus' screens do; a change inside a page only flips. */
    if (clean && (!r->palette_on || r->fade)) {
        o->fade_out(o->ctx, 0, 0x100);
        o->flip(o->ctx);
        o->fade_in(o->ctx, 0, 0x100, r->bgnd->palette);
        if (!r->palette_on) o->text_styles(o->ctx);
        r->palette_on = 1;
        r->fade = 0;
    } else {
        o->flip(o->ctx);
    }
    o->pointer_show(o->ctx);
    o->deadline_set(o->ctx, WAIT);
    r->redraw = 0;
}

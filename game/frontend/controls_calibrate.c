/* port: the Calibrate page; see controls_calibrate.h. The sliders are the screen's own darkened rectangles (plus_panel), framed for a track and a
 * handle; a slider's track, solid fill and mark have their own kinds. */
#include "game/frontend/controls_calibrate.h"
#include "game/frontend/lever_art.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STYLE_CREAM = 0, STYLE_RED = 2, LABEL_X = 16, VALUE_RIGHT = 600 };
enum { TEXT_Y = 100, TEXT_PITCH = 21 };
/* the steering's track, left to right, its handle taller than it */
enum { STEER_LABEL_Y = 178, STEER_X0 = 190, STEER_X1 = VALUE_RIGHT, STEER_Y0 = 182, STEER_Y1 = 194, STEER_HANDLE = 6, STEER_VALUE_Y = 200 };
/* a pedal's track, bottom to top, throttle left of brake */
enum { PEDAL_Y0 = 224, PEDAL_Y1 = 350, PEDAL_HALF = 8, HANDLE_HALF = 18, HANDLE_TALL = 4, PEDAL_LABEL_Y = 356, PEDAL_VALUE_Y = 377, FILL_PAD = 4 };
static const int PEDAL_X[CAL_PAGE_PEDALS] = { 240, 400 };
static const char *const PEDAL_LABEL[CAL_PAGE_PEDALS] = { "Throttle", "Brake" };
static const int PEDAL_AXIS[CAL_PAGE_PEDALS] = { 2, 3 };   /* as cal_record.c's */
static const char *const INTRO[] = { "Turn the wheel lock to lock.", "Press each pedal to the floor.", "Centre the wheel, then press a button." };

int calibrate_kind(const RawPad *raw, const ControlsMenuOps *o)
{
    if (raw->axes <= 0) return CAL_NONE;
    if (!raw->gamepad) return CAL_WHEEL;
    return o->plus_lever != NULL ? CAL_LEVER : CAL_NONE;
}

void calibrate_start(CalPage *p)
{
    memset(p, 0, sizeof *p);
    cal_record_start(&p->record);
}

int calibrate_poll(CalPage *p, const ControlsMenuOps *o)
{
    RawPad now;
    const int kind = o->pad_raw(o->ctx, &now) != 0 ? calibrate_kind(&now, o) : CAL_NONE, have = kind != CAL_NONE;
    const int changed = have != p->have || (have && memcmp(now.axis, p->now.axis, sizeof now.axis) != 0);
    p->have = have;
    if (!have) return changed;
    p->now = now;
    p->lever = kind == CAL_LEVER;
    if (!p->lever) cal_record_sample(&p->record, &now);   /* a gamepad's axes need no measuring */
    int down = 0;
    for (int i = 0; i < RAW_MAX_BUTTONS; i++) {
        const uint8_t held = i < now.buttons && now.button[i];
        /* a button held since before the page opened (or a shifter resting in gear) is not a press */
        if (p->primed && held && !p->held[i]) p->pressed = 1;
        p->held[i] = held;
        down |= held && p->pressed;
    }
    p->primed = 1;
    if (p->pressed && !down) p->finished = 1;
    return changed;
}

static void words(const ControlsMenuOps *o, int32_t style, const char *text, int32_t x, int32_t y)
{
    if (o->plus_text_smooth != NULL) o->plus_text_smooth(o->ctx, style, text, x, y);
    else o->plus_text(o->ctx, style, text, x, y);
}

static void centred(const ControlsMenuOps *o, int32_t style, const char *text, int x, int y)
{
    words(o, style, text, x - o->plus_text_width(o->ctx, text) / 2, y);
}

/* a raw value 0..65535 in percent */
static int percent(int raw) { return (int)(((int64_t)raw * 100 + 32767) / 65535); }

/* how far a pedal is from where it rested, 0..100 of the longer way from there */
static int travel(const CalRecord *r, int k, int value)
{
    const int rest = r->rest[k], longer = rest > 65535 - rest ? rest : 65535 - rest;
    return (int)((int64_t)abs(value - rest) * 100 / longer);
}

static void range_text(const CalRecord *r, int k, int measured, char out[24])
{
    if (measured) snprintf(out, 24, "%d-%d%%", percent(r->low[k]), percent(r->high[k]));
    else snprintf(out, 24, "-");
}

static void draw_steering(const CalPage *p, const ControlsMenuOps *o, const uint8_t *palette)
{
    const CalRecord *const r = &p->record;
    const int span = STEER_X1 - STEER_X0 - 2 * STEER_HANDLE;
    words(o, STYLE_CREAM, "Steering", LABEL_X, STEER_LABEL_Y);
    o->plus_panel(o->ctx, palette, STEER_X0, STEER_Y0, STEER_X1, STEER_Y1, PANEL_TRACK);
    if (r->samples == 0) return;
    const int ends[2] = { r->low[0], r->high[0] };
    for (int i = 0; i < 2; i++) {
        const int x = STEER_X0 + STEER_HANDLE + span * percent(ends[i]) / 100;
        o->plus_panel(o->ctx, palette, x - 1, STEER_Y0 - 4, x + 1, STEER_Y1 + 4, PANEL_MARK);
    }
    const int x = STEER_X0 + STEER_HANDLE + span * percent(r->now[0]) / 100;
    o->plus_panel(o->ctx, palette, x - STEER_HANDLE, STEER_Y0 - STEER_HANDLE, x + STEER_HANDLE, STEER_Y1 + STEER_HANDLE, PANEL_FRAMED);
    char text[24];
    range_text(r, 0, r->high[0] - r->low[0] >= CAL_MIN_LOCK, text);
    words(o, STYLE_CREAM, text, VALUE_RIGHT - o->plus_text_width(o->ctx, text), STEER_VALUE_Y);
}

static void draw_pedal(const CalPage *p, const ControlsMenuOps *o, const uint8_t *palette, int pedal)
{
    const CalRecord *const r = &p->record;
    const int k = pedal + 1, x = PEDAL_X[pedal], bottom = PEDAL_Y1 - FILL_PAD, span = PEDAL_Y1 - PEDAL_Y0 - 2 * FILL_PAD;
    if (r->axes <= PEDAL_AXIS[pedal]) return;
    centred(o, STYLE_CREAM, PEDAL_LABEL[pedal], x, PEDAL_LABEL_Y);
    o->plus_panel(o->ctx, palette, x - PEDAL_HALF, PEDAL_Y0, x + PEDAL_HALF, PEDAL_Y1, PANEL_TRACK);
    if (r->samples == 0) return;
    const int at = bottom - span * travel(r, k, r->now[k]) / 100;
    if (at < bottom) o->plus_panel(o->ctx, palette, x - PEDAL_HALF + FILL_PAD, at, x + PEDAL_HALF - FILL_PAD, bottom, PANEL_FILL);
    const int far = travel(r, k, r->high[k]) > travel(r, k, r->low[k]) ? r->high[k] : r->low[k];
    const int mark = bottom - span * travel(r, k, far) / 100;
    o->plus_panel(o->ctx, palette, x - HANDLE_HALF, mark - 1, x + HANDLE_HALF, mark + 1, PANEL_MARK);
    o->plus_panel(o->ctx, palette, x - HANDLE_HALF, at - HANDLE_TALL, x + HANDLE_HALF, at + HANDLE_TALL, PANEL_FRAMED);
    int found[2];
    char text[24];
    range_text(r, k, cal_record_pedal(r, pedal == 0 ? PEDAL_GAS : PEDAL_BRAKE, found), text);
    centred(o, STYLE_CREAM, text, x, PEDAL_VALUE_Y);
}

/* the CD's gate over the whole screen, the knob where the left stick is */
static int draw_lever(const CalPage *p, const ControlsMenuOps *o)
{
    const int x = p->have ? p->now.axis[0] * LEVER_REACH_X / 32767 : 0, y = p->have ? p->now.axis[1] * LEVER_REACH_Y / 32767 : 0;
    return o->plus_lever(o->ctx, LEVER_HOME_X + x, LEVER_HOME_Y + y);
}

int calibrate_draw(const CalPage *p, const ControlsMenuOps *o, const uint8_t *palette)
{
    if (p->lever) {
        if (o->plus_lever != NULL && draw_lever(p, o) != 0) return 1;
        centred(o, STYLE_CREAM, "A gamepad needs no calibration.", 320, PEDAL_Y0);   /* the CD's picture cannot be read */
        return 0;
    }
    for (int i = 0; i < (int)(sizeof INTRO / sizeof INTRO[0]); i++)
        words(o, STYLE_CREAM, INTRO[i], LABEL_X, TEXT_Y + i * TEXT_PITCH);
    if (!p->have || o->plus_panel == NULL) {
        centred(o, STYLE_RED, "No wheel connected", 320, PEDAL_Y0);
        return 0;
    }
    draw_steering(p, o, palette);
    for (int pedal = 0; pedal < CAL_PAGE_PEDALS; pedal++) draw_pedal(p, o, palette, pedal);
    return 0;
}

/* the device the page read into `c` (the one in use, or the only one), whatever the choice was: a chosen wheel that is not plugged in gets no other's measures. 0: none can be told */
static int choose_read_device(PortControls *c, const ControlsMenuOps *o)
{
    ControlsDevice list[8];
    const int n = o->plus_devices != NULL ? (int)o->plus_devices(o->ctx, list, 8) : 0;
    for (int i = 0; i < n && i < 8; i++)
        if (list[i].in_use || n == 1) {
            snprintf(c->pad_guid, sizeof c->pad_guid, "%s", list[i].guid);
            snprintf(c->pad_name, sizeof c->pad_name, "%s", list[i].name);
            return 1;
        }
    return 0;
}

void calibrate_store(const CalPage *p, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    PortControls next = *st->plus->port;
    if (p->lever) return;   /* a gamepad in use by now: what a wheel did before it is not the gamepad's */
    if (!choose_read_device(&next, o)) return;
    const int chose_another = strcmp(next.pad_guid, st->plus->port->pad_guid) != 0;
    if (cal_record_apply(&p->record, &next) == 0) return;   /* nothing measured: nothing changes, the device neither */
    *st->plus->port = next;
    if (chose_another && o->plus_choose != NULL) o->plus_choose(o->ctx, next.pad_guid);
}

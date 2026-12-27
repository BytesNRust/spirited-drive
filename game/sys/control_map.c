/* port: the pad's or wheel's raw buttons and axes through the bindings (control_map.h). */
#include "game/sys/control_map.h"

#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game/sys/steer_curve.h"

enum {
    AXIS_TOP = 0xffff, AXIS_MIDDLE = 0x8000, PEDAL_MAX = 0x7fff, PRESSED_FROM = 0x4000,
    STICK_MIN = -32768, STICK_MAX = 32767, FAR_REST = 16384, PERCENT = 100,
    /* the gamepad's own buttons and axes (SDL_GamepadButton / SDL_GamepadAxis), for what is not bindable */
    PAD_BACK = 4, PAD_START = 6, PAD_LEFT_STICK = 7, PAD_RIGHT_STICK = 8, PAD_LEFT_SHOULDER = 9,
    PAD_RIGHT_SHOULDER = 10, PAD_DPAD_UP = 11, PAD_DPAD_DOWN = 12, PAD_AXIS_LEFTY = 1,
    SPEED_REFERENCE = 60 << 16, HAT_UP = 1, HAT_RIGHT = 2, HAT_DOWN = 4, HAT_LEFT = 8, BUTTON_BITS = 4, FIRST_EXTRA_BIT = 4, EXTRA_PAD_BUTTONS = 6
};

/* the pad's buttons after the four actions, in XInput's WinMM order (platform_joy_sdl3.c's old PAD_ORDER from 4) */
static const int EXTRA_PAD_ORDER[EXTRA_PAD_BUTTONS] = {
    PAD_LEFT_SHOULDER, PAD_RIGHT_SHOULDER, PAD_BACK, PAD_START, PAD_LEFT_STICK, PAD_RIGHT_STICK };
static const PortAction BUTTON_ACTION[BUTTON_BITS] = { ACT_GEAR_UP, ACT_GEAR_DOWN, ACT_CAMERA, ACT_HANDBRAKE };
static const PortAction KEY_ACTION[] = { ACT_HORN, ACT_PAUSE, ACT_RACE_MENU, ACT_NITRO, ACT_LOOK_BACK, ACT_MIRROR, ACT_RADAR, ACT_VIEW_DISTANCE,
                                         ACT_SOUND, ACT_MARKERS, ACT_HUD, ACT_TOP_ROW, ACT_REPLAY, ACT_STATS, ACT_DASH_MAP, ACT_NEXT_CAR, ACT_PREV_CAR, ACT_TACH };

static int rotated(const PortControls *c, const RawPad *r, int s);   /* W4: below */

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int button_down(const RawPad *r, int i)
{
    return i >= 0 && i < r->buttons && i < RAW_MAX_BUTTONS && r->button[i] != 0;
}

static int axis_of(const RawPad *r, int i)
{
    return i >= 0 && i < r->axes && i < RAW_MAX_AXES ? r->axis[i] : 0;
}

/* How far a source is pressed, 0..PEDAL_MAX: a button or a hat's direction all or nothing, an axis from its rest
 * toward the end its kind names (a whole axis toward the end farther from its rest). */
static int amount(const ControlSource *s, const RawPad *r)
{
    switch (s->kind) {
    case SRC_BUTTON:
        return button_down(r, s->index) ? PEDAL_MAX : 0;
    case SRC_HAT:
        return s->index >= 0 && s->index < r->hats && s->index < RAW_MAX_HATS && (r->hat[s->index] & s->rest) != 0
                   ? PEDAL_MAX : 0;
    case SRC_AXIS_POS:
    case SRC_AXIS_NEG:
    case SRC_AXIS_FULL: {
        if (s->index < 0 || s->index >= r->axes || s->index >= RAW_MAX_AXES) return 0;
        if (r->unreported[s->index]) return 0;   /* no report yet: no position, not the middle (W6) */
        int v = axis_of(r, s->index), rest = s->rest;
        if (s->invert) v = clamp(-v, STICK_MIN, STICK_MAX), rest = clamp(-rest, STICK_MIN, STICK_MAX);
        if (s->kind == SRC_AXIS_POS) return clamp(v - rest, 0, PEDAL_MAX);
        if (s->kind == SRC_AXIS_NEG) return clamp(rest - v, 0, PEDAL_MAX);
        const int downward = rest >= FAR_REST;
        const int span = downward ? rest - STICK_MIN : STICK_MAX - rest;
        const int travelled = clamp(downward ? rest - v : v - rest, 0, span);
        return span > 0 ? (int)((long long)travelled * PEDAL_MAX / span) : 0;
    }
    default:
        return 0;
    }
}

static int pressed(const ControlSource *s, const RawPad *r)
{
    return amount(s, r) >= PRESSED_FROM;
}

static int action_pressed(const PortControls *c, PortAction a, const RawPad *r)
{
    return pressed(&c->bind[a][0], r) || pressed(&c->bind[a][1], r);
}

/* a pedal's own tuning: the dead zone off the start of the travel, the end stop's share of it the full push, then the linearity curve;
 * a zero-initialised tuning is the identity. `a` is 0..PEDAL_MAX. */
static int pedal_plain(const PedalTune *t)
{
    return !t->invert && t->deadzone == 0 && (t->endstop == 0 || t->endstop == PERCENT) && (t->linearity == 0 || t->linearity == PERCENT);
}

static int pedal_shaped(const PedalTune *t, int a)
{
    if (t->invert) a = PEDAL_MAX - a;
    const long long dead = (long long)PEDAL_MAX * t->deadzone / PERCENT;
    if (a <= dead) return 0;
    const long long stop = t->endstop >= 50 && t->endstop < PERCENT ? (long long)PEDAL_MAX * t->endstop / PERCENT : PEDAL_MAX;
    long long m = stop > dead ? (a - dead) * PEDAL_MAX / (stop - dead) : PEDAL_MAX;
    if (m > PEDAL_MAX) m = PEDAL_MAX;
    if (t->linearity > PERCENT) m = (long long)(pow((double)m / PEDAL_MAX, t->linearity / 100.0) * PEDAL_MAX + 0.5);
    return (int)m;
}

static int pedal_amount(const PortControls *c, int pedal, const ControlSource *s, const RawPad *r)
{
    const int a = amount(s, r);
    if (s->kind == SRC_BUTTON || s->kind == SRC_HAT) return a;
    PedalTune t = c->pedal[pedal];
    t.invert = 0;   /* a binding already counts from its own rest: inverted again, a released pedal read as floored (the raw wheel's pass-through inverts) */
    return pedal_shaped(&t, a);
}

static int pedal_of(const PortControls *c, PortAction a, const RawPad *r)
{
    const int k = a == ACT_GAS ? PEDAL_GAS : PEDAL_BRAKE;
    const int t0 = pedal_amount(c, k, &c->bind[a][0], r), t1 = pedal_amount(c, k, &c->bind[a][1], r);
    return AXIS_TOP - 2 * (t0 > t1 ? t0 : t1);
}

/* a source's steering, -32768..32767: an axis from its rest, a half axis one way */
static int steer_of(const ControlSource *s, const RawPad *r)
{
    if (s->kind == SRC_AXIS_FULL) {
        if (s->index < 0 || s->index >= r->axes || s->index >= RAW_MAX_AXES) return 0;
        int v = axis_of(r, s->index), rest = s->rest;
        if (s->invert) v = clamp(-v, STICK_MIN, STICK_MAX), rest = clamp(-rest, STICK_MIN, STICK_MAX);
        return clamp(v - rest, STICK_MIN, STICK_MAX);
    }
    if (s->kind == SRC_AXIS_POS) return amount(s, r);
    if (s->kind == SRC_AXIS_NEG) return -amount(s, r);
    return 0;
}

/* the dead zone taken off the travel (the end still reached, or the end stop's share of it), then the sensitivity: from 100 % a gain kept in the stick's range; below, only the centre
 * is softened (k m + (1 - k) m^3 of the travel m), a full push staying full lock */
static int shaped(int s, int deadzone, int sensitivity, int endstop)
{
    const int end = s < 0 ? -STICK_MIN : STICK_MAX;
    const long long dead = (long long)(-STICK_MIN) * deadzone / PERCENT;
    long long mag = s < 0 ? -(long long)s : s;
    if (mag <= dead) return 0;
    const long long stop = endstop >= 50 && endstop < PERCENT ? (long long)end * endstop / PERCENT : end;   /* the push that is the full steer; 0 or 100: the end */
    mag = stop > dead ? (mag - dead) * end / (stop - dead) : end;
    if (mag > end) mag = end;
    if (sensitivity < PERCENT) mag = (sensitivity * mag + (PERCENT - sensitivity) * (mag * mag / end * mag / end)) / PERCENT;
    else mag = mag * sensitivity / PERCENT;
    if (mag > end) mag = end;
    return s < 0 ? -(int)mag : (int)mag;
}

static int32_t car_speed;   /* port (control_map_set_speed) */

void control_map_set_speed(int32_t speed)
{
    car_speed = speed;
}

/* the steering eased by speed: speedsteer % less at the reference speed (60 m/s in 16.16), in proportion below it */
static int eased(const PortControls *c, int s)
{
    if (c->speedsteer <= 0) return s;
    const long long fast = car_speed < 0 ? -(long long)car_speed : car_speed;
    const long long reached = fast >= SPEED_REFERENCE ? 1000 : fast * 1000 / SPEED_REFERENCE;
    const int less = c->speedsteer > PERCENT ? PERCENT : c->speedsteer;
    return (int)((long long)s * (100000 - less * reached) / 100000);
}

/* the steering after its dead zone and end stop: eased by speed, then through the chosen curve. Original is the stick as it was (the car has its own curve);
 * Auto is that for a gamepad and Linear for a wheel */
static int curved(const PortControls *c, const RawPad *r, int s)
{
    s = eased(c, s);
    switch (c->curve) {
    case CURVE_LINEAR: return steer_curve(s, LINEAR_AT);
    case CURVE_SOFT: return steer_curve(s, SOFT_AT);
    case CURVE_VERY_SOFT: return steer_curve(s, VERY_SOFT_AT);
    case CURVE_ORIGINAL: return s;
    default: return r->gamepad && !r->wheel ? s : steer_curve(s, LINEAR_AT);
    }
}

/* port (wheel fine steering): a wheel's steering after the same easing and curve, but continuous, not snapped to the car's 33 steps (steer_curve): the share of the travel raised to
 * linearity / 100. A wheel has no Original: that and Auto read as Linear. -32767..32767 */
static int fine_curved(const PortControls *c, int s)
{
    s = eased(c, s);
    const int linearity = c->curve == CURVE_SOFT ? SOFT_AT : c->curve == CURVE_VERY_SOFT ? VERY_SOFT_AT : LINEAR_AT;
    if (linearity != LINEAR_AT) {
        const double share = fabs((double)s) / 32768.0;
        const double bent = pow(share, linearity / 100.0) * 32767.0;
        s = s < 0 ? -(int)(bent + 0.5) : (int)(bent + 0.5);
    }
    return clamp(s, -32767, 32767);
}

/* a button or a hat's direction held: the steering's end, whatever the gain */
static int held(const ControlSource *s, const RawPad *r)
{
    return (s->kind == SRC_BUTTON || s->kind == SRC_HAT) && amount(s, r) > 0;
}

/* how far the axis sources of a side (Steer left / Steer right) are pushed, 0..PEDAL_MAX: the pedals' way, an axis half in proportion */
static int pushed(const PortControls *c, PortAction side, const RawPad *r)
{
    int p = 0;
    for (int k = 0; k < 2; k++) {
        const ControlSource *s = &c->bind[side][k];
        if (s->kind != SRC_BUTTON && s->kind != SRC_HAT && amount(s, r) > p) p = amount(s, r);
    }
    return p;
}

/* Steer left and Steer right as the pedals are read: a button or a hat is the full lock, an axis (a half of a stick's, or a whole one) is in
 * proportion to its push, so the two halves of one axis give the whole axis with no dead spot between. A whole axis on Analog steering (a
 * controls.cfg of before) is still read. Left held wins over right held, as the d-pad always did. */
static int steering(const PortControls *c, const RawPad *r, int *fine)
{
    *fine = VIRTUAL_NO_FINE;   /* a held button or hat is the keys' full lock */
    for (int k = 0; k < 2; k++)
        if (held(&c->bind[ACT_STEER_LEFT][k], r)) return AXIS_MIDDLE + STICK_MIN;
    for (int k = 0; k < 2; k++)
        if (held(&c->bind[ACT_STEER_RIGHT][k], r)) return AXIS_MIDDLE + STICK_MAX;
    int s = steer_of(&c->bind[ACT_STEER][0], r);
    const int other = steer_of(&c->bind[ACT_STEER][1], r);
    if (abs(other) > abs(s)) s = other;
    const int left = pushed(c, ACT_STEER_LEFT, r), right = pushed(c, ACT_STEER_RIGHT, r);
    const int halves = (right >= PEDAL_MAX ? STICK_MAX : right) + (left >= PEDAL_MAX ? STICK_MIN : -left);   /* the left end is -32768, the right 32767 */
    if (abs(halves) > abs(s)) s = halves;
    s = clamp(shaped(rotated(c, r, s), c->deadzone, c->sensitivity, c->endstop), STICK_MIN, STICK_MAX);
    if (r->wheel) *fine = fine_curved(c, s);
    return AXIS_MIDDLE + curved(c, r, s);
}

static int is_axis(const ControlSource *s)
{
    return s->kind == SRC_AXIS_POS || s->kind == SRC_AXIS_NEG || s->kind == SRC_AXIS_FULL;
}

/* The menus' vertical from a stick or wheel's own numbers. A wheel's second axis, or one a pedal is bound to, rests at an end: read as the stick's y it is up or down
 * held for good, which starves the menus' clicks (#549). Its hat is read instead. With two axes the second is the race's pedals (0043d598), kept as it came. */
static int32_t menu_vertical(const PortControls *c, const RawPad *r)
{
    int pedal = r->wheel;
    for (int k = 0; k < 2; k++) {
        const ControlSource *const gas = &c->bind[ACT_GAS][k], *const brake = &c->bind[ACT_BRAKE][k];
        if ((is_axis(gas) && gas->index == PAD_AXIS_LEFTY) || (is_axis(brake) && brake->index == PAD_AXIS_LEFTY)) pedal = 1;
    }
    if (!pedal || r->axes <= 2) return AXIS_MIDDLE + axis_of(r, PAD_AXIS_LEFTY);
    const int hat = r->hats > 0 ? r->hat[0] : 0;
    return hat & HAT_UP ? 0 : hat & HAT_DOWN ? AXIS_TOP : AXIS_MIDDLE;
}

/* a wheel with no controls.cfg: its first buttons and four axes as they came */
static VirtualPad pass_through(const PortControls *c, const RawPad *r)
{
    VirtualPad v = { 0, { 0 }, 0, VIRTUAL_NO_FINE };
    for (int k = 0; k < r->buttons && k < RAW_MAX_BUTTONS; k++)
        if (r->button[k]) v.buttons |= 1u << k;
    for (int k = 0; k < 4; k++) v.axis[k] = AXIS_MIDDLE + axis_of(r, k);
    v.axis[1] = menu_vertical(c, r);
    const int turned = rotated(c, r, axis_of(r, 0));   /* the player's rotation: the full steer at its end */
    v.axis[0] = AXIS_MIDDLE + turned;
    if (c->endstop >= 50 && c->endstop < PERCENT) v.axis[0] = AXIS_MIDDLE + clamp(shaped(turned, 0, PERCENT, c->endstop), STICK_MIN, STICK_MAX);   /* the wheel's travel used, with no controls.cfg too */
    if (r->wheel) v.fine = fine_curved(c, v.axis[0] - AXIS_MIDDLE);
    v.axis[0] = AXIS_MIDDLE + curved(c, r, v.axis[0] - AXIS_MIDDLE);
    for (int k = 0; k < PEDAL_COUNT; k++) {   /* the pedals' own tuning, with none set they are as they came */
        if (pedal_plain(&c->pedal[k])) continue;
        const int travel = clamp(STICK_MAX - axis_of(r, 2 + k), 0, 65535) * PEDAL_MAX / 65535;
        v.axis[2 + k] = AXIS_TOP - 2 * pedal_shaped(&c->pedal[k], travel);
    }
    return v;
}

int control_map_pedals_bound(const PortControls *c, int axes, int buttons, int hats)
{
    static const PortAction PEDAL[] = { ACT_GAS, ACT_BRAKE };
    if (!c->custom) return 0;
    for (size_t k = 0; k < sizeof PEDAL / sizeof PEDAL[0]; k++) {
        for (int n = 0; n < 2; n++) {
            const ControlSource *const s = &c->bind[PEDAL[k]][n];
            if (is_axis(s) && s->index < axes) return 1;
            if ((s->kind == SRC_BUTTON && s->index < buttons) || (s->kind == SRC_HAT && s->index < hats)) return 1;
        }
    }
    return 0;
}

static int same_source(const ControlSource *a, const ControlSource *b)
{
    return a->kind == b->kind && a->index == b->index && (a->kind != SRC_HAT || a->rest == b->rest);
}

int control_map_menu_sources(const PortControls *c, PortAction act, ControlSource out[3])
{
    const int accept = act == ACT_MENU_ACCEPT;
    int n = 0;
    for (int k = 0; k < 2; k++)
        if (c->bind[act][k].kind != SRC_NONE) out[n++] = c->bind[act][k];
    const ControlSource defaults[2] = { { SRC_BUTTON, accept ? 0 : 1, 0, 0 }, c->bind[accept ? ACT_GEAR_UP : ACT_GEAR_DOWN][0] };
    const ControlSource *const other = c->bind[accept ? ACT_MENU_BACK : ACT_MENU_ACCEPT];
    for (int k = n > 0 ? 1 : 0; k < 2; k++)   /* the paddle always, the button only when there is none of its own */
        if (defaults[k].kind != SRC_NONE && !same_source(&defaults[k], &other[0]) && !same_source(&defaults[k], &other[1]) &&
            (n == 0 || !same_source(&defaults[k], &out[0])))
            out[n++] = defaults[k];
    return n;
}

static int menu_pressed(const PortControls *c, PortAction act, const RawPad *raw)
{
    ControlSource s[3];
    const int n = control_map_menu_sources(c, act, s);
    for (int k = 0; k < n; k++)
        if (pressed(&s[k], raw)) return 1;
    return 0;
}

int control_map_menu(const PortControls *c, const RawPad *raw, MenuInput *out)
{
    if (raw->gamepad || !raw->wheel) return 0;
    const int hat = raw->hats > 0 ? raw->hat[0] : 0;
    out->dx = hat & HAT_RIGHT ? 1 : hat & HAT_LEFT ? -1 : 0;
    out->dy = hat & HAT_DOWN ? 1 : hat & HAT_UP ? -1 : 0;
    out->accept = menu_pressed(c, ACT_MENU_ACCEPT, raw);
    out->back = menu_pressed(c, ACT_MENU_BACK, raw);
    return 1;
}

VirtualPad control_map_apply(const PortControls *c, const RawPad *raw)
{
    if (!raw->gamepad && !c->custom) return pass_through(c, raw);
    VirtualPad v = { 0, { 0 }, 0, VIRTUAL_NO_FINE };
    for (int bit = 0; bit < BUTTON_BITS; bit++)
        if (action_pressed(c, BUTTON_ACTION[bit], raw)) v.buttons |= 1u << bit;
    if (raw->gamepad) {
        for (int k = 0; k < EXTRA_PAD_BUTTONS; k++)
            if (button_down(raw, EXTRA_PAD_ORDER[k])) v.buttons |= 1u << (FIRST_EXTRA_BIT + k);
        v.axis[1] = button_down(raw, PAD_DPAD_UP) ? 0
                    : button_down(raw, PAD_DPAD_DOWN) ? AXIS_TOP
                    : AXIS_MIDDLE + axis_of(raw, PAD_AXIS_LEFTY);
    } else {
        for (int k = FIRST_EXTRA_BIT; k < raw->buttons && k < RAW_MAX_BUTTONS; k++)
            if (raw->button[k]) v.buttons |= 1u << k;
        v.axis[1] = menu_vertical(c, raw);
    }
    v.axis[0] = steering(c, raw, &v.fine);
    v.axis[2] = pedal_of(c, ACT_GAS, raw);
    v.axis[3] = pedal_of(c, ACT_BRAKE, raw);
    for (size_t k = 0; k < sizeof KEY_ACTION / sizeof KEY_ACTION[0]; k++)
        if (action_pressed(c, KEY_ACTION[k], raw)) v.keys |= 1u << KEY_ACTION[k];
    return v;
}

/* ---- capture by pressing ---- */

/* how far an axis went from its rest toward the farther end, as a fraction of the travel (1 << 15 is all of it) and
 * which way (+1 up, -1 down); 0 while it has not gone half of it */
static int axis_pull(int rest, int now, int *direction)
{
    const int moved = now - rest;
    const int up = STICK_MAX - rest, down = rest - STICK_MIN;
    *direction = moved >= 0 ? 1 : -1;
    const int travel = moved >= 0 ? up : down;
    const int away = moved >= 0 ? moved : -moved;
    if (travel <= 0 || away * 2 <= travel) return 0;
    return (int)((long long)away * PEDAL_MAX / travel);
}

ControlSource control_map_detect(const RawPad *rest, const RawPad *now, bool want_axis)
{
    const ControlSource none = { SRC_NONE, 0, 0, 0 };
    if (!want_axis) {
        for (int k = 0; k < now->buttons && k < RAW_MAX_BUTTONS; k++)
            if (now->button[k] && !(k < rest->buttons && rest->button[k]))
                return (ControlSource){ SRC_BUTTON, k, 0, 0 };
        for (int k = 0; k < now->hats && k < RAW_MAX_HATS; k++) {
            const int before = k < rest->hats ? rest->hat[k] : 0, fresh = now->hat[k] & ~before & 0xf;
            for (int bit = 1; fresh != 0 && bit <= 8; bit <<= 1)
                if (fresh & bit) return (ControlSource){ SRC_HAT, k, bit, 0 };
        }
    }
    int best = 0, best_axis = -1, best_direction = 0;
    for (int k = 0; k < now->axes && k < RAW_MAX_AXES; k++) {
        const int before = k < rest->axes ? rest->axis[k] : 0;
        int direction;
        const int pull = axis_pull(before, now->axis[k], &direction);
        if (pull > best) best = pull, best_axis = k, best_direction = direction;
    }
    if (best_axis < 0) return none;
    const int at = best_axis < rest->axes ? rest->axis[best_axis] : 0;
    ControlSource s = { SRC_AXIS_FULL, best_axis, at, 0 };
    if (!want_axis && at > -FAR_REST && at < FAR_REST) s.kind = best_direction > 0 ? SRC_AXIS_POS : SRC_AXIS_NEG;
    return s;
}

/* a wheel's Menu accept and Menu back are read only in the menus, every other action only outside them: a source is one action's within its own group */
static int is_menu_action(int act)
{
    return act == ACT_MENU_ACCEPT || act == ACT_MENU_BACK;
}

PortControls control_map_assign(const PortControls *c, PortAction act, int slot, ControlSource src)
{
    PortControls out = *c;
    if (src.kind != SRC_NONE)
        for (int a = 0; a < ACT_COUNT; a++)
            for (int k = 0; k < 2; k++)
                if (is_menu_action(a) == is_menu_action(act) && same_source(&out.bind[a][k], &src)) out.bind[a][k] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    out.bind[act][slot != 0 ? 1 : 0] = src;
    for (int a = 0; a < ACT_COUNT; a++)   /* the slots compact to the first */
        if (out.bind[a][0].kind == SRC_NONE) out.bind[a][0] = out.bind[a][1], out.bind[a][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    return out;
}

PortControls control_map_swap(const PortControls *c, PortAction act, int slot, ControlSource src, ControlSource old)
{
    PortControls out = control_map_assign(c, act, slot, src);
    if (src.kind == SRC_NONE || old.kind == SRC_NONE) return out;
    for (int a = 0; a < ACT_COUNT; a++) {
        if ((PortAction)a == act || is_menu_action(a) != is_menu_action(act)) continue;
        int had = 0, has = 0;
        for (int k = 0; k < 2; k++) {
            if (same_source(&c->bind[a][k], &src)) had = 1;
            if (same_source(&c->bind[a][k], &old)) has = 1;
        }
        if (!had || has || (a == ACT_STEER && !is_axis(&old))) continue;
        out = control_map_assign(&out, (PortAction)a, out.bind[a][0].kind == SRC_NONE ? 0 : 1, old);
    }
    return out;
}

PortControls control_map_mirror_half(const PortControls *c, PortAction act, ControlSource src)
{
    PortControls out = *c;
    if ((act != ACT_STEER_LEFT && act != ACT_STEER_RIGHT) || (src.kind != SRC_AXIS_NEG && src.kind != SRC_AXIS_POS)) return out;
    const PortAction other = act == ACT_STEER_LEFT ? ACT_STEER_RIGHT : ACT_STEER_LEFT;
    src.kind = src.kind == SRC_AXIS_NEG ? SRC_AXIS_POS : SRC_AXIS_NEG;
    for (int k = 0; k < 2; k++)
        if (out.bind[other][k].kind == SRC_AXIS_NEG || out.bind[other][k].kind == SRC_AXIS_POS) {
            out.bind[other][k] = src;
            return control_map_assign(&out, other, k, src);
        }
    for (int k = 0; k < 2; k++)
        if (out.bind[other][k].kind == SRC_NONE) return control_map_assign(&out, other, k, src);
    return out;
}

/* SDL_GamepadButton's and SDL_GamepadAxis' own names */
static const char *const PAD_BUTTON[15] = { "A", "B", "X", "Y", "Back", "Guide", "Start", "L3", "R3", "LB", "RB",
                                            "Up", "Down", "Left", "Right" };
static const char *const PAD_AXIS[6] = { "Left X", "Left Y", "Right X", "Right Y", "LT", "RT" };
static const char *const HAT_DIRECTION[4] = { "Up", "Right", "Down", "Left" };   /* masks 1, 2, 4, 8 */

void control_map_source_name(const ControlSource *s, int gamepad, char *out, size_t size)
{
    char t[40];
    const char *sign = s->kind == SRC_AXIS_POS ? "+" : s->kind == SRC_AXIS_NEG ? "-" : "";
    const char *inv = s->kind != SRC_NONE && s->kind != SRC_BUTTON && s->kind != SRC_HAT && s->invert ? " inv" : "";
    switch (s->kind) {
    case SRC_BUTTON:
        if (gamepad && s->index >= 0 && s->index < 15) snprintf(t, sizeof t, "%s", PAD_BUTTON[s->index]);
        else snprintf(t, sizeof t, "Button %d", s->index);
        break;
    case SRC_AXIS_POS:
    case SRC_AXIS_NEG:
    case SRC_AXIS_FULL:
        if (gamepad && s->index >= 0 && s->index < 6) {
            /* a trigger runs one way only: no sign */
            if (s->index >= 4) sign = "";
            snprintf(t, sizeof t, "%s%s%s", PAD_AXIS[s->index], sign, inv);
        } else {
            snprintf(t, sizeof t, "Axis %d%s%s", s->index, sign, inv);
        }
        break;
    case SRC_HAT: {
        int d = 0;
        while (d < 4 && s->rest != (1 << d)) d++;
        if (d < 4) snprintf(t, sizeof t, "Hat %d %s", s->index, HAT_DIRECTION[d]);
        else snprintf(t, sizeof t, "Hat %d", s->index);
        break;
    }
    default:
        snprintf(t, sizeof t, "-");
        break;
    }
    snprintf(out, size, "%s", t);
}

void control_map_binding_text(const PortControls *c, PortAction act, int gamepad, char *out, size_t size)
{
    char a[40], b[40];
    control_map_source_name(&c->bind[act][0], gamepad, a, sizeof a);
    if (c->bind[act][1].kind == SRC_NONE) {
        snprintf(out, size, "%s", a);
        return;
    }
    control_map_source_name(&c->bind[act][1], gamepad, b, sizeof b);
    snprintf(out, size, "%s, %s", a, b);
}

const char *control_map_action_name(PortAction act)
{
    static const char *const NAME[ACT_COUNT] = { "Analog steering", "Steer left", "Steer right", "Accelerate", "Brake",
                                                 "Gear up", "Gear down", "Camera", "Handbrake", "Horn", "Pause",
                                                 "Race menu", "Nitro", "Look back", "Rear-view mirror", "Police radar", "View distance",
                                                 "Sound on and off", "Rival markers", "HUD", "Top row", "Replay", "3D stats", "Dash map", "Next car view", "Previous car view", "Rev counter gauge", "Menu accept", "Menu back" };
    return act >= 0 && act < ACT_COUNT ? NAME[act] : "";
}

int control_map_force(int percent_game, int strength)
{
    const int k = strength < 0 ? 0 : strength > FFB_GAIN_MAX ? FFB_GAIN_MAX : strength;
    const int p = percent_game * k / 100;
    if (k <= 100) return p < -100 ? -100 : p > 100 ? 100 : p;
    /* port: a gain past 100 %. Up to a knee (100 * 100 / k: 50 at 200 %) the effect is the gain exactly, so a weak one (the road) comes up at once; past
     * it the effect bends toward the top, T + d * (100 - T) / ((100 - T) + d), and so never reaches it: strong effects are pressed, not clipped flat; and none comes out under its own value (the top of the range stays where it is) */
    const int t = 10000 / k, a = p < 0 ? -p : p;
    if (a <= t) return p;
    const int d = a - t, c = t + d * (100 - t) / ((100 - t) + d);
    const int o = c > percent_game * (percent_game < 0 ? -1 : 1) ? c : (percent_game < 0 ? -percent_game : percent_game);   /* never under the effect at 100 %: more gain does not soften a strong one */
    return p < 0 ? -o : o;
}

int control_map_forces_clip(const PortControls *c)
{
    enum { FULL = 100, REAR_SLIDE = 30, SHOULDER = 50 };   /* wheel_forces' whole torque, a rear tyres' slide and the shoulder's rumble */
    const int torque = control_map_force(control_map_force(FULL, c->ffb_steer), c->ffb_strength);
    const int slip = control_map_force(control_map_force(REAR_SLIDE, c->ffb_strength), c->ffb_slip);
    const int road = control_map_force(control_map_force(SHOULDER, c->ffb_strength), c->ffb_road);
    return torque + (slip > road ? slip : road) > FULL;
}

int control_map_wheel_rotation(const PortControls *c)
{
    return c->wheel_rotation >= WHEEL_ROTATION_MIN && c->wheel_rotation <= WHEEL_ROTATION_MAX ? c->wheel_rotation : WHEEL_ROTATION_DEFAULT;
}

int control_map_is_wheel(const PortControls *c, int detected)
{
    return c->device_type == DEVICE_WHEEL ? 1 : c->device_type == DEVICE_GAMEPAD ? 0 : detected != 0;
}

int control_map_wheel_stop(const PortControls *c, const RawPad *raw)
{
    const int turn = !raw->wheel ? WHEEL_ROTATION_DEFAULT : raw->wheel_turn > 0 ? raw->wheel_turn : WHEEL_ROTATION_MAX;   /* #549: a stick counts as the default turn: under it, a share of its travel */
    const int rotation = control_map_wheel_rotation(c);
    return rotation >= turn ? STICK_MAX : (int)((long long)STICK_MAX * rotation / turn);
}

int control_map_known_wheel(unsigned vendor, unsigned product)
{
    return vendor == 0x0eb7 && (product == 0x0e04 || product == 0x0e07);   /* CSL Elite PS4 Comp. Mode and PS5/PS4 Mode: 6 axes, 14 buttons, no force feedback */
}

int control_map_wheel_sets_range(unsigned vendor, unsigned product)   /* SDL_hidapi_lg4ff.c's SetRange: the Driving Force Pro and GT, G25, G27 and G29 */
{
    return vendor == 0x046d && (product == 0xc298 || product == 0xc29a || product == 0xc299 || product == 0xc29b || product == 0xc24f);
}

/* the wheel's steering value (-32768..32767) taken to the player's rotation: the push at the rotation's end is the full steer. The device's whole turn (a stick's at the default 360 or over), as it came */
static int rotated(const PortControls *c, const RawPad *r, int s)
{
    const int stop = control_map_wheel_stop(c, r);
    return stop >= STICK_MAX ? s : clamp((int)((long long)s * STICK_MAX / stop), STICK_MIN, STICK_MAX);
}

int control_map_ffb_inverted(const PortControls *c, int wheel)
{
    return c->ffb_invert < 0 ? wheel != 0 : c->ffb_invert != 0;
}

int control_map_ffb_x(const PortControls *c, int wheel, int x)
{
    return control_map_ffb_inverted(c, wheel) ? -x : x;
}

int control_map_ffb_degrees(const PortControls *c, int wheel, int degrees)
{
    return control_map_ffb_inverted(c, wheel) ? (360 - degrees % 360) % 360 : degrees;
}

int control_map_min_force(int level, int min_percent, int full)
{
    if (level == 0 || min_percent <= 0) return level;
    const int least = full * min_percent / 100, over = least + (full - least) * abs(level) / full;
    return level < 0 ? -over : over;
}

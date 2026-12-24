#include "game/frontend/pad_keyboard_input.h"

#include <stdio.h>

enum { ACTIONS = PADKB_PAD_A | PADKB_PAD_B | PADKB_PAD_X | PADKB_PAD_Y | PADKB_PAD_START | PADKB_PAD_BACK | PADKB_PAD_LB | PADKB_PAD_RB |
                 PADKB_PAD_LT | PADKB_PAD_RT };

void padkb_input_open(PadKbInput *in, uint32_t held)
{
    in->armed = held;
    in->seen = 0;
}

static PadKbButton button_of(uint32_t bit)
{
    switch (bit) {
    case PADKB_PAD_A: return PADKB_BTN_A;
    case PADKB_PAD_B: return PADKB_BTN_B;
    case PADKB_PAD_X: return PADKB_BTN_X;
    case PADKB_PAD_Y: return PADKB_BTN_Y;
    case PADKB_PAD_START: return PADKB_BTN_START;
    case PADKB_PAD_BACK: return PADKB_BTN_BACK;
    case PADKB_PAD_LB: return PADKB_BTN_LB;
    case PADKB_PAD_RB: return PADKB_BTN_RB;
    case PADKB_PAD_LT: return PADKB_BTN_LT;
    default: return PADKB_BTN_RT;
    }
}

PadKbPoll padkb_poll(PadKb *k, PadKbInput *in, uint32_t down, uint32_t now_ms)
{
    PadKbPoll p = { { PADKB_NONE, 0 }, 0 };
    in->armed &= down;
    const uint32_t eff = down & ~in->armed;
    in->seen &= eff;
    const uint32_t fresh = eff & ACTIONS & ~in->seen;
    if (fresh != 0) {
        const uint32_t bit = fresh & (~fresh + 1);   /* the lowest, the rest follow on the next polls */
        in->seen |= bit;
        p.event = padkb_button(k, button_of(bit));
    }
    const PadKbDirection dir = eff & PADKB_PAD_UP ? PADKB_UP : eff & PADKB_PAD_DOWN ? PADKB_DOWN : eff & PADKB_PAD_LEFT ? PADKB_LEFT
                             : eff & PADKB_PAD_RIGHT ? PADKB_RIGHT : PADKB_NO_DIRECTION;
    p.moved = padkb_hold(k, dir, now_ms);
    return p;
}

/* SDL_GamepadButton and SDL_GamepadAxis, spelled here so this file needs no SDL */
enum {
    SDL_SOUTH = 0, SDL_EAST = 1, SDL_WEST = 2, SDL_NORTH = 3, SDL_BACK = 4, SDL_START = 6, SDL_LB = 9, SDL_RB = 10,
    SDL_DPAD_UP = 11, SDL_DPAD_DOWN = 12, SDL_DPAD_LEFT = 13, SDL_DPAD_RIGHT = 14,
    AXIS_LEFT_X = 0, AXIS_LEFT_Y = 1, AXIS_LT = 4, AXIS_RT = 5,
    STICK_PAST = 16000, TRIGGER_PAST = 10923
};

static uint32_t if_down(const RawPad *r, int button, uint32_t bit) { return button < r->buttons && r->button[button] ? bit : 0; }
static int16_t axis_of(const RawPad *r, int axis) { return axis < r->axes ? r->axis[axis] : 0; }

uint32_t padkb_mask_of_raw(const RawPad *r)
{
    if (!r->gamepad) return 0;
    uint32_t m = if_down(r, SDL_SOUTH, PADKB_PAD_A) | if_down(r, SDL_EAST, PADKB_PAD_B) | if_down(r, SDL_WEST, PADKB_PAD_X) |
                 if_down(r, SDL_NORTH, PADKB_PAD_Y) | if_down(r, SDL_START, PADKB_PAD_START) | if_down(r, SDL_BACK, PADKB_PAD_BACK) |
                 if_down(r, SDL_LB, PADKB_PAD_LB) | if_down(r, SDL_RB, PADKB_PAD_RB) | if_down(r, SDL_DPAD_UP, PADKB_PAD_UP) |
                 if_down(r, SDL_DPAD_DOWN, PADKB_PAD_DOWN) | if_down(r, SDL_DPAD_LEFT, PADKB_PAD_LEFT) | if_down(r, SDL_DPAD_RIGHT, PADKB_PAD_RIGHT);
    if (axis_of(r, AXIS_LT) > TRIGGER_PAST) m |= PADKB_PAD_LT;
    if (axis_of(r, AXIS_RT) > TRIGGER_PAST) m |= PADKB_PAD_RT;
    if (axis_of(r, AXIS_LEFT_X) < -STICK_PAST) m |= PADKB_PAD_LEFT;
    if (axis_of(r, AXIS_LEFT_X) > STICK_PAST) m |= PADKB_PAD_RIGHT;
    if (axis_of(r, AXIS_LEFT_Y) < -STICK_PAST) m |= PADKB_PAD_UP;
    if (axis_of(r, AXIS_LEFT_Y) > STICK_PAST) m |= PADKB_PAD_DOWN;
    return m;
}

/* the mask bit a gamepad button works as in padkb_mask_of_raw, 0 for the ones that work as none */
static uint32_t bit_of_button(int button)
{
    switch (button) {
    case SDL_SOUTH: return PADKB_PAD_A;
    case SDL_EAST: return PADKB_PAD_B;
    case SDL_WEST: return PADKB_PAD_X;
    case SDL_NORTH: return PADKB_PAD_Y;
    case SDL_START: return PADKB_PAD_START;
    case SDL_BACK: return PADKB_PAD_BACK;
    case SDL_LB: return PADKB_PAD_LB;
    case SDL_RB: return PADKB_PAD_RB;
    default: return 0;
    }
}

static uint32_t bits_taken_by(const PortControls *c, PortAction act)
{
    uint32_t m = 0;
    for (int k = 0; k < 2; k++) {
        const ControlSource *s = &c->bind[act][k];
        if (s->kind == SRC_BUTTON) m |= bit_of_button(s->index);
        if ((s->kind == SRC_AXIS_POS || s->kind == SRC_AXIS_NEG || s->kind == SRC_AXIS_FULL) && s->index == AXIS_LT) m |= PADKB_PAD_LT;
        if ((s->kind == SRC_AXIS_POS || s->kind == SRC_AXIS_NEG || s->kind == SRC_AXIS_FULL) && s->index == AXIS_RT) m |= PADKB_PAD_RT;
    }
    return m;
}

uint32_t padkb_mask_bound(const PortControls *c, const RawPad *raw)
{
    if (!raw->gamepad) {   /* a wheel: what drives the menus drives the keyboard (control_map_menu); any other joystick, nothing */
        MenuInput menu;
        if (!control_map_menu(c, raw, &menu)) return 0;
        return (menu.dx < 0 ? PADKB_PAD_LEFT : menu.dx > 0 ? PADKB_PAD_RIGHT : 0u) | (menu.dy < 0 ? PADKB_PAD_UP : menu.dy > 0 ? PADKB_PAD_DOWN : 0u) |
               (menu.accept ? PADKB_PAD_A : 0u) | (menu.back ? PADKB_PAD_X : 0u);
    }
    const uint32_t taken = bits_taken_by(c, ACT_GEAR_UP) | bits_taken_by(c, ACT_GEAR_DOWN) | PADKB_PAD_A | PADKB_PAD_B | PADKB_PAD_X | PADKB_PAD_Y;
    const VirtualPad v = control_map_apply(c, raw);
    uint32_t m = padkb_mask_of_raw(raw) & ~taken;
    if (v.buttons & 1u) m |= PADKB_PAD_A;
    if (v.buttons & 2u) m |= PADKB_PAD_X;
    return m;
}

void padkb_legend(const PortControls *c, int gamepad, char *out, size_t size)
{
    char accept[40], cancel[40];
    char *const text[2] = { accept, cancel };
    /* a wheel's own menu buttons when it has them, else the paddles (the plain button when the other one took the paddle) */
    for (int k = 0; k < 2; k++) {
        const PortAction act = k == 0 ? ACT_MENU_ACCEPT : ACT_MENU_BACK;
        ControlSource src[3] = { c->bind[k == 0 ? ACT_GEAR_UP : ACT_GEAR_DOWN][0] };
        int shown = 0;
        if (!gamepad) {
            const int n = control_map_menu_sources(c, act, src);
            if (n > 1 && c->bind[act][0].kind == SRC_NONE) shown = n - 1;
            if (n == 0) src[0] = (ControlSource){ SRC_NONE, 0, 0, 0 };
        }
        control_map_source_name(&src[shown], gamepad, text[k], sizeof accept);
    }
    snprintf(out, size, "%s Type   %s Delete", accept, cancel);
}

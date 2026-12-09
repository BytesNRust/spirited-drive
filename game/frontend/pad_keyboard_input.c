#include "game/frontend/pad_keyboard_input.h"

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

/* port (pad-only play): the pad keyboard's controller. The screen reads the pad as a mask of buttons (PADKB_PAD_*) once per frame and calls
 * padkb_poll: it gives the keyboard event of a button that was just pressed (one per poll) and moves the cursor for the D-pad, held or repeating.
 * No device and no clock here: the mask and the time in milliseconds come in. */
#ifndef TNFS_PAD_KEYBOARD_INPUT_H
#define TNFS_PAD_KEYBOARD_INPUT_H

#include "game/frontend/pad_keyboard.h"
#include "game/sys/control_map.h"

enum {
    PADKB_PAD_A = 1u << 0, PADKB_PAD_B = 1u << 1, PADKB_PAD_X = 1u << 2, PADKB_PAD_Y = 1u << 3,
    PADKB_PAD_START = 1u << 4, PADKB_PAD_BACK = 1u << 5, PADKB_PAD_LB = 1u << 6, PADKB_PAD_RB = 1u << 7,
    PADKB_PAD_LT = 1u << 8, PADKB_PAD_RT = 1u << 9,
    PADKB_PAD_UP = 1u << 10, PADKB_PAD_DOWN = 1u << 11, PADKB_PAD_LEFT = 1u << 12, PADKB_PAD_RIGHT = 1u << 13
};

typedef struct {
    uint32_t armed;   /* what was held when the keyboard opened: it counts only after it was let go (the press that opened the box must not type) */
    uint32_t seen;    /* the action buttons already given as events and still held */
} PadKbInput;

typedef struct {
    PadKbEvent event;   /* the button just pressed, PADKB_NONE when none */
    int moved;          /* 1 when the cursor moved */
} PadKbPoll;

/* The mask of an SDL gamepad as it is now (buttons by SDL_GamepadButton, the left stick and D-pad as directions, the triggers past a third of their
 * travel); 0 for a device that is not a gamepad. */
uint32_t padkb_mask_of_raw(const RawPad *raw);

/* `held`: the mask of the buttons down as the keyboard opens. */
void padkb_input_open(PadKbInput *in, uint32_t held);
PadKbPoll padkb_poll(PadKb *k, PadKbInput *in, uint32_t down, uint32_t now_ms);

#endif

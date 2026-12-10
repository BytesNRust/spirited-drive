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

/* The mask as the player's bindings have it (pad-only play): the menu's accept button (the gear-up binding, a button or a trigger) is PADKB_PAD_A, which types,
 * and the menu's cancel (gear-down) is PADKB_PAD_X, which deletes; a button bound to either does no other work here (Space, Escape, the cursor keys...), and
 * A, B, X, Y as such work no more. The rest (D-pad, stick, Start, Back, shoulders, triggers) stay as padkb_mask_of_raw has them. */
uint32_t padkb_mask_bound(const PortControls *c, const RawPad *raw);

/* The legend's line, "<accept> Type   <cancel> Delete", with the bound buttons' names (control_map_source_name; "-" for none). */
void padkb_legend(const PortControls *c, int gamepad, char *out, size_t size);

/* `held`: the mask of the buttons down as the keyboard opens. */
void padkb_input_open(PadKbInput *in, uint32_t held);
PadKbPoll padkb_poll(PadKb *k, PadKbInput *in, uint32_t down, uint32_t now_ms);

#endif

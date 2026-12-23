/* Keyboard as the game sees it. 00464bd0 reports the key held *now*, not a
 * queued press, checking a fixed list in priority order. ASCII keys return
 * their character, cursor and function keys their BIOS code (scancode << 8),
 * modifiers and the Y/N/J answers their raw scancode. 0 when none is held. */
#ifndef TNFS_INPUT_H
#define TNFS_INPUT_H

#include "game/sys/close_ask.h"
#include "game/sys/joystick.h"

#include <stdint.h>

enum {
    KEY_NONE = 0,
    KEY_ENTER = 0x0D,
    KEY_ESCAPE = 0x1B,
    KEY_SPACE = 0x20,
    KEY_UP = 0x4800,
    KEY_DOWN = 0x5000,
    KEY_LEFT = 0x4B00,
    KEY_RIGHT = 0x4D00,
    KEY_INSERT = 0x5200,
    KEY_DELETE = 0x5300,
    KEY_F1 = 0x3B00,
    KEY_F2 = 0x3C00,
    KEY_F3 = 0x3D00,
    KEY_F4 = 0x3E00,
    KEY_LSHIFT = 0x2A,
    KEY_RSHIFT = 0x36,
    KEY_ALT = 0x38,
    KEY_Y = 0x15,
    KEY_N = 0x31,
    KEY_J = 0x24,
    KEY_CTRL = 0x1D
};

/* 00464bd0 (menu_hot_key) on the keys held now: pumps OS events; exits the process when the window is closed. */
int input_get_key(void);

/* port: a screen or movie that ended on a key calls this: the key input_get_key last gave stays 0 until it has been seen up once, so the
 * screen that comes next, which reads the same held key, does not take the press as its own (Escape out of the showcase's video closed the
 * showcase too: its own timer had armed it while the key was still down). A new press of the key is read again. */
void input_swallow_held(void);

/* input_get_key's: F5's 00464a68 and the joystick for 0043d4c0 (its block, 004fcdcc, 004bb908, its read); NULL
 * none (no sound toggle, no joystick). */
void input_on_keys(void (*mute)(void),
                   void (*joystick)(JoyState **j, int32_t *present, int32_t *device, const JoyOps **ops));
/* The short 004f9e8c input_get_key reads F1..F4 by while set (the graphics screen's); NULL none. */
void input_function_keys(const int16_t *flag);
/* Port: while `on`, input_get_key also names PageUp (0x4900) and PageDown (0x5100) when no other key is held; off, as the exe. */
void input_page_keys(int on);
/* Ctrl+F10's words: the short 0052b312 (a link game) and 0052b314 it sets to 1 then (the link dropped); NULL none. */
void input_link_words(int16_t *link_game, int16_t *link_lost);

/* The OS events pumped, the pointer synced, 1 ms given back; a window closed
 * ends the process after input_on_close's hook. */
void input_pump(void);

/* A window closed: `hook` runs before the process ends (the front end's config.dat save); NULL none. */
void input_on_close(void (*hook)(void));
/* port: for a loop that reads the window itself and ends the process on its close (the pause menu's): input_on_close's hook, once. */
void input_run_close_hook(void);
/* port: the window's close asks first: `ask` (the screen's own question, 1 for yes) is called from input_pump when the window was closed, and
 * only a yes ends the process; a no goes on where the player was. One question at a time: closes while it is open are dropped. NULL: a close ends
 * the process at once. */
void input_on_close_ask(int (*ask)(void));

/* 0049b6fc: next typed character in the game's encoding (CP437, as its
 * fonts), 0x08 backspace, 0x0d Enter, 0x1b Escape, KEY_DELETE, or 0. */
int input_next_char(void);

/* port: the menus' joystick button now (0043d4c0's button key: 0x20 for the first, 0xd for the second), 0 with none down or no joystick */
int32_t input_menu_button(void);

#endif

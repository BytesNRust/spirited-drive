/* The game's own mouse pointer: a sprite from mouse.fsh drawn over the
 * screen, a position the game may move (to keep keyboard and mouse
 * selection in sync) and a button state. In a window the port never moves
 * the OS cursor: keyboard moves only the game's pointer. */
#ifndef TNFS_POINTER_H
#define TNFS_POINTER_H

#include <stdint.h>

enum {
    POINTER_BUTTON_NONE = 0,
    POINTER_BUTTON_SELECT = 1,  /* left */
    POINTER_BUTTON_BACK = 2     /* right */
};

int pointer_load(int variant);  /* 00441530: 0 mouse.fsh, 1 gmouse.fsh */
void pointer_free(void);

void pointer_sync_from_os(void);                      /* window thread, WM_MOUSEMOVE */
void pointer_move_to(int x, int y);                   /* 00464038 */
int pointer_in_rect(int x0, int x1, int y0, int y1);  /* 00463f80 */
void pointer_activate_if_moved(void);                 /* 00464088 */
void pointer_off(void);                               /* 00464060 */
/* 004322f8's end with a mouse (00489e68 answers 1 under Windows): 00524790 1, 00524792 0 */
void pointer_start(void);
int pointer_active(void);                             /* 00524790 */
void pointer_show(void);                              /* 00441798 */
/* port: for a wait that keeps its screen's loop from running: the pointer, when it is on the screen, drawn where the mouse is now */
void pointer_follow(void);
int pointer_read_buttons(void);                       /* 004417f8 */
int pointer_take_wheel(void);                        /* port (dep59 showcase): the wheel's notches since the last call, + up, - down */
/* 004417f8 without the pointer drawn: a movie's frames hide it in the original, the port's overlay would stay */
int pointer_buttons_unseen(void);
int pointer_drawn(void);      /* port: 1 while the pointer's sprite is on what is presented */
void pointer_undraw(void);    /* port: the sprite taken off what is presented (a movie has no pointer); it comes back when pointer_show draws it */
void pointer_click_feedback(void);                    /* 00441814 */
/* port: for a screen that just came up: what was pressed before it, kept or still queued, is let go, so a click (or a second one of a
 * double click) made for the screen before does nothing on this one. A button still held reads down until let go. */
void pointer_forget_presses(void);
/* what 00441814 runs while it waits (0046417c, the music); the game sets it */
void pointer_on_wait(void (*service)(void));
void pointer_position(int *x, int *y);                /* 004c6110 / 004c6114 */
/* 0047723c: the pointer kept to x0 <= x <= x1, y0 <= y <= y1 from now on (004772f8 clamps it at once); the whole
 * 640x480 until a screen sets one. In a window the OS cursor is not warped, only the game's pointer.
 * port: on a wide screen the mouse over the darkened sides does nothing, unless the range reaches there (x0 < 0, x1 > 640):
 * a screen that sets such a range draws the pointer there itself and puts the range back when it is left. */
void pointer_range(int x0, int y0, int x1, int y1);
void pointer_mark(void);                              /* 00441858: the marks where it is */
/* The pointer's art as 00441530 takes it for the race's (00509eb0..: "ptr0", "ptr1", "ptr2"): the raw entry of
 * "ptr<which>", NULL when it is not loaded */
const uint8_t *pointer_shape(int which);

/* port: sets used[i] to 1 for each palette index the pointer's sprite draws with (the overlay is not in the picture, so
 * a colour only it uses looks free there); leaves the rest as it was. Nothing when no pointer is loaded. */
void pointer_colours_used(uint8_t used[256]);

/* The short 00524790 itself, which the screens read while show, activate
 * and off write it: one word, as the original's. */
int16_t *pointer_active_word(void);
/* A screen holding the short by value: `copy` kept equal to it while bound
 * (NULL none); the binding before is returned to restore on leaving. */
int16_t *pointer_bind_active(int16_t *copy);

#endif

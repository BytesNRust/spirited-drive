/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's window: SDL, the renderer and ImGui around manager_ui.h, and what a test needs to click in it. */
#ifndef TNFS_MANAGER_WINDOW_H
#define TNFS_MANAGER_WINDOW_H

#include <SDL3/SDL.h>

#include "manager_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* after SDL_Init. 1, or 0 with `why` */
int manager_window_open(const char *title, char *why, size_t why_cap);
void manager_window_close(void);
/* 1 on a handheld game device (launcher/handheld.h): the window covers the screen */
int manager_window_full_screen(void);

/* gives ImGui the events waiting, and a zip dropped on the window to m->zip; 0 once the window was asked to close */
int manager_window_events(Manager *m);
/* the system's file dialog for a zip; the one picked goes to m->zip at a later manager_window_events */
void manager_window_pick_zip(void);
/* the system's file dialog for a PNG picture; the one picked goes the same way */
void manager_window_pick_picture(void);
/* the system's file dialog for the game's program; the one picked goes to m->picked_game at a later manager_window_events */
void manager_window_pick_game(void);
/* the system's folder dialog for the data folder; the one picked goes to m->data_picked */
void manager_window_pick_data(void);
/* the system's dialog for the CD: its folder, or with `image` an ISO image; the one picked goes to m->cd_source at a later manager_window_events */
void manager_window_pick_cd(int image);
/* answers the CD's dialog (`data`: the data folder's) as SDL does when it cannot show one: a scripted run */
void manager_window_no_chooser(int data);
/* a file's drop, as the system's; `path` must outlive the event */
void manager_window_drop(const char *path);
void manager_window_resize(int w, int h);
void manager_window_size(int *w, int *h);   /* as the player dragging it to that size; SDL keeps the minimum */
/* the PNG at `path` as a picture to draw, or NULL; SDL_DestroyTexture when done with it */
SDL_Texture *manager_window_picture(const char *path);
/* `rgb` (w x h, three bytes a pixel) as a picture to draw, or NULL */
SDL_Texture *manager_window_rgb(const uint8_t *rgb, int w, int h);
/* the art behind every page, header band included (launcher/art/background.png), or NULL */
SDL_Texture *manager_window_background(void);
/* lays out and draws one frame (not shown yet: a picture is read between this and present) */
/* a page, assistant step or progress change fades the old page out to black and the new one in (~220 ms); off in scripted runs, whose frames must not depend on time (but for the test that asks, with a clock stepped per frame: on = 2) */
void manager_window_fade(int on);
int manager_window_fade_phase(void);   /* 1 the old page fading out, 2 the new one fading in, 0 neither (on the last frame) */
int manager_window_fade_alpha(void);   /* 0..255 the fading picture's opacity on the last frame (a test reads it: a picture of a headless run may be empty) */
void manager_window_frame(Manager *m);
void manager_window_present(void);
SDL_Renderer *manager_window_renderer(void);
/* which faces are in use, for the tests */
void manager_window_font_line(char *out, size_t cap);

/* 1 while a pad button was the last input, 0 once the mouse moved */
int manager_window_pad_mode(void);
/* the scale the style and the text are drawn at now: what the display asks beyond its pixel density (1 on a Mac) */
float manager_window_scale(void);
/* the middle of the widget drawn under `name` in the last frame (ui_probe.h): 1, or 0 when there is none */
int manager_window_find(const char *name, float *x, float *y);
/* `text` as typed on the keyboard; it must stay until the events are read */
void manager_window_type(const char *text);
/* a key pressed (down 1) or released, by its SDL name (Down, Return, Escape...); 0: no such key */
int manager_window_key(const char *name, int down);
/* the tests' pad: a virtual gamepad plugged in (1, or 0), and one of its buttons ("start", "left", "r1"...) pressed (down 1) or let go (0); 0 for a name it does not know */
int manager_window_pad_plug(void);
int manager_window_pad_button(const char *name, int down);
/* a mouse's event at x, y: the button pressed (1), let go (-1), or only moved there (0) */
void manager_window_mouse(float x, float y, int button);

#ifdef __cplusplus
}
#endif

#endif

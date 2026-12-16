/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's progress screen (notes/work/manager-installer-look): the rev counter fills as the CD's data is copied, with the percentage under its
 * hub and, at the bottom, the file being copied, the megabytes and CANCEL. The art (launcher/art/dashboard.png) is compiled in. */
#ifndef TNFS_MANAGER_GAUGE_H
#define TNFS_MANAGER_GAUGE_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the art behind the screen as a picture to draw with `renderer`, or NULL; SDL_DestroyTexture when done with it */
SDL_Texture *manager_gauge_art(SDL_Renderer *renderer);
/* draws the screen over the whole window, inside an ImGui frame: `fraction` from 0 to 1, `file` the one being copied ("" for none). 1 when CANCEL was
 * pressed in this frame */
int manager_gauge_draw(SDL_Texture *art, float fraction, const char *file, long done_mb, long total_mb);

#ifdef __cplusplus
}
#endif

#endif

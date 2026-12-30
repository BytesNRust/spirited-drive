/* The Track light window's Shade tab (light_shade_panel.cpp): what ui.cpp calls for its pictures. */
#ifndef TNFS_TRACK_EDITOR_LIGHT_SHADE_H
#define TNFS_TRACK_EDITOR_LIGHT_SHADE_H

#include "panels.h"

struct SDL_Renderer;

/* Every frame, before the panels: makes the pictures of the road textures the tab asked for in the last one. */
void light_shade_textures(SDL_Renderer *ren, App *a);

#endif

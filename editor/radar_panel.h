/* The radar detector of an added car, on Preview's Dash view: the dashboard's picture, clicked to place it (mod.ini's radar_detector=, formats/radar_box.h). */
#pragma once

extern "C" {
#include "app.h"
}

#include <SDL3/SDL.h>

void radar_view(App *a, SDL_Renderer *ren);

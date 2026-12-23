/* The exhaust pipes of the open car in Studio's Model window: the rows of its section and, while that is open, the numbered markers on the car. */
#pragma once

extern "C" {
#include "app.h"
#include "raster/orbit.h"
}

#include "imgui.h"

/* the "Exhaust pipes" section at the top of the Model window; true in the frame it was just opened */
bool pipes_section(App *a);

/* over the Model view's picture (w x h pixels, drawn from `from` to `to`, `o` its camera) inside the area at `at`: the markers, dragged with the mouse. Nothing while the section is closed. */
void pipes_markers(App *a, const Orbit *o, int w, int h, ImVec2 from, ImVec2 to, ImVec2 at, ImVec2 area);

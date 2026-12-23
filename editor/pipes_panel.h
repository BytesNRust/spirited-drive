/* The exhaust pipes of the open car in Studio's Model window: its box, the rows and, while that is on, the numbered markers on the car. */
#pragma once

extern "C" {
#include "app.h"
#include "raster/orbit.h"
}

#include "imgui.h"

/* the Model window's "Exhaust pipes" box, on a row of its toolbar; and, while it is on, the rows under the toolbar: true in the frame they appear */
void pipes_toggle(App *a);
bool pipes_section(App *a);

/* over the Model view's picture (w x h pixels, drawn from `from` to `to`, `o` its camera) inside the area at `at`: the markers, dragged with the mouse. Nothing while the section is closed. */
void pipes_markers(App *a, const Orbit *o, int w, int h, ImVec2 from, ImVec2 to, ImVec2 at, ImVec2 area);

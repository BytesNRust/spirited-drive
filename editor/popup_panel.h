/* The pop-up headlights drawn on the open car in Studio's Model window: its box, the rows and, while that is on, the lid's faces marked by clicking the car. */
#pragma once

extern "C" {
#include "app.h"
#include "model_scene.h"
}

#include "imgui.h"

/* the Model window's "Pop-up headlights" box, on a row of its toolbar; and, while it is on, the rows under the toolbar */
void popup_toggle(App *a);
void popup_section(App *a);
/* The card's lids on the scene's car: every frame, cheap while nothing changes. True when the car changed and its picture is to be drawn again. */
bool popup_apply(const App *a, ModelScene *scene);
/* Over the Model view's picture (w x h pixels, drawn from `from` to `to`): the marked faces outlined and, when `clicked` (a click that did not turn the car), the face
 * under the mouse marked or unmarked. Nothing while the section is closed. */
void popup_picture(App *a, const ModelScene *scene, int w, int h, ImVec2 from, ImVec2 to, bool clicked);

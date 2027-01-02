// The Studio's colour swatch: a click opens the picker, a square of the hue's shades with a hue bar beside it.
#pragma once

#include "imgui.h"

// ImGui::ColorEdit3 with the Studio's picker; true when `rgb` changed
bool colour_edit(const char *label, float rgb[3], ImGuiColorEditFlags flags);

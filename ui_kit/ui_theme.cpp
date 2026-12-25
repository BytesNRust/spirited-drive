/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui_theme.h"

#include "imgui.h"

void ui_theme_apply(void)
{
    ImGui::StyleColorsDark();
}

// Every blue of the dark theme turns into the red of the game's icon; greys and the rest stay.
void ui_theme_apply_brand(void)
{
    ui_theme_apply();
    for (ImVec4 &c : ImGui::GetStyle().Colors) {
        float h, s, v;
        ImGui::ColorConvertRGBtoHSV(c.x, c.y, c.z, h, s, v);
        if (h < 0.5f || h > 0.75f || s < 0.25f) continue;
        ImGui::ColorConvertHSVtoRGB(0.0f, s * 1.3f > 1.0f ? 1.0f : s * 1.3f, v * 0.85f, c.x, c.y, c.z);
    }
    // red is darker to the eye than ImGui's blue: what rests on the page is more solid
    ImVec4 *const colors = ImGui::GetStyle().Colors;
    colors[ImGuiCol_Button].w = 0.75f;
    colors[ImGuiCol_Header].w = 0.65f;
    colors[ImGuiCol_TabSelected] = ImVec4(0.90f, 0.16f, 0.12f, 1.0f);
}

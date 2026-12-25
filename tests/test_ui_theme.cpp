/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's colours are the game's reds: no blue is left in its theme, and Studio's theme is as it was. */
#include "imgui.h"
#include "ui_theme.h"

#include <stdio.h>
#include <string.h>

static int fails;

int main(void)
{
    ImGui::CreateContext();
    const ImGuiStyle &style = ImGui::GetStyle();
    ui_theme_apply();
    ImVec4 studio[ImGuiCol_COUNT];
    memcpy(studio, style.Colors, sizeof studio);
    ui_theme_apply_brand();
    for (int i = 0; i < ImGuiCol_COUNT; i++) {
        const ImVec4 c = style.Colors[i];
        if (c.w > 0.0f && c.z > c.x + 0.1f) printf("FAIL: %s is still blue (%.2f %.2f %.2f)\n", ImGui::GetStyleColorName(i), c.x, c.y, c.z), fails++;
    }
    static const ImGuiCol MAIN[] = { ImGuiCol_Button, ImGuiCol_ButtonHovered, ImGuiCol_Header, ImGuiCol_FrameBgHovered, ImGuiCol_CheckMark, ImGuiCol_SliderGrab };
    for (const ImGuiCol i : MAIN) {
        const ImVec4 c = style.Colors[i];
        if (!(c.x > 0.4f && c.x > 2.0f * c.y && c.x > 2.0f * c.z)) printf("FAIL: %s is not red (%.2f %.2f %.2f)\n", ImGui::GetStyleColorName(i), c.x, c.y, c.z), fails++;
    }
    // the chosen tab stands out from the others at a glance
    const ImVec4 tab = style.Colors[ImGuiCol_Tab], chosen = style.Colors[ImGuiCol_TabSelected];
    if (!(chosen.w >= 1.0f && chosen.x > tab.x * tab.w + 0.35f)) printf("FAIL: the chosen tab does not stand out (%.2f against %.2f)\n", chosen.x, tab.x * tab.w), fails++;
    ui_theme_apply();
    if (memcmp(studio, style.Colors, sizeof studio) != 0) printf("FAIL: the brand colours stay in Studio's theme\n"), fails++;
    ImGui::DestroyContext();
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}

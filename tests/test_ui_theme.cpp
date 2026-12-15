/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's theme is the brand's table (reds, cream, a gold focus ring, square chrome): no blue is left in it, and Studio's theme is as it was. */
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
    ui_theme_apply_manager();
    for (int i = 0; i < ImGuiCol_COUNT; i++) {
        const ImVec4 c = style.Colors[i];
        if (c.w > 0.0f && c.z > c.x + 0.1f) printf("FAIL: %s is still blue (%.2f %.2f %.2f)\n", ImGui::GetStyleColorName(i), c.x, c.y, c.z), fails++;
    }
    // the brand's table (notes/work/manager-brand-look, section 2): slot, colour
    static const struct { ImGuiCol slot; unsigned rgb; } TABLE[] = {
        { ImGuiCol_WindowBg, 0x14090a }, { ImGuiCol_ChildBg, 0x0b0506 }, { ImGuiCol_PopupBg, 0x0b0506 }, { ImGuiCol_TableRowBgAlt, 0x120807 },
        { ImGuiCol_Border, 0x3a1a14 }, { ImGuiCol_Separator, 0x3a1a14 }, { ImGuiCol_Text, 0xd9c9b6 }, { ImGuiCol_TextDisabled, 0x9a8a7e },
        { ImGuiCol_Button, 0x8a1008 }, { ImGuiCol_ButtonHovered, 0xb01008 }, { ImGuiCol_ButtonActive, 0xe2231a }, { ImGuiCol_Header, 0xa4442a },
        { ImGuiCol_FrameBg, 0x1c0d0a }, { ImGuiCol_CheckMark, 0xf8c800 }, { ImGuiCol_SliderGrab, 0xf8c800 }, { ImGuiCol_NavCursor, 0xf8c800 },
    };
    for (const auto &row : TABLE) {
        const ImVec4 c = style.Colors[row.slot];
        const unsigned got = ((unsigned)(c.x * 255.0f + 0.5f) << 16) | ((unsigned)(c.y * 255.0f + 0.5f) << 8) | (unsigned)(c.z * 255.0f + 0.5f);
        if (got != row.rgb) printf("FAIL: %s is %06x, not %06x\n", ImGui::GetStyleColorName(row.slot), got, row.rgb), fails++;
    }
    if (style.Colors[ImGuiCol_NavCursor].w < 1.0f) printf("FAIL: the focus ring is not solid gold\n"), fails++;
    if (style.WindowRounding != 0.0f || style.FrameRounding != 0.0f || style.ChildRounding != 0.0f || style.PopupRounding != 0.0f || style.FrameBorderSize != 1.0f)
        printf("FAIL: the chrome is not square with 1 px borders\n"), fails++;
    if (style.ItemSpacing.x != 10.0f || style.ItemSpacing.y != 8.0f || style.FramePadding.x != 12.0f || style.FramePadding.y != 8.0f) printf("FAIL: the spacing is not 10x8 / 12x8\n"), fails++;
    ui_theme_apply();
    if (ImGui::GetIO().Fonts->Fonts.Size != 0 || style.FontScaleDpi != 1.0f) printf("FAIL: Studio's theme carries the Manager's fonts or scale\n"), fails++;
    if (memcmp(studio, style.Colors, sizeof studio) != 0) printf("FAIL: the brand colours stay in Studio's theme\n"), fails++;
    ImGui::DestroyContext();
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}

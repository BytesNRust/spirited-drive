/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui_theme.h"

#include "imgui.h"

void ui_theme_apply(void)
{
    ImGui::StyleColorsDark();
}

namespace {

ImVec4 rgb(unsigned hex, float alpha = 1.0f)
{
    return ImVec4(((hex >> 16) & 0xff) / 255.0f, ((hex >> 8) & 0xff) / 255.0f, (hex & 0xff) / 255.0f, alpha);
}

}   // namespace

// notes/work/manager-brand-look-2026-12-15.md, section 2: explicit colours, one per slot (a gradient is not an ImGui colour: flat fills here)
void ui_theme_apply_manager(void)
{
    ImGuiStyle &style = ImGui::GetStyle();
    ImVec4 *const c = style.Colors;
    const unsigned ink = 0x14090a, panel = 0x0b0506, line = 0x3a1a14, text = 0xd9c9b6, cream = 0xe8d0b0, muted = 0x9a8a7e, gold = 0xf8c800;
    const unsigned red = 0x8a1008, red_hover = 0xb01008, red_down = 0xe2231a, rust = 0xa4442a, field = 0x1c0d0a;
    c[ImGuiCol_Text] = rgb(text);
    c[ImGuiCol_TextDisabled] = rgb(muted);
    c[ImGuiCol_WindowBg] = rgb(ink);
    c[ImGuiCol_ChildBg] = rgb(panel);
    c[ImGuiCol_PopupBg] = rgb(panel);
    c[ImGuiCol_Border] = rgb(line);
    c[ImGuiCol_BorderShadow] = rgb(0x000000, 0.0f);
    c[ImGuiCol_FrameBg] = rgb(field);
    c[ImGuiCol_FrameBgHovered] = rgb(0x2a1511);
    c[ImGuiCol_FrameBgActive] = rgb(0x3a1a14);
    c[ImGuiCol_TitleBg] = rgb(rust, 0.85f);
    c[ImGuiCol_TitleBgActive] = rgb(rust);
    c[ImGuiCol_TitleBgCollapsed] = rgb(ink);
    c[ImGuiCol_MenuBarBg] = rgb(panel);
    c[ImGuiCol_ScrollbarBg] = rgb(panel);
    c[ImGuiCol_ScrollbarGrab] = rgb(line);
    c[ImGuiCol_ScrollbarGrabHovered] = rgb(rust);
    c[ImGuiCol_ScrollbarGrabActive] = rgb(red_hover);
    c[ImGuiCol_CheckMark] = rgb(gold);
    c[ImGuiCol_SliderGrab] = rgb(gold);
    c[ImGuiCol_SliderGrabActive] = rgb(cream);
    c[ImGuiCol_Button] = rgb(red);
    c[ImGuiCol_ButtonHovered] = rgb(red_hover);
    c[ImGuiCol_ButtonActive] = rgb(red_down);
    c[ImGuiCol_Header] = rgb(rust, 0.7f);
    c[ImGuiCol_HeaderHovered] = rgb(rust, 0.85f);
    c[ImGuiCol_HeaderActive] = rgb(rust);
    c[ImGuiCol_Separator] = rgb(line);
    c[ImGuiCol_SeparatorHovered] = rgb(rust);
    c[ImGuiCol_SeparatorActive] = rgb(gold);
    c[ImGuiCol_ResizeGrip] = rgb(line);
    c[ImGuiCol_ResizeGripHovered] = rgb(rust);
    c[ImGuiCol_ResizeGripActive] = rgb(gold);
    c[ImGuiCol_Tab] = rgb(panel);
    c[ImGuiCol_TabHovered] = rgb(rust);
    c[ImGuiCol_TabSelected] = rgb(red);
    c[ImGuiCol_TableHeaderBg] = rgb(0x2a1511);
    c[ImGuiCol_TableBorderStrong] = rgb(line);
    c[ImGuiCol_TableBorderLight] = rgb(line, 0.6f);
    c[ImGuiCol_TableRowBg] = rgb(panel);
    c[ImGuiCol_TableRowBgAlt] = rgb(0x120807);
    c[ImGuiCol_CheckboxSelectedBg] = rgb(0x2a1511);
    c[ImGuiCol_TabDimmed] = rgb(panel);
    c[ImGuiCol_TabDimmedSelected] = rgb(0x5a0a05);
    c[ImGuiCol_TabSelectedOverline] = rgb(gold);
    c[ImGuiCol_TabDimmedSelectedOverline] = rgb(muted);
    c[ImGuiCol_DockingPreview] = rgb(rust, 0.7f);
    c[ImGuiCol_DockingEmptyBg] = rgb(ink);
    c[ImGuiCol_TextLink] = rgb(gold);
    c[ImGuiCol_TextSelectedBg] = rgb(rust, 0.5f);
    c[ImGuiCol_DragDropTarget] = rgb(gold);
    c[ImGuiCol_NavCursor] = rgb(gold);   // the keyboard and gamepad focus: unmissable
    c[ImGuiCol_NavWindowingHighlight] = rgb(cream, 0.7f);
    c[ImGuiCol_NavWindowingDimBg] = rgb(0x000000, 0.5f);
    c[ImGuiCol_ModalWindowDimBg] = rgb(0x000000, 0.6f);
    style.WindowRounding = style.ChildRounding = style.FrameRounding = style.PopupRounding = style.ScrollbarRounding = style.GrabRounding = style.TabRounding = 0.0f;
    style.WindowBorderSize = style.ChildBorderSize = style.PopupBorderSize = style.FrameBorderSize = 1.0f;
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.FramePadding = ImVec2(12.0f, 8.0f);
}

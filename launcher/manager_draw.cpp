// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_draw.h"

#include "manager_fonts.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

#include <math.h>

namespace {

const ImU32 HALO = IM_COL32(0x10, 0, 0, 40);
const char *g_focus_next = nullptr;

}

Page page_of()
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    const float dpi = ImGui::GetStyle().FontScaleDpi;
    Page p;
    p.d = ImGui::GetWindowDrawList();
    p.font = manager_font_display();
    p.at = view->WorkPos;
    p.size = view->WorkSize;
    p.s = SDL_min(dpi, SDL_min(p.size.x / DESIGN_W, p.size.y / DESIGN_H));
    p.left = p.at.x + SDL_max(PANEL_X * p.s, MENU_END * dpi);
    return p;
}

void upper(char *out, size_t cap, const char *text)
{
    SDL_strlcpy(out, text, cap);
    for (char *c = out; *c != '\0'; ++c)
        if (*c >= 'a' && *c <= 'z') *c = static_cast<char>(*c - 'a' + 'A');
}

float width_of(const Page &p, const char *text, float pt) { return p.font->CalcTextSizeA(pt * p.s, FLT_MAX, 0.0f, text).x; }
float ascent_of(const Page &p, float pt) { return p.font->GetFontBaked(pt * p.s)->Ascent; }

void put(const Page &p, float x, float y, const char *text, float pt, ImU32 colour, bool shadow)
{
    if (shadow) p.d->AddText(p.font, pt * p.s, ImVec2(x + 2 * p.s, y + 2 * p.s), SHADOW, text);
    p.d->AddText(p.font, pt * p.s, ImVec2(x, y), colour, text);
}

void put_on_baseline(const Page &p, float x, float base, const char *text, float pt, ImU32 colour) { put(p, x, base - ascent_of(p, pt), text, pt, colour); }

void halo(const Page &p, float x, float y, const char *text, float pt)
{
    for (int ring = 1; ring <= 3; ++ring)
        for (int i = 0; i < 8; ++i)
            p.d->AddText(p.font, pt * p.s, ImVec2(x + cosf(i * 0.785398f) * ring * 2.5f * p.s, y + sinf(i * 0.785398f) * ring * 2.5f * p.s), HALO, text);
}

void focus_next(const char *probe) { g_focus_next = probe; }

bool moved_from_here(ImGuiDir dir)
{
    static const ImGuiKey KEYS[4][3] = { { ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft, ImGuiKey_LeftArrow },
                                         { ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight, ImGuiKey_RightArrow },
                                         { ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp, ImGuiKey_UpArrow },
                                         { ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown, ImGuiKey_DownArrow } };
    if (!ImGui::IsItemFocused()) return false;
    for (const ImGuiKey key : KEYS[dir])
        if (ImGui::IsKeyPressed(key, false)) return true;
    return false;
}

bool spot(const char *probe, const ImVec2 &from, const ImVec2 &to, bool *lit)
{
    ImGui::SetCursorScreenPos(from);
    if (g_focus_next != nullptr && SDL_strcmp(g_focus_next, probe) == 0) {
        ImGui::SetKeyboardFocusHere();
        g_focus_next = nullptr;
    }
    ImGui::PushStyleColor(ImGuiCol_NavCursor, 0);   // no outline: what is picked lights up
    const bool pressed = ImGui::InvisibleButton(probe, ImVec2(to.x - from.x, to.y - from.y), ImGuiButtonFlags_EnableNav);
    ImGui::PopStyleColor();
    *lit = ImGui::IsItemHovered() || ImGui::IsItemActive() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
    ui_probe(probe);
    return pressed;
}

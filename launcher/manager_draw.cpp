// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_draw.h"

#include "imgui_internal.h"
#include "manager_fonts.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

#include <math.h>

namespace {

const ImU32 HALO = IM_COL32(0x10, 0, 0, 40);
const char *g_focus_next = nullptr;

struct NavItem {
    const char *probe;
    NavColumn column;
    bool preferred, focused;
    ImVec2 from, to;
};
NavItem g_items[32];
int g_item_count = 0;

bool pressed(ImGuiDir dir)
{
    static const ImGuiKey KEYS[4][3] = { { ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft, ImGuiKey_LeftArrow },
                                         { ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight, ImGuiKey_RightArrow },
                                         { ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp, ImGuiKey_UpArrow },
                                         { ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown, ImGuiKey_DownArrow } };
    for (const ImGuiKey key : KEYS[dir])
        if (ImGui::IsKeyPressed(key, ImGuiInputFlags_Repeat | ImGuiInputFlags_RepeatRateNavMove)) return true;   // as ImGui's own moves repeat
    return false;
}

// the item of a column the focus enters on: its preferred one, or else its first
int entry_of(int column)
{
    int first = -1;
    for (int i = 0; i < g_item_count; ++i) {
        if (g_items[i].column != column) continue;
        if (g_items[i].preferred) return i;
        if (first < 0) first = i;
    }
    return first;
}

// the nearest item of the same column beside this one (two buttons in a row), or -1
int beside(int from, int step)
{
    const NavItem &at = g_items[from];
    int best = -1;
    for (int i = 0; i < g_item_count; ++i) {
        const NavItem &it = g_items[i];
        if (i == from || it.column != at.column || it.from.y >= at.to.y || it.to.y <= at.from.y) continue;
        if ((it.from.x - at.from.x) * step <= 0.0f) continue;
        if (best < 0 || (it.from.x - g_items[best].from.x) * step < 0.0f) best = i;
    }
    return best;
}

// where a press leads from the focused item (-1: none has the focus)
int nav_target(int from, ImGuiDir dir)
{
    if (from < 0) return entry_of(NAV_RIGHT);
    const int column = g_items[from].column;
    if (dir == ImGuiDir_Up || dir == ImGuiDir_Down) {
        const int step = dir == ImGuiDir_Up ? g_item_count - 1 : 1;   // round the column: past an end is its other end
        for (int i = (from + step) % g_item_count; i != from; i = (i + step) % g_item_count)
            if (g_items[i].column == column) return i;
        return from;
    }
    const int step = dir == ImGuiDir_Left ? -1 : 1;
    if (const int i = beside(from, step); i >= 0) return i;
    for (int c = column + step; c >= 0 && c < NAV_COLUMNS; c += step)
        if (const int i = entry_of(c); i >= 0) return i;
    return from;
}

}

static float g_narrow = 1.0f;

void menu_narrow(float share) { g_narrow = share; }

float menu_factor(void)
{
    const ImGuiViewport *const view = ImGui::GetMainViewport();
    return SDL_clamp(view->WorkSize.x / (DESIGN_W * ImGui::GetStyle().FontScaleDpi), 0.8f, 1.0f) * g_narrow;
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
    p.dpi = dpi;
    p.s = SDL_min(dpi, SDL_min(p.size.x / DESIGN_W, p.size.y / DESIGN_H));
    p.left = p.at.x + SDL_max(PANEL_X * p.s, MENU_END * dpi * menu_factor());
    p.right = PANEL_X + (p.from_right(DESIGN_W - 24.0f) - p.left) / p.s;   // in a window narrower than the design the panel is narrower too: it keeps its margin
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
    if (shadow) p.d->AddText(p.font, pt * p.s, ImVec2(x + shadow_of(pt) * p.s, y + shadow_of(pt) * p.s), SHADOW, text);
    p.d->AddText(p.font, pt * p.s, ImVec2(x, y), colour, text);
}

void put_on_baseline(const Page &p, float x, float base, const char *text, float pt, ImU32 colour) { put(p, x, base - ascent_of(p, pt), text, pt, colour); }

void halo(const Page &p, float x, float y, const char *text, float pt)
{
    for (int ring = 1; ring <= 3; ++ring)
        for (int i = 0; i < 8; ++i)
            p.d->AddText(p.font, pt * p.s, ImVec2(x + cosf(i * 0.785398f) * ring * 2.5f * p.s, y + sinf(i * 0.785398f) * ring * 2.5f * p.s), HALO, text);
}

void focus_on(const char *probe) { g_focus_next = probe; }

void take_focus(const char *probe)
{
    if (g_focus_next == nullptr || SDL_strcmp(g_focus_next, probe) != 0) return;
    ImGui::SetKeyboardFocusHere();
    g_focus_next = nullptr;
}

void nav_item(const char *probe, NavColumn column, bool preferred)
{
    if ((ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0 || g_item_count >= static_cast<int>(SDL_arraysize(g_items))) return;
    g_items[g_item_count++] = { probe, column, preferred, ImGui::IsItemFocused(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax() };
}

void nav_end()
{
    int from = -1;
    bool page = false;
    for (int i = 0; i < g_item_count; ++i) {
        if (g_items[i].focused) from = i;
        if (g_items[i].column != NAV_MENU) page = true;
    }
    if (page && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        // ImGui's own search of this press is dropped: it would light a neighbour for the frame before the column's choice takes over
        const ImGuiContext &g = *ImGui::GetCurrentContext();
        if (g.NavMoveScoringItems && (g.NavMoveFlags & (ImGuiNavMoveFlags_IsTabbing | ImGuiNavMoveFlags_FocusApi)) == 0) {
            ImGui::NavMoveRequestCancel();
            ImGui::SetNavCursorVisible(true);
        }
        for (int d = 0; d < 4; ++d) {
            const ImGuiDir dir = static_cast<ImGuiDir>(d);
            if (!pressed(dir)) continue;
            const int to = nav_target(from, dir);
            if (to >= 0) g_focus_next = g_items[to].probe;
            break;
        }
    }
    g_item_count = 0;
}

bool spot(const char *probe, const ImVec2 &from, const ImVec2 &to, bool *lit, NavColumn column, bool preferred)
{
    ImGui::SetCursorScreenPos(from);
    take_focus(probe);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, 0);   // no outline: what is picked lights up
    const bool clicked = ImGui::InvisibleButton(probe, ImVec2(to.x - from.x, to.y - from.y), ImGuiButtonFlags_EnableNav);
    ImGui::PopStyleColor();
    *lit = ImGui::IsItemHovered() || ImGui::IsItemActive() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
    ui_probe(probe);
    nav_item(probe, column, preferred);
    return clicked;
}

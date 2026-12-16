// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_play_page.h"

#include "imgui.h"
#include "manager_fonts.h"
#include "tnfs_version.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

#include <math.h>

namespace {

const ImU32 CREAM = IM_COL32(0xE8, 0xD0, 0xB0, 255), YELLOW = IM_COL32(0xF8, 0xC8, 0x00, 255), ON_YELLOW = IM_COL32(0x50, 0, 0, 255);
const ImU32 DIM = IM_COL32(0xE0, 0xA8, 0x90, 255), SHADED = IM_COL32(0xAC, 0x74, 0x68, 255), SHADOW = IM_COL32(0, 0, 0, 255);
const ImU32 PANEL = IM_COL32(0x18, 0, 0, 165), HALO = IM_COL32(0x10, 0, 0, 40);
const float DESIGN_W = 960.0f, DESIGN_H = 640.0f;
const float PANEL_X = 236.0f, PANEL_Y = 168.0f, PANEL_W = 276.0f, PANEL_Y1 = 450.0f;
const float MENU_END = 232.0f;   // where the text menu and its gap end (manager_ui.cpp)
const float EDGE = 26.0f, LEFT = 16.0f, RULE_Y = 472.0f;
const float ROWS[4] = { 506.0f, 540.0f, 574.0f, 608.0f };   // the baselines the status rows and the links share
const char *const MISSING = "\xE2\x80\x94";
const char *const STANDARD = "Standard";

// The design's points on the window: sizes and places shrink together when the pad's larger style would not fit them
struct Page {
    ImDrawList *d;
    ImFont *font;
    ImVec2 at, size;
    float s, left;   // the scale, and where the panel starts
    float x(float design) const { return left + (design - PANEL_X) * s; }
    float y(float design) const { return at.y + design * s; }
    float from_right(float design) const { return at.x + size.x - (DESIGN_W - design) * s; }
    float from_bottom(float design) const { return at.y + size.y - (DESIGN_H - design) * s; }
};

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

void put(const Page &p, float x, float y, const char *text, float pt, ImU32 colour, bool shadow = true)
{
    if (shadow) p.d->AddText(p.font, pt * p.s, ImVec2(x + 2 * p.s, y + 2 * p.s), SHADOW, text);
    p.d->AddText(p.font, pt * p.s, ImVec2(x, y), colour, text);
}

void put_on_baseline(const Page &p, float x, float base, const char *text, float pt, ImU32 colour) { put(p, x, base - ascent_of(p, pt), text, pt, colour); }

// a soft dark ground under a word that sits straight on the art
void halo(const Page &p, float x, float y, const char *text, float pt)
{
    for (int ring = 1; ring <= 3; ++ring)
        for (int i = 0; i < 8; ++i)
            p.d->AddText(p.font, pt * p.s, ImVec2(x + cosf(i * 0.785398f) * ring * 2.5f * p.s, y + sinf(i * 0.785398f) * ring * 2.5f * p.s), HALO, text);
}

const char *const PROFILE_PROBES[PLAY_MODES] = { "mode_stock", "mode_restored", "mode_restomod" };

// ImGui looks for the next widget along a line from the one that has the focus, and the page's places are not level (the menu beside them would win).
// Where that goes wrong the focus is handed over by name: the widget with this name takes it in the frame that draws it next.
const char *g_focus_next = nullptr;

// the focused last item was left that way, by the D-pad, the left stick or the arrow keys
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

// a place the player can press; `lit` while the pointer, the pad's focus or a press is on it: then it is yellow with dark red on it
bool spot(const char *probe, const ImVec2 &from, const ImVec2 &to, bool *lit)
{
    ImGui::SetCursorScreenPos(from);
    if (g_focus_next != nullptr && SDL_strcmp(g_focus_next, probe) == 0) {
        ImGui::SetKeyboardFocusHere();
        g_focus_next = nullptr;
    }
    const bool pressed = ImGui::InvisibleButton(probe, ImVec2(to.x - from.x, to.y - from.y), ImGuiButtonFlags_EnableNav);
    *lit = ImGui::IsItemHovered() || ImGui::IsItemActive() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
    ui_probe(probe);
    return pressed;
}

void profile_radios(Manager *m, const Page &p)
{
    static const char *const NAMES[PLAY_MODES] = { "STOCK", "RESTORED", "RESTOMOD" };
    put(p, p.x(258), p.y(182), "PROFILE", 17, DIM);
    for (int i = 0; i < PLAY_MODES; ++i) {
        const float top = 212.0f + i * 38.0f;
        const bool on = m->choice.mode == i;
        bool lit = false;
        if (spot(PROFILE_PROBES[i], ImVec2(p.x(254), p.y(top - 4)), ImVec2(p.x(286) + width_of(p, NAMES[i], 24) + 8 * p.s, p.y(top + 30)), &lit)) m->choice.mode = i, m->mode_chosen = 1;
        if (i == PLAY_RESTOMOD && moved_from_here(ImGuiDir_Down)) g_focus_next = "edition";
        if (lit) p.d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), YELLOW);
        const ImU32 colour = lit ? ON_YELLOW : on ? YELLOW : CREAM;
        const ImVec2 centre(p.x(266), p.y(top + 13));
        p.d->AddCircle(centre, 8 * p.s, colour, 0, 2 * p.s);
        if (on) p.d->AddCircleFilled(centre, 4 * p.s, colour);
        put(p, p.x(286), p.y(top), NAMES[i], 24, colour, !lit);
    }
}

void edition_row(Manager *m, const Page &p, const char *id, const char *name)
{
    char probe[sizeof("edition_original") + EDITION_ID_MAX], shown[sizeof m->editions[0].name];
    SDL_snprintf(probe, sizeof probe, "edition_%s", id[0] != '\0' ? id : "original");
    upper(shown, sizeof shown, name);
    const bool on = SDL_strcmp(m->choice.edition, id) == 0;
    const ImVec2 row(SDL_max(220.0f * p.s, width_of(p, shown, 24) + 16 * p.s), 32 * p.s);
    ImGui::PushID(probe);   // two editions may share a name
    ImGui::PushStyleColor(ImGuiCol_Header, YELLOW);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, YELLOW);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, YELLOW);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    if (ImGui::Selectable("##row", on, 0, row)) SDL_strlcpy(m->choice.edition, id, sizeof m->choice.edition);
    ui_probe(probe);
    const bool lit = on || ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
    ImDrawList *const d = ImGui::GetWindowDrawList();
    if (lit) d->AddRectFilled(at, ImVec2(at.x + row.x, at.y + row.y), YELLOW);
    d->AddText(p.font, 24 * p.s, ImVec2(at.x + 8 * p.s, at.y + 4 * p.s), lit ? ON_YELLOW : CREAM, shown);
    ImGui::PopStyleColor(3);
    ImGui::PopID();
}

// the edition is Restomod's: shaded in the other profiles
void edition_selector(Manager *m, const Page &p)
{
    const bool mods = m->choice.mode == PLAY_RESTOMOD;
    const char *name = STANDARD;
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) name = m->editions[i].name;
    char shown[sizeof m->editions[0].name];
    upper(shown, sizeof shown, name);
    put(p, p.x(258), p.y(334), "EDITION", 17, mods ? DIM : SHADED);
    const float width = width_of(p, shown, 24), tri = p.x(258) + width + 14 * p.s;
    bool lit = false;
    ImGui::BeginDisabled(!mods);
    if (spot("edition", ImVec2(p.x(254), p.y(362)), ImVec2(tri + 22 * p.s, p.y(396)), &lit)) ImGui::OpenPopup("editions");
    ImGui::EndDisabled();
    if (moved_from_here(ImGuiDir_Up)) g_focus_next = "mode_restomod";
    if (moved_from_here(ImGuiDir_Right)) g_focus_next = "play";
    lit = lit && mods;
    if (lit) p.d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), YELLOW);
    const ImU32 colour = lit ? ON_YELLOW : mods ? CREAM : SHADED;
    put(p, p.x(258), p.y(366), shown, 24, colour, !lit);
    p.d->AddTriangleFilled(ImVec2(tri, p.y(375)), ImVec2(tri + 16 * p.s, p.y(375)), ImVec2(tri + 8 * p.s, p.y(385)), colour);
    ImGui::SetNextWindowPos(ImVec2(p.x(254), p.y(398)));
    if (ImGui::BeginPopup("editions")) {
        edition_row(m, p, "", STANDARD);
        for (int i = 0; i < m->edition_count; ++i) edition_row(m, p, m->editions[i].id, m->editions[i].name);
        ImGui::EndPopup();
    }
}

void play_word(Manager *m, const Page &p)
{
    const bool can_play = !(m->game[0] == '\0' || m->running || m->installing);
    const char *word = m->running ? "RUNNING" : "PLAY";
    const float pt = m->running ? 60.0f : 96.0f;
    const float right = p.from_right(934), base = p.y(PANEL_Y1), x = right - width_of(p, word, pt), top = base - ascent_of(p, pt);
    bool lit = false;
    ImGui::BeginDisabled(!can_play);
    if (spot("play", ImVec2(x - 8 * p.s, base - 78 * p.s), ImVec2(right + 8 * p.s, base + 10 * p.s), &lit)) m->play_asked = 1;
    ImGui::EndDisabled();
    if (moved_from_here(ImGuiDir_Left)) g_focus_next = m->choice.mode == PLAY_RESTOMOD ? "edition" : PROFILE_PROBES[m->choice.mode];
    // a pad needs no first move to reach PLAY: it has the focus when the Manager starts and whenever the page is opened; Start plays from anywhere, but not over an open popup
    static int settled = 0;
    static int frame = 0;
    if (ImGui::GetFrameCount() != frame + 1) settled = 0;   // the page was not drawn in the last frame
    frame = ImGui::GetFrameCount();
    if (++settled == 1 && can_play) ImGui::SetKeyboardFocusHere(-1);
    if (can_play && ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) m->play_asked = 1;
    lit = lit && can_play;
    halo(p, x, top, word, pt);
    if (lit) p.d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), YELLOW);
    else p.d->AddText(p.font, pt * p.s, ImVec2(x + 6 * p.s, top + 6 * p.s), SHADOW, word);
    put(p, x, top, word, pt, lit ? ON_YELLOW : can_play ? CREAM : SHADED, !lit);
}

// what went wrong, under the edition
void page_note(const Manager *m, const Page &p)
{
    const char *note = m->message[0] != '\0' ? m->message : m->choice.mode == PLAY_RESTOMOD ? m->notice : "";
    if (note[0] == '\0') return;
    ImFont *const font = ImGui::GetFont();
    p.d->AddText(font, UI_FONT_BODY * p.s, ImVec2(p.x(258), p.y(398)), CREAM, note, nullptr, 246 * p.s);
}

void star(const Page &p, float cx, float cy)
{
    ImVec2 points[10];
    for (int i = 0; i < 10; ++i) {
        const float a = -1.570796f + i * 0.628319f, r = (i % 2 == 0 ? 11.0f : 4.6f) * p.s;
        points[i] = ImVec2(cx + cosf(a) * r, cy + sinf(a) * r);
    }
    p.d->AddConcavePolyFilled(points, 10, YELLOW);
}

void link(const Page &p, const char *probe, const char *text, float base, int *asked)
{
    const float right = p.from_right(936), x = right - width_of(p, text, 18), top = base - ascent_of(p, 18);
    bool lit = false;
    if (spot(probe, ImVec2(x - 6 * p.s, base - 20 * p.s), ImVec2(right + 6 * p.s, base + 8 * p.s), &lit)) *asked = 1;
    if (lit) p.d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), YELLOW);
    else halo(p, x, top, text, 18);
    put(p, x, top, text, 18, lit ? ON_YELLOW : CREAM, !lit);
}

}   // namespace

void manager_status_values(const Manager *m, const char *value[MANAGER_STATUS_VALUES])
{
    static const char *const PROFILES[PLAY_MODES] = { "Stock", "Restored", "Restomod" };
    value[0] = m->cd_set ? "Installed" : "Not installed";
    value[1] = m->game[0] != '\0' ? TNFS_VERSION : MISSING;
    value[2] = PROFILES[m->choice.mode];
    value[3] = MISSING;
    if (m->choice.mode != PLAY_RESTOMOD) return;
    value[3] = STANDARD;
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) value[3] = m->editions[i].name;
}

void manager_play_page(Manager *m)
{
    const Page p = page_of();
    p.d->AddRectFilled(ImVec2(p.x(PANEL_X), p.y(PANEL_Y)), ImVec2(p.x(PANEL_X + PANEL_W), p.y(PANEL_Y1)), PANEL);
    profile_radios(m, p);
    edition_selector(m, p);
    page_note(m, p);
    play_word(m, p);
}

void manager_status_block(Manager *m)
{
    static const char *const LABELS[MANAGER_STATUS_VALUES] = { "CD DATA", "GAME VERSION", "PROFILE", "EDITION" };
    const Page p = page_of();
    const float rule = p.from_bottom(RULE_Y);
    p.d->AddRectFilled(ImVec2(p.at.x, rule), ImVec2(p.at.x + p.size.x, rule + 2 * p.s), SHADOW);
    put_on_baseline(p, p.at.x + LEFT * p.s, p.from_bottom(ROWS[0]), "STATUS", 20, CREAM);
    const char *value[MANAGER_STATUS_VALUES];
    manager_status_values(m, value);
    for (int i = 0; i < MANAGER_STATUS_VALUES; ++i) {
        const bool off = i == 3 && m->choice.mode != PLAY_RESTOMOD;
        char shown[64];
        upper(shown, sizeof shown, value[i]);
        const float base = p.from_bottom(ROWS[i]);
        put_on_baseline(p, p.at.x + 292 * p.s - width_of(p, LABELS[i], 18), base, LABELS[i], 18, off ? SHADED : CREAM);
        put_on_baseline(p, p.at.x + 314 * p.s, base, shown, 18, off ? SHADED : YELLOW);
    }
    link(p, "report_link", "REPORT AN ISSUE", p.from_bottom(ROWS[1]), &m->report_asked);
    link(p, "feedback_link", "JOIN THE DISCUSSION", p.from_bottom(ROWS[2]), &m->feedback_asked);
    link(p, "star_link", "STAR ON GITHUB", p.from_bottom(ROWS[3]), &m->star_asked);
    star(p, p.from_right(936) - width_of(p, "STAR ON GITHUB", 18) - EDGE * p.s * 0.75f, p.from_bottom(ROWS[3]) - 6 * p.s);
}

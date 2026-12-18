// SPDX-License-Identifier: GPL-3.0-or-later
#include "highlight_sound.h"
#include "manager_play_page.h"

extern "C" {   // game header: C
#include "game/sys/first_profile.h"
}
#include "imgui.h"
#include "manager_draw.h"
#include "manager_fonts.h"
#include "tnfs_version.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

#include <math.h>

namespace {

// two columns, the profiles and what the one chosen is (with the editions under it): the panel ends above the big PLAY
const float PANEL_Y = 168.0f, PANEL_W = 240.0f, PANEL_Y1 = 346.0f, ABOUT_X = 490.0f, EDITION_X = 600.0f, EDITION_Y = 302.0f;
const float PLAY_MARGIN = 22.0f;   // from the status block's rule to PLAY's baseline
const float ROW_X = 250.0f, ROW_END = PANEL_X + PANEL_W - 14.0f;   // the panel's rows, lit across its width
const float EDGE = 26.0f, LEFT = 16.0f, RULE_Y = 472.0f;
const float ROWS[4] = { 506.0f, 540.0f, 574.0f, 608.0f };   // the baselines the status rows and the links share
const char *const MISSING = "\xE2\x80\x94";
const char *const STANDARD = "Standard";

const char *const PROFILE_PROBES[PLAY_MODES] = { "mode_stock", "mode_restored", "mode_restomod" };

void profile_radios(Manager *m, const Page &p)
{
    static const char *const NAMES[PLAY_MODES] = { "STOCK", "RESTORED", "RESTOMOD" };
    put(p, p.x(258), p.y(182), "PROFILE", 20, DIM);
    for (int i = 0; i < PLAY_MODES; ++i) {
        const float top = 212.0f + i * 38.0f;
        const bool on = m->choice.mode == i;
        bool lit = false;
        if (spot(PROFILE_PROBES[i], ImVec2(p.x(ROW_X), p.y(top - 4)), ImVec2(p.x(ROW_END), p.y(top + 30)), &lit, NAV_MIDDLE, on && i != PLAY_RESTOMOD)) m->choice.mode = i, m->mode_chosen = 1;
        if (lit) highlight_sound_lit(PROFILE_PROBES[i]);
        if (lit) p.d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), SHADE);
        const ImU32 colour = lit ? LIT : CREAM, radio = on ? YELLOW : colour;   // only the radio's button says which one is on
        const ImVec2 centre(p.x(266), p.y(top + 13));
        p.d->AddCircle(centre, 8 * p.s, radio, 0, 2 * p.s);
        if (on) p.d->AddCircleFilled(centre, 4 * p.s, radio);
        put(p, p.x(286), p.y(top), NAMES[i], 28, colour);
    }
}

void edition_row(Manager *m, const Page &p, const char *id, const char *name)
{
    char probe[sizeof("edition_original") + EDITION_ID_MAX], shown[sizeof m->editions[0].name];
    SDL_snprintf(probe, sizeof probe, "edition_%s", id[0] != '\0' ? id : "original");
    upper(shown, sizeof shown, name);
    const bool on = SDL_strcmp(m->choice.edition, id) == 0;
    const ImVec2 row(SDL_max((ROW_END - ROW_X - 16.0f) * p.s, width_of(p, shown, 28) + 32 * p.s), 32 * p.s);
    ImGui::PushID(probe);   // two editions may share a name
    ImGui::PushStyleColor(ImGuiCol_Header, 0);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, 0);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, 0);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, 0);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    if (ImGui::Selectable("##row", on, 0, row)) SDL_strlcpy(m->choice.edition, id, sizeof m->choice.edition);
    ui_probe(probe);
    const bool lit = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
    if (lit) highlight_sound_lit(id);
    ImDrawList *const d = ImGui::GetWindowDrawList();
    if (on) d->AddCircleFilled(ImVec2(at.x + 10 * p.s, at.y + row.y * 0.5f), 5 * p.s, YELLOW);
    d->AddText(p.font, 28 * p.s, ImVec2(at.x + 24 * p.s, at.y + 2 * p.s), lit ? LIT : CREAM, shown);
    ImGui::PopStyleColor(4);
    ImGui::PopID();
}

// the edition is Restomod's: shaded in the other profiles. Offered only when there is one besides Standard
void edition_selector(Manager *m, const Page &p)
{
    if (m->edition_count == 0) return;
    const bool mods = m->choice.mode == PLAY_RESTOMOD;
    const char *name = STANDARD;
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) name = m->editions[i].name;
    char shown[sizeof m->editions[0].name];
    upper(shown, sizeof shown, name);
    put(p, p.x(ABOUT_X), p.y(EDITION_Y + 6), "EDITION", 20, mods ? DIM : SHADED);
    const float end = p.right - 24.0f, tri = p.x(end - 16);   // the list's arrow at the row's end
    bool lit = false;
    ImGui::BeginDisabled(!mods);
    if (spot("edition", ImVec2(p.x(EDITION_X - 8), p.y(EDITION_Y - 2)), ImVec2(p.x(end), p.y(EDITION_Y + 32)), &lit, NAV_MIDDLE, true)) ImGui::OpenPopup("editions");
    ImGui::EndDisabled();
    lit = lit && mods;
    if (lit) highlight_sound_lit("edition");
    const ImU32 colour = lit ? LIT : mods ? CREAM : SHADED;
    put(p, p.x(EDITION_X), p.y(EDITION_Y), shown, 28, colour);
    p.d->AddTriangleFilled(ImVec2(tri, p.y(EDITION_Y + 9)), ImVec2(tri + 16 * p.s, p.y(EDITION_Y + 9)), ImVec2(tri + 8 * p.s, p.y(EDITION_Y + 19)), colour);
    ImGui::SetNextWindowPos(ImVec2(p.x(EDITION_X - 8), p.y(EDITION_Y + 34)));
    if (ImGui::BeginPopup("editions")) {
        edition_row(m, p, "", STANDARD);
        for (int i = 0; i < m->edition_count; ++i) edition_row(m, p, m->editions[i].id, m->editions[i].name);
        ImGui::EndPopup();
    }
}

// what the chosen profile is, in the words of the game's first start
void profile_about(const Manager *m, const Page &p)
{
    const Profile profile = static_cast<Profile>(m->choice.mode);
    put(p, p.x(ABOUT_X), p.y(182), manager_profile_about(m), 20, CREAM);
    p.d->AddText(ImGui::GetFont(), 16.0f * p.s, ImVec2(p.x(ABOUT_X), p.y(212)), CREAM, first_profile_changes(profile), nullptr, (p.right - 24.0f - ABOUT_X) * p.s);
}

void play_word(Manager *m, const Page &p)
{
    const bool can_play = !(m->game[0] == '\0' || m->running || m->installing);
    const char *word = m->running ? "RUNNING" : "PLAY";
    const float pt = m->running ? 70.0f : 112.0f;
    const float right = p.from_right(934), base = p.from_bottom(RULE_Y) - PLAY_MARGIN * p.s, x = right - width_of(p, word, pt), top = base - ascent_of(p, pt);
    bool lit = false;
    ImGui::BeginDisabled(!can_play);
    if (spot("play", ImVec2(x - 8 * p.s, base - 90 * p.s), ImVec2(right + 8 * p.s, base + 10 * p.s), &lit, NAV_RIGHT, true)) m->play_asked = 1;
    // PLAY has the focus before any move, with no cursor shown yet, and ImGui presses nothing then: A, Enter and Space play all the same
    if (can_play && ImGui::IsItemFocused() && !ImGui::GetIO().NavVisible && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)
        && (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false) || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)
            || ImGui::IsKeyPressed(ImGuiKey_Space, false)))
        m->play_asked = 1;
    ImGui::EndDisabled();
    // a pad needs no first move to reach PLAY: it has the focus when the Manager starts and whenever the page is opened; Start plays from anywhere, but not over an open popup
    static int settled = 0;
    static int frame = 0;
    if (ImGui::GetFrameCount() != frame + 1) settled = 0;   // the page was not drawn in the last frame
    frame = ImGui::GetFrameCount();
    if (++settled == 1 && can_play) ImGui::SetKeyboardFocusHere(-1);
    if (can_play && ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) m->play_asked = 1;
    lit = lit && can_play;
    if (lit) highlight_sound_lit("play");
    halo(p, x, top, word, pt);
    p.d->AddText(p.font, pt * p.s, ImVec2(x + 6 * p.s, top + 6 * p.s), SHADOW, word);
    put(p, x, top, word, pt, lit ? LIT : can_play ? CREAM : SHADED);   // only the letters light
}

// what went wrong, under the panel
void page_note(const Manager *m, const Page &p)
{
    const char *note = m->message[0] != '\0' ? m->message : m->choice.mode == PLAY_RESTOMOD ? m->notice : "";
    if (note[0] == '\0') return;
    ImFont *const font = ImGui::GetFont();
    p.d->AddText(font, TEXT_PT * p.s, ImVec2(p.x(258), p.y(PANEL_Y1 + 10)), CREAM, note, nullptr, 420.0f * p.s);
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
    const float right = p.from_right(936), x = right - width_of(p, text, 22), top = base - ascent_of(p, 22);
    bool lit = false;
    if (spot(probe, ImVec2(x - 6 * p.s, base - 20 * p.s), ImVec2(right + 6 * p.s, base + 8 * p.s), &lit, NAV_RIGHT)) *asked = 1;
    if (lit) highlight_sound_lit(probe);
    halo(p, x, top, text, 22);
    put(p, x, top, text, 22, lit ? LIT : CREAM);
}

}   // namespace

const char *manager_profile_about(const Manager *m) { return port_profile_line1(static_cast<Profile>(m->choice.mode)); }

void manager_status_values(const Manager *m, const char *value[MANAGER_STATUS_VALUES])
{
    static const char *const PROFILES[PLAY_MODES] = { "Stock", "Restored", "Restomod" };
    const bool cd = m->setup.installed || m->copy.state == SETUP_COPY_ASK_USAGE;   // copied: said before the question is answered
    value[0] = cd ? "Installed" : "Not installed";   // what Setup says, --data included
    value[1] = m->game[0] != '\0' ? TNFS_VERSION : MISSING;
    value[2] = cd ? PROFILES[m->choice.mode] : MISSING;   // with no copy there is nothing Play would start
    value[3] = MISSING;
    if (!cd || m->choice.mode != PLAY_RESTOMOD) return;
    value[3] = STANDARD;
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) value[3] = m->editions[i].name;
}

void manager_play_page(Manager *m)
{
    const Page p = page_of();
    p.d->AddRectFilled(ImVec2(p.x(PANEL_X), p.y(PANEL_Y)), ImVec2(p.x(p.right), p.y(PANEL_Y1)), PANEL);
    profile_radios(m, p);
    profile_about(m, p);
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
    put_on_baseline(p, p.at.x + LEFT * p.s, p.from_bottom(ROWS[0]), "INSTALL STATUS", 24, CREAM);
    const char *value[MANAGER_STATUS_VALUES];
    manager_status_values(m, value);
    for (int i = 0; i < MANAGER_STATUS_VALUES; ++i) {
        if (i == 3 && m->edition_count == 0) continue;   // no edition to speak of
        const bool off = i == 3 && m->choice.mode != PLAY_RESTOMOD;
        char shown[64];
        upper(shown, sizeof shown, value[i]);
        const float base = p.from_bottom(ROWS[i]);
        put_on_baseline(p, p.at.x + 292 * p.s - width_of(p, LABELS[i], 22), base, LABELS[i], 22, off ? SHADED : CREAM);
        put_on_baseline(p, p.at.x + 314 * p.s, base, shown, 22, off ? SHADED : YELLOW);
    }
    link(p, "report_link", "REPORT AN ISSUE", p.from_bottom(ROWS[1]), &m->report_asked);
    link(p, "feedback_link", "JOIN THE DISCUSSION", p.from_bottom(ROWS[2]), &m->feedback_asked);
    link(p, "star_link", "STAR ON GITHUB", p.from_bottom(ROWS[3]), &m->star_asked);
    star(p, p.from_right(936) - width_of(p, "STAR ON GITHUB", 22) - EDGE * p.s * 0.75f, p.from_bottom(ROWS[3]) - 6 * p.s);
}

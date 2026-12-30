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
#include <stdio.h>

namespace {

// two columns, the profiles and what the one chosen is (with the editions under it): the panel ends above the big PLAY
const float PANEL_Y = 168.0f, PANEL_MIN_W = 240.0f, EDITION_Y = 328.0f, ABOUT_MIN = 200.0f, DRIVE_GAP = 12.0f;   // the explanation's column needs ABOUT_MIN: narrower, it goes under the profile
const float PLAY_MARGIN = 22.0f;   // from the status block's rule to DRIVE's baseline
const float RULE_Y = 472.0f;
const float DRIVE_PT_NARROW = 56.0f;   // the big word's size when the window is narrow (running: 40)
const float ABOUT_PT = 20.0f, ABOUT_BODY_PT = 16.0f;
int g_columns = 2;

// what the last drawn page measured, for the scripted run (design points)
struct Seen {
    float panel_w, left_bottom, about_bottom, about_right, letters_top, letters_left, name_end, triangle;
    char name[64];
} g_seen;

// where the explanation goes and where the panel ends (design points), for the window as it is now
struct Layout {
    int columns;
    float about_x, about_y, about_width, bottom;
    float left_bottom;   // where the profiles' box ends; the explanation's box (box_x, box_y) is beside it or, in one column, under it
    float box_x, box_y, box_right;
    float panel_w;                 // the profiles' box: a quarter of the page, 240 at least
    float letters_top, letters_left;   // where DRIVE's letters start, in the boxes' frame
};

const char *drive_word(const Manager *m) { return m->running ? "RUNNING" : "DRIVE"; }

// 96 is the size before a mock-up round made it larger by mistake; smaller where the explanation goes under the profile
float drive_pt(const Manager *m, int columns) { return columns == 1 ? (m->running ? 40.0f : DRIVE_PT_NARROW) : m->running ? 60.0f : 96.0f; }

// DRIVE hangs from the window's bottom and the boxes from its top: its letters' top and left in the boxes' frame
void drive_letters(const Manager *m, const Page &p, Layout *l)
{
    const float pt = drive_pt(m, l->columns);
    const ImFontGlyph *const d = p.font->GetFontBaked(pt * p.s)->FindGlyph('D');
    const float base = p.from_bottom(RULE_Y) - PLAY_MARGIN * p.s;
    l->letters_top = (base - ascent_of(p, pt) + d->Y0 - p.y(0)) / p.s;
    l->letters_left = (p.from_right(934) - width_of(p, drive_word(m), pt) - p.x(PANEL_X)) / p.s + PANEL_X;
}

// the explanation's heading and the lines under it, in design points: the second starts below the first (10 points of air, 30 at least)
float about_head(const Manager *m, const Page &p, float width)
{
    return p.font->CalcTextSizeA(ABOUT_PT * p.s, FLT_MAX, width * p.s, manager_profile_about(m)).y / p.s;
}

float about_height(const Manager *m, const Page &p, float width)
{
    const char *const body = first_profile_changes(static_cast<Profile>(m->choice.mode));
    return SDL_max(30.0f, about_head(m, p, width) + 10.0f) + ImGui::GetFont()->CalcTextSizeA(ABOUT_BODY_PT * p.s, FLT_MAX, width * p.s, body).y / p.s;
}

Layout layout_of(const Manager *m, const Page &p)
{
    Layout l = {};
    const float edition_bottom = m->edition_count > 0 ? EDITION_Y + 44.0f : 326.0f;   // the radios end at 326, the edition selector under them
    l.panel_w = SDL_max(PANEL_MIN_W, (p.right + 24.0f) / 4.0f);
    const float about_x = PANEL_X + l.panel_w + 22.0f, wide = p.right - 24.0f - about_x;
    l.columns = wide >= ABOUT_MIN ? 2 : 1;
    drive_letters(m, p, &l);
    if (l.columns == 2) {
        l.about_x = about_x, l.about_y = 182.0f, l.about_width = wide;
        l.left_bottom = SDL_max(346.0f, edition_bottom + 16.0f);
        l.box_x = PANEL_X + l.panel_w + 8.0f, l.box_y = PANEL_Y, l.box_right = p.right;
        // the explanation's box ends with the left one, but never reaches DRIVE's letters; if its text does not fit above them, the box ends before them
        const float limit = l.letters_top - DRIVE_GAP;
        float text_end = l.about_y + about_height(m, p, wide) + 16.0f;
        if (text_end > limit) {
            l.box_right = SDL_min(p.right, l.letters_left - DRIVE_GAP);
            l.about_width = l.box_right - 12.0f - l.about_x;
            text_end = l.about_y + about_height(m, p, l.about_width) + 16.0f;
            l.bottom = SDL_max(l.left_bottom, text_end);
        } else {
            l.bottom = SDL_max(text_end, SDL_min(l.left_bottom, limit));
        }
    } else {
        l.left_bottom = SDL_max(346.0f, edition_bottom + 16.0f);
        l.box_x = PANEL_X, l.box_y = l.left_bottom + 8.0f;
        l.box_right = p.right;
        l.about_x = 258.0f, l.about_y = l.box_y + 14.0f, l.about_width = p.right - 24.0f - 258.0f;
        l.bottom = l.about_y + about_height(m, p, l.about_width) + 16.0f;
        // the big DRIVE is at the box's bottom right: where the box would reach it, the box ends before it
        const float drive_top = RULE_Y - PLAY_MARGIN - 0.8f * DRIVE_PT_NARROW;
        if (l.bottom > drive_top - 6.0f) {
            const float keep = width_of(p, "DRIVE", DRIVE_PT_NARROW) / p.s + 40.0f;
            l.box_right = p.right - keep;
            l.about_width = l.box_right - 12.0f - l.about_x;
            l.bottom = l.about_y + about_height(m, p, l.about_width) + 16.0f;
        }
    }
    return l;
}
const float ROW_X = 250.0f, NAME_X = 258.0f;   // the panel's rows, lit across its width
float row_end(const Layout &l) { return PANEL_X + l.panel_w - 14.0f; }
const ImU32 FOOTER = IM_COL32(0x18, 0, 0, 215);
const float LABEL_X = 200.0f, VALUE_X = 396.0f;   // the status's columns: labels from the left, values in their own
const float EDGE = 26.0f, LEFT = 16.0f;
const float ROWS[4] = { 506.0f, 540.0f, 574.0f, 608.0f };   // the baselines the status rows and the links share
const char *const MISSING = "\xE2\x80\x94";
const char *const STANDARD = "Standard";

const char *const PROFILE_PROBES[PLAY_MODES] = { "mode_stock", "mode_restored", "mode_restomod" };

void profile_radios(Manager *m, const Page &p, const Layout &l)
{
    static const char *const NAMES[PLAY_MODES] = { "STOCK '96", "RESTORED '96", "RESTOMOD '26" };
    put(p, p.x(258), p.y(182), "PROFILE", 20, DIM);
    for (int i = 0; i < PLAY_MODES; ++i) {
        const float top = 212.0f + i * 38.0f;
        const bool on = m->choice.mode == i;
        bool lit = false;
        if (spot(PROFILE_PROBES[i], ImVec2(p.x(ROW_X), p.y(top - 4)), ImVec2(p.x(row_end(l)), p.y(top + 30)), &lit, NAV_MIDDLE, on && i != PLAY_RESTOMOD)) m->choice.mode = i, m->mode_chosen = 1;
        if (lit) highlight_sound_lit(PROFILE_PROBES[i]);
        if (lit) p.d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), SHADE);
        const ImU32 colour = lit ? LIT : CREAM, radio = on ? YELLOW : colour;   // only the radio's button says which one is on
        const ImVec2 centre(p.x(266), p.y(top + 13));
        p.d->AddCircle(centre, 8 * p.s, radio, 0, 2 * p.s);
        if (on) p.d->AddCircleFilled(centre, 4 * p.s, radio);
        put(p, p.x(286), p.y(top), NAMES[i], 28, colour);
    }
}

void edition_row(Manager *m, const Page &p, const Layout &l, const char *id, const char *name)
{
    char probe[sizeof("edition_original") + EDITION_ID_MAX], shown[sizeof m->editions[0].name];
    SDL_snprintf(probe, sizeof probe, "edition_%s", id[0] != '\0' ? id : "original");
    upper(shown, sizeof shown, name);
    const bool on = SDL_strcmp(m->choice.edition, id) == 0;
    const ImVec2 row(SDL_max((row_end(l) - ROW_X - 16.0f) * p.s, width_of(p, shown, 28) + 32 * p.s), 32 * p.s);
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

// the name as far as it fits before the list's arrow, then "..."
void fit_name(const Page &p, char *name, size_t cap, float room)
{
    if (width_of(p, name, 28) <= room) return;
    size_t n = SDL_strlen(name);
    char cut[sizeof g_seen.name];
    do {
        while (n > 0 && (static_cast<unsigned char>(name[--n]) & 0xC0) == 0x80) { }   // one whole UTF-8 character less
        while (n > 0 && name[n - 1] == ' ') --n;
        SDL_snprintf(cut, sizeof cut, "%.*s...", static_cast<int>(n), name);
    } while (n > 0 && width_of(p, cut, 28) > room);
    SDL_strlcpy(name, cut, cap);
}

// the edition is Restomod's: shaded in the other profiles. Offered only when there is one besides Standard
void edition_selector(Manager *m, const Page &p, const Layout &l)
{
    if (m->edition_count == 0) return;
    const bool mods = m->choice.mode == PLAY_RESTOMOD;
    const char *name = STANDARD;
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) name = m->editions[i].name;
    char shown[sizeof m->editions[0].name];
    upper(shown, sizeof shown, name);
    put(p, p.x(NAME_X), p.y(EDITION_Y), "EDITION", 20, mods ? DIM : SHADED);
    const float y = EDITION_Y + 24.0f, tri = p.x(row_end(l) - 22);   // the list's arrow at the row's end
    fit_name(p, shown, sizeof shown, tri - 10 * p.s - p.x(NAME_X));
    SDL_strlcpy(g_seen.name, shown, sizeof g_seen.name);
    g_seen.name_end = (p.x(NAME_X) + width_of(p, shown, 28) - p.x(PANEL_X)) / p.s + PANEL_X;
    g_seen.triangle = row_end(l) - 22;
    bool lit = false;
    ImGui::BeginDisabled(!mods);
    if (spot("edition", ImVec2(p.x(ROW_X), p.y(y - 4)), ImVec2(p.x(row_end(l)), p.y(y + 30)), &lit, NAV_MIDDLE, true)) ImGui::OpenPopup("editions");
    ImGui::EndDisabled();
    lit = lit && mods;
    if (lit) highlight_sound_lit("edition");
    const ImU32 colour = lit ? LIT : mods ? CREAM : SHADED;
    put(p, p.x(NAME_X), p.y(y), shown, 28, colour);
    p.d->AddTriangleFilled(ImVec2(tri, p.y(y + 9)), ImVec2(tri + 16 * p.s, p.y(y + 9)), ImVec2(tri + 8 * p.s, p.y(y + 19)), colour);
    ImGui::SetNextWindowPos(ImVec2(p.x(ROW_X), p.y(y + 34)));
    if (ImGui::BeginPopup("editions")) {
        edition_row(m, p, l, "", STANDARD);
        for (int i = 0; i < m->edition_count; ++i) edition_row(m, p, l, m->editions[i].id, m->editions[i].name);
        ImGui::EndPopup();
    }
}

// what the chosen profile is, in the words of the game's first start
void profile_about(const Manager *m, const Page &p, const Layout &l)
{
    const char *const body = first_profile_changes(static_cast<Profile>(m->choice.mode));
    const float head = about_head(m, p, l.about_width);
    const float shadow = shadow_of(ABOUT_PT) * p.s, x = p.x(l.about_x), y = p.y(l.about_y), wrap = l.about_width * p.s;
    p.d->AddText(p.font, ABOUT_PT * p.s, ImVec2(x + shadow, y + shadow), SHADOW, manager_profile_about(m), nullptr, wrap);
    p.d->AddText(p.font, ABOUT_PT * p.s, ImVec2(x, y), CREAM, manager_profile_about(m), nullptr, wrap);
    const float by = p.y(l.about_y + SDL_max(30.0f, head + 10.0f)), bs = shadow_of(ABOUT_BODY_PT) * p.s;
    p.d->AddText(ImGui::GetFont(), ABOUT_BODY_PT * p.s, ImVec2(x + bs, by + bs), SHADOW, body, nullptr, wrap);
    p.d->AddText(ImGui::GetFont(), ABOUT_BODY_PT * p.s, ImVec2(x, by), CREAM, body, nullptr, wrap);
}

void play_word(Manager *m, const Page &p)
{
    const bool can_play = !(m->game[0] == '\0' || m->running || m->installing);
    const char *word = drive_word(m);
    const float pt = drive_pt(m, g_columns);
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
    p.d->AddText(p.font, pt * p.s, ImVec2(x + shadow_of(pt) * p.s, top + shadow_of(pt) * p.s), SHADOW, word);
    put(p, x, top, word, pt, lit ? LIT : can_play ? CREAM : SHADED);   // only the letters light
}

// what went wrong, under the panel
void page_note(const Manager *m, const Page &p, const Layout &l)
{
    const char *note = m->message[0] != '\0' ? m->message : m->choice.mode == PLAY_RESTOMOD ? m->notice : "";
    if (note[0] == '\0') return;
    ImFont *const font = ImGui::GetFont();
    // under the profiles' box (in one column, under the explanation's); where the explanation's box reaches lower, the message stays left of it
    const float bottom = l.columns == 2 ? l.left_bottom : l.bottom;
    const float width = l.columns == 2 && l.bottom > bottom + 8.0f ? l.box_x - 8.0f - NAME_X : 420.0f;
    p.d->AddText(font, TEXT_PT * p.s, ImVec2(p.x(NAME_X), p.y(bottom + 10)), CREAM, note, nullptr, width * p.s);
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

int manager_play_columns(void) { return g_columns; }

void manager_play_print(void)
{
    printf("drive boxes: %.1f|%.1f|%.1f|%.1f|%.1f|%.1f\n", g_seen.panel_w, g_seen.left_bottom, g_seen.about_bottom, g_seen.about_right, g_seen.letters_top,
           g_seen.letters_left);
    if (g_seen.name[0] != '\0') printf("edition shown: %s|%.1f|%.1f\n", g_seen.name, g_seen.name_end, g_seen.triangle);
}

float manager_menu_factor(void) { return menu_factor(); }

float manager_footer_top(void) { const Page p = page_of(); return p.from_bottom(RULE_Y); }

const char *manager_profile_about(const Manager *m) { return port_profile_line1(static_cast<Profile>(m->choice.mode)); }

void manager_status_values(const Manager *m, const char *value[MANAGER_STATUS_VALUES])
{
    static const char *const PROFILES[PLAY_MODES] = { "Stock '96", "Restored '96", "Restomod '26" };   // the names the game gives them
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
    const Layout l = layout_of(m, p);
    g_columns = l.columns;
    // each column has its box: the profiles, and what the one chosen is (under them when the window is narrow)
    p.d->AddRectFilled(ImVec2(p.x(PANEL_X), p.y(PANEL_Y)), ImVec2(p.x(l.columns == 2 ? PANEL_X + l.panel_w : p.right), p.y(l.left_bottom)), PANEL);
    p.d->AddRectFilled(ImVec2(p.x(l.box_x), p.y(l.box_y)), ImVec2(p.x(l.box_right), p.y(l.bottom)), PANEL);
    g_seen.panel_w = l.panel_w, g_seen.left_bottom = l.left_bottom, g_seen.about_bottom = l.bottom, g_seen.about_right = l.box_right;
    g_seen.letters_top = l.letters_top, g_seen.letters_left = l.letters_left, g_seen.name[0] = '\0';
    profile_radios(m, p, l);
    profile_about(m, p, l);
    edition_selector(m, p, l);
    page_note(m, p, l);
    play_word(m, p);
}

void manager_status_block(Manager *m)
{
    static const char *const LABELS[MANAGER_STATUS_VALUES] = { "CD DATA", "GAME VERSION", "PROFILE", "EDITION" };
    const Page p = page_of();
    const float rule = p.from_bottom(RULE_Y);
    p.d->AddRectFilled(ImVec2(p.at.x, rule + 2 * p.s), ImVec2(p.at.x + p.size.x, p.at.y + p.size.y), FOOTER);   // the status has a box of its own: the menu's edge ends above it
    p.d->AddRectFilled(ImVec2(p.at.x, rule), ImVec2(p.at.x + p.size.x, rule + 2 * p.s), SHADOW);
    put_on_baseline(p, p.at.x + LEFT * p.s, p.from_bottom(ROWS[0]), "INSTALL STATUS", 22, CREAM);
    const char *value[MANAGER_STATUS_VALUES];
    manager_status_values(m, value);
    for (int i = 0; i < MANAGER_STATUS_VALUES; ++i) {
        if (i == 3 && m->edition_count == 0) continue;   // no edition to speak of
        const bool off = i == 3 && m->choice.mode != PLAY_RESTOMOD;
        char shown[64];
        upper(shown, sizeof shown, value[i]);
        const float base = p.from_bottom(ROWS[i]);
        put_on_baseline(p, p.at.x + LABEL_X * p.s, base, LABELS[i], 22, off ? SHADED : CREAM);
        put_on_baseline(p, p.at.x + VALUE_X * p.s, base, shown, 22, off ? SHADED : YELLOW);
    }
    link(p, "report_link", "REPORT AN ISSUE", p.from_bottom(ROWS[1]), &m->report_asked);
    link(p, "feedback_link", "JOIN THE DISCUSSION", p.from_bottom(ROWS[2]), &m->feedback_asked);
    link(p, "star_link", "STAR ON GITHUB", p.from_bottom(ROWS[3]), &m->star_asked);
    star(p, p.from_right(936) - width_of(p, "STAR ON GITHUB", 22) - EDGE * p.s * 0.75f, p.from_bottom(ROWS[3]) - 6 * p.s);
}

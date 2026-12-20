// SPDX-License-Identifier: GPL-3.0-or-later
#include "highlight_sound.h"
#include "manager_setup_page.h"

#include "game/sys/dialog_text.h"
#include "imgui.h"
#include "manager_draw.h"
#include "manager_fonts.h"
#include "manager_play_page.h"
#include "manager_words.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <stdio.h>

void manager_copy_why(const SetupCopy *c, char *out, size_t cap)
{
    const CdInstallSnapshot *const s = &c->snap;
    out[0] = '\0';
    if (c->state == SETUP_COPY_FAILED) snprintf(out, cap, "%s", s->error);
    if (c->state != SETUP_COPY_REFUSED) return;
    if (s->state == CD_INSTALL_UNREADABLE) snprintf(out, cap, "That image cannot be read.");
    else if (s->check.first_different) snprintf(out, cap, "NFS_WIN.EXE is not the PC Special Edition's.");
    else if (!s->check.found) snprintf(out, cap, "The game's files are not there.");
    else snprintf(out, cap, "%d files are missing and %d are different.", s->check.missing, s->check.different);
}

const char *manager_menu_state(const Manager *m)
{
    if (m->menu == APPIMAGE_MENU_PRESENT) return "added";
    if (m->menu == APPIMAGE_MENU_OFF) return "removed";
    return m->menu == APPIMAGE_MENU_FAILED ? "not added" : nullptr;
}

namespace {

// the panel (x from PANEL_X to the page's right), its three rows, and what the words and buttons leave at its right
const float PANEL_TOP = 168.0f, PANEL_BOTTOM = 450.0f;
const float TEXT_X = 260.0f, END_GAP = 24.0f;
const float ROW_TOP[4] = { 180.0f, 273.0f, 342.0f, 411.0f };   // PLAYER DATA, GAME, USAGE DATA, MENU ENTRIES: each row as high as its lines (78, 52, 52, 52) and 9 above and below the separator between them
const float PANEL_BOTTOM_MENU = 468.0f;   // the panel is this long when the MENU ENTRIES row is there (an AppImage)
const ImU32 LINE = IM_COL32(0x80, 0x30, 0x28, 255);
const float LABEL_PT = 26.0f, BUTTON_PT = 26.0f, SMALL_PT = 14.0f, NOTE_PT = SMALL_PT + 2.0f;   // NOTE_PT: the secondary description lines, all in DIM

void says(const Page &p, float x, float y, const char *text, ImU32 colour, float pt, float width)
{
    const float shadow = shadow_of(pt) * p.s;
    p.d->AddText(ImGui::GetFont(), pt * p.s, ImVec2(p.x(x) + shadow, p.y(y) + shadow), SHADOW, text, nullptr, width * p.s);
    p.d->AddText(ImGui::GetFont(), pt * p.s, ImVec2(p.x(x), p.y(y)), colour, text, nullptr, width * p.s);
}

// the state line: white and heavier than the lines around it (the face has no bold, so it is drawn twice, a hair apart)
void says_state(const Page &p, float x, float y, const char *text, float pt, float width)
{
    says(p, x, y, text, STATE, pt, width);
    p.d->AddText(ImGui::GetFont(), pt * p.s, ImVec2(p.x(x) + 0.8f * p.s, p.y(y)), STATE, text, nullptr, width * p.s);
}

const float BUTTON_GAP = 140.0f;   // from a row's CHANGE to its OPEN
float end_of(const Page &p) { return p.right - END_GAP; }      // the buttons' right edge
// `text` ending at the buttons' right edge: the reason under the shaded button it explains
void says_right(const Page &p, float y, const char *text, ImU32 colour, float pt)
{
    const float width = ImGui::GetFont()->CalcTextSizeA(pt * p.s, 1e6f, 0.0f, text).x / p.s;
    says(p, end_of(p) - width, y, text, colour, pt, width + 8.0f);
}
// --user or TNFS_PREF_DIR named the player data's folder, so it is not moved from here: said in two short lines at the right, where the button is or would be
void portable_reason(const Page &p, float y)
{
    says_right(p, y, "Portable mode:", DIM, NOTE_PT);
    says_right(p, y + 18.0f, "your data stays in this folder.", DIM, NOTE_PT);
}
// RecompLauncher keeps the folder: the same place and the same shaded CHANGE, with its own words
void launcher_reason(const Page &p, float y)
{
    says_right(p, y, "RecompLauncher keeps", DIM, NOTE_PT);
    says_right(p, y + 18.0f, "your files here.", DIM, NOTE_PT);
}

float says_width(const Page &p) { return end_of(p) - TEXT_X - 132.0f; }   // the rows' words, clear of the buttons

// a path on one line: what does not fit is cut at the start, so the folder's own name is read
void says_path(const Page &p, float y, const char *before, const char *path, const char *after, ImU32 colour = CREAM)
{
    char line[1500];   // a path, or a failed copy's reason with a path in it
    for (const char *from = path;;) {
        SDL_snprintf(line, sizeof line, "%s%s%s%s", before, from == path ? "" : "...", from, after);
        if (ImGui::GetFont()->CalcTextSizeA(TEXT_PT * p.s, FLT_MAX, 0.0f, line).x <= says_width(p) * p.s || *from == '\0') break;
        SDL_StepUTF8(&from, nullptr);
    }
    says(p, TEXT_X, y, line, colour, TEXT_PT, 0.0f);
}

// a yellow word ending at `right`; lit on the menu's shade while it is picked
bool word(const Page &p, const char *probe, const char *text, float right, float top, bool enabled = true, bool preferred = false)
{
    const float x = p.x(right) - width_of(p, text, BUTTON_PT);
    bool lit = false;
    ImGui::BeginDisabled(!enabled);
    const bool pressed = spot(probe, ImVec2(x - 6 * p.s, p.y(top - 4)), ImVec2(p.x(right) + 6 * p.s, p.y(top + 30)), &lit, NAV_RIGHT, preferred);
    ImGui::EndDisabled();
    lit = lit && enabled;
    if (lit) highlight_sound_lit(probe);
    put(p, x, p.y(top), text, BUTTON_PT, lit ? LIT : enabled ? CREAM : SHADED);   // only the letters light
    return pressed;
}

// CHOOSE… asks which of the two the CD is (one dialog cannot take both), in a window of the Manager's own
void cd_kinds(Manager *m, const Page &p)
{
    const float wide = 420.0f, tall = 224.0f, mid = (PANEL_X + p.right) * 0.5f, top = 200.0f;
    ImGui::SetNextWindowPos(ImVec2(p.x(mid - wide * 0.5f), p.y(top)), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(wide * p.s, tall * p.s));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(0x30, 0, 0, 250));
    ImGui::PushStyleColor(ImGuiCol_Border, YELLOW);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 150));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f * p.s);
    const bool open = ImGui::BeginPopupModal("cd_kind", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    if (!open) return;
    Page q = p;
    q.d = ImGui::GetWindowDrawList();
    const auto centred = [&](const char *probe, const char *text, float y) {
        return word(q, probe, text, mid + width_of(q, text, BUTTON_PT) * 0.5f / q.s, y);
    };
    put(q, q.x(mid) - width_of(q, "WHERE IS YOUR CD?", LABEL_PT) * 0.5f, q.y(top + 20), "WHERE IS YOUR CD?", LABEL_PT, CREAM);
    if (ImGui::IsWindowAppearing()) focus_on("setup_choose_folder");
    int asked = 0;
    if (centred("setup_choose_folder", "A FOLDER...", top + 78)) asked = 1;
    if (centred("setup_choose_iso", "AN .ISO IMAGE...", top + 120)) asked = 2;
    const bool cancel = centred("setup_choose_cancel", "CANCEL", top + 176);
    if (asked != 0) m->pick_cd_asked = asked;
    if (asked != 0 || cancel || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// the data folder's drive, asked once: not for each frame
void read_free_space(Manager *m)
{
    std::error_code error;
    const std::filesystem::space_info info = std::filesystem::space(std::filesystem::u8path(m->player_folder), error);
    m->free_space[0] = '\0';
    if (error) return;
    const double mb = static_cast<double>(info.available) / (1024.0 * 1024.0);
    if (mb >= 1024.0) SDL_snprintf(m->free_space, sizeof m->free_space, "%.1f GB free", mb / 1024.0);
    else SDL_snprintf(m->free_space, sizeof m->free_space, "%.0f MB free", mb);
}

// BACK at the panel's left, NEXT at its right; both shaded when they lead nowhere
void assistant_buttons(Manager *m, const Page &p, bool back, bool next, const char *next_word)
{
    const float top = PANEL_BOTTOM - 40.0f;
    if (word(p, "assist_back", "BACK", TEXT_X + width_of(p, "BACK", BUTTON_PT) / p.s, top, back)) {
        m->assist_step--;
        focus_on(m->assist_step == 0 ? "assist_next" : "setup_choose");   // the CD chosen stays chosen
    }
    if (!word(p, "assist_next", next_word, end_of(p), top, next, true)) return;
    if (m->assist_step == 2 || (m->assist_step == 1 && (m->data_base[0] == '\0' || m->launcher))) {   // --user named the player folder: nothing to choose, the copy follows the CD
        m->assist_install = 1;
        return;
    }
    m->assist_step++;
    m->free_stale = 1;
    focus_on(m->assist_step == 1 ? "setup_choose" : "assist_next");
}

// why the CD was not taken or copied, under the step it came back to
void assistant_why(Manager *m, const Page &p, float y)
{
    char why[1500];
    manager_copy_why(&m->copy, why, sizeof why);
    if (m->copy.state == SETUP_COPY_FAILED) {   // the reason carries a path: one line, cut at its start, so the cause at the end stays
        says_path(p, y, "Not copied: ", why, "", YELLOW);
        ImGui::SetCursorScreenPos(ImVec2(p.x(TEXT_X), p.y(y)));
        ImGui::Dummy(ImVec2(says_width(p) * p.s, TEXT_PT * p.s));
        ui_probe("setup_why");
    } else if (why[0] != '\0') says(p, TEXT_X, y, why, YELLOW, TEXT_PT, says_width(p));
}

// a first start, or the copy gone: the CD, then where the data goes; nothing is copied before INSTALL
void assistant(Manager *m, const Page &p)
{
    const float top = ROW_TOP[0];
    const bool chosen = m->cd_source[0] != '\0';
    if (m->assist_step == 0) {
        put(p, p.x(TEXT_X), p.y(top), "WELCOME", LABEL_PT, CREAM);
        static const char *const INTRO =
            "Spirited Drive is The Need for Speed (1996) on a new open-source engine.\n"
            "It brings no game data, so you start with your own CD. This assistant takes you through the install and gets the game ready. When it is done, the disc can go back to its shelf for good.\n\n";
        static const char *const TWO_STEPS =
            "It works in two steps:\n"
            "1. Your CD: the folder or the .iso.\n"
            "2. Your data: where the copy, your saves and your mods go.\n"
            "Then it copies your CD and you can drive.";
        static const char *const ONE_STEP =   // --user named the player folder: no step for it
            "It has one step: your CD, the folder or the .iso.\n"
            "Then it copies your CD into your player folder and you can drive.";
        char welcome[1200];
        SDL_snprintf(welcome, sizeof welcome, "%s%s", INTRO, m->data_base[0] == '\0' || m->launcher ? ONE_STEP : TWO_STEPS);
        says(p, TEXT_X, top + 40, welcome, CREAM, TEXT_PT - 2.0f, says_width(p) + 100);
        assistant_buttons(m, p, false, true, "NEXT");
        if (m->message[0] != '\0') says(p, TEXT_X, PANEL_BOTTOM + 4, m->message, YELLOW, SMALL_PT, end_of(p) - TEXT_X);
        says(p, TEXT_X, PANEL_BOTTOM - 76,   // always, under the text and over the buttons: the counts of this first start are sent from here on
             "The Manager sends anonymous counts (version and system only).\n"
             "To turn this off: Customize Spirited Drive, Miscellaneous, Updates and statistics.", DIM, SMALL_PT, end_of(p) - TEXT_X);
        return;
    }
    if (m->assist_step == 1) {
        put(p, p.x(TEXT_X), p.y(top), MANAGER_TITLE_STEP_CD, LABEL_PT, CREAM);
        says(p, TEXT_X, top + 40, "The CD of the original The Need for Speed (1996), the PC Special Edition, as a folder with its files or an .iso. We copy it; the disc is not changed.", CREAM, TEXT_PT, says_width(p) + 100);
        if (chosen) says_path(p, top + 90, "", m->cd_source, "");
        else says(p, TEXT_X, top + 90, "Choose your CD folder or .iso", DIM, TEXT_PT, says_width(p));   // empty: CHOOSE (nothing to change yet); filled: CHANGE
        if (word(p, "setup_choose", chosen ? "CHANGE" : "CHOOSE", end_of(p), top + 90, m->installing == 0)) ImGui::OpenPopup("cd_kind");
        cd_kinds(m, p);
        assistant_why(m, p, top + 130);
        if (m->copy.state == SETUP_COPY_REFUSED && m->copy.snap.state == CD_INSTALL_UNEXPECTED && data_can_use_anyway(&m->copy.snap.check))
            if (word(p, "setup_use_anyway", "USE ANYWAY", end_of(p), top + 160, m->installing == 0)) m->use_anyway_asked = 1;
        assistant_buttons(m, p, true, chosen && m->installing == 0, m->data_base[0] == '\0' || m->launcher ? "INSTALL" : "NEXT");
        if (m->message[0] != '\0') says(p, TEXT_X, PANEL_BOTTOM + 4, m->message, YELLOW, SMALL_PT, end_of(p) - TEXT_X);
        return;
    }
    if (m->free_stale) read_free_space(m), m->free_stale = 0;
    put(p, p.x(TEXT_X), p.y(top), MANAGER_TITLE_STEP_DATA, LABEL_PT, CREAM);
    says(p, TEXT_X, top + 40, "The copy of your CD, your saves and your mods go here.", CREAM, TEXT_PT, says_width(p) + 100);
    says_path(p, top + 80, "", m->player_folder, "");
    says(p, TEXT_X, top + 104, m->free_space, DIM, NOTE_PT, says_width(p));
    if (word(p, "assist_change", "CHANGE", end_of(p), top + 77, m->data_base[0] != '\0' && !m->launcher && m->installing == 0)) m->data_pick_asked = 1;
    if (m->launcher) launcher_reason(p, top + 104);
    else if (m->data_base[0] == '\0') portable_reason(p, top + 104);   // a portable folder is shown, CHANGE shaded, and why
    if (m->message[0] != '\0') says(p, TEXT_X, PANEL_BOTTOM + 4, m->message, YELLOW, SMALL_PT, end_of(p) - TEXT_X);
    assistant_why(m, p, top + 150);
    assistant_buttons(m, p, true, chosen && m->installing == 0, "INSTALL");
}

void program_row(Manager *m, const Page &p)
{
    const float top = ROW_TOP[1];
    put(p, p.x(TEXT_X), p.y(top), "GAME", LABEL_PT, CREAM);
    SDL_PathInfo info;
    if (m->game[0] != '\0' && SDL_GetPathInfo(m->game, &info) && info.type == SDL_PATHTYPE_FILE) says_path(p, top + 32, "", m->data.folder[SETUP_FOLDER_GAME], "");
    else says(p, TEXT_X, top + 32, manager_game_state(m), YELLOW, TEXT_PT, says_width(p));
    if (word(p, "setup_open_game", "OPEN", end_of(p) - BUTTON_GAP, top, m->data.folder[SETUP_FOLDER_GAME][0] != '\0')) m->folder_wanted = SETUP_FOLDER_GAME + 1;
    if (word(p, "setup_choose_game", "CHANGE", end_of(p), top, m->running == 0)) m->game_asked = 1;
}

// an AppImage's applications-menu entries: a row of their own, apart from the game's program above, and REMOVE says what it takes away
void menu_row(Manager *m, const Page &p)
{
    const char *const entries = manager_menu_state(m);
    if (entries == nullptr) return;
    const float top = ROW_TOP[3];
    char line[64];
    SDL_snprintf(line, sizeof line, "MENU ENTRIES: %s", entries);
    put(p, p.x(TEXT_X), p.y(top), line, LABEL_PT, CREAM);
    if (m->message[0] != '\0') says(p, TEXT_X, top + 34, m->message, YELLOW, SMALL_PT, says_width(p) + 100);   // what went wrong, in the line's place
    else says(p, TEXT_X, top + 34, m->menu == APPIMAGE_MENU_PRESENT ? "Only the shortcuts in your applications menu. The game and your files stay."
                                                                    : "Shortcuts to the game in your applications menu.", DIM, NOTE_PT, says_width(p) + 100);
    if (word(p, "setup_menu", m->menu == APPIMAGE_MENU_PRESENT ? "REMOVE" : "ADD", end_of(p), top)) m->menu_asked = 1;
}

// USAGE DATA: whether the anonymous counts are shared, and the one button that changes the answer (the game's own switch, Customize Spirited Drive, says the same)
void usage_row(Manager *m, const Page &p)
{
    const float top = ROW_TOP[2];
    const bool on = m->usage_on == 1;
    char line[64];
    SDL_snprintf(line, sizeof line, "USAGE DATA: %s", on ? "ON" : "OFF");
    put(p, p.x(TEXT_X), p.y(top), line, LABEL_PT, CREAM);
    says(p, TEXT_X, top + 34, on ? "Anonymous counts are shared: version and system only." : "Nothing is shared.", DIM, NOTE_PT, says_width(p) + 100);
    if (word(p, "setup_usage", on ? "TURN OFF" : "TURN ON", end_of(p), top, on || m->usage_can_turn_on)) m->usage_asked = 1;   // shaded when the update check, the one control above it, is off
}

void player_row(Manager *m, const Page &p)
{
    const float top = ROW_TOP[0];
    put(p, p.x(TEXT_X), p.y(top), "PLAYER DATA", LABEL_PT, CREAM);
    const bool known = m->player_folder[0] != '\0';
    if (known) says_path(p, top + 32, "", m->player_folder, "");
    else says(p, TEXT_X, top + 32, "Not found.", YELLOW, TEXT_PT, says_width(p));
    // the CD copy is no row of its own: it sits in this folder, so one size says all of it
    if (known && m->data.total[0] != '\0') {
        char all[96];
        SDL_snprintf(all, sizeof all, "%s in all: your CD copy, saves and mods.", m->data.total);
        says(p, TEXT_X, top + 56, all, DIM, NOTE_PT, says_width(p) - 130.0f);   // clear of the reason at the right
    }
    if (known && m->launcher) launcher_reason(p, top + 38);   // why CHANGE is shaded, under it
    else if (known && m->data_base[0] == '\0') portable_reason(p, top + 38);
    if (word(p, "setup_change_user", "CHANGE", end_of(p), top, known && !m->launcher && m->data_base[0] != '\0' && m->installing == 0 && m->running == 0)) m->data_pick_asked = 1;
    if (word(p, "setup_open_user", "OPEN", end_of(p) - BUTTON_GAP, top, known)) m->folder_asked = 1;
}

// after a folder is picked there: what would be done, before it is
void relocate_question(Manager *m, const Page &p)
{
    const bool use = m->relocate == RELOCATE_ASK_USE;
    put(p, p.x(TEXT_X), p.y(ROW_TOP[0]), use ? MANAGER_TITLE_USE : MANAGER_TITLE_MOVE, LABEL_PT, CREAM);
    says(p, TEXT_X, ROW_TOP[0] + 40, use ? "That folder already holds game data:" : "Move your data to:", CREAM, TEXT_PT, end_of(p) - TEXT_X);
    says_path(p, ROW_TOP[0] + 70, "", m->relocate_target, "");
    if (use) {
        says_state(p, TEXT_X, ROW_TOP[0] + 110, MANAGER_USE_ASK, TEXT_PT, end_of(p) - TEXT_X);   // where it was, first on its line, now in the state colour
        says(p, TEXT_X, ROW_TOP[0] + 140, "Nothing is copied or deleted.", CREAM, TEXT_PT, end_of(p) - TEXT_X);
    } else {
        says(p, TEXT_X, ROW_TOP[0] + 110, "Your CD copy, saves and mods go there.\nThe old files are deleted once the copy is checked.", CREAM, TEXT_PT, end_of(p) - TEXT_X);
    }
    if (m->relocate_fresh) focus_on("move_no"), m->relocate_fresh = 0;
    if (word(p, "move_no", "CANCEL", end_of(p), PANEL_BOTTOM - 32)) m->relocate_answer = 2;
    if (word(p, "move_yes", use ? "USE IT" : "MOVE", end_of(p) - 140, PANEL_BOTTOM - 32)) m->relocate_answer = 1;
}

// the first opening after Easy Setup, which has no assistant: its welcome, with the line about the anonymous counts the assistant's carries
void first_welcome(Manager *m, const Page &p)
{
    const float top = ROW_TOP[0];
    put(p, p.x(TEXT_X), p.y(top), "WELCOME", LABEL_PT, CREAM);
    static const char *const INTRO = "Spirited Drive is The Need for Speed (1996) on a new open-source engine.";
    static const char *const AFTER = "The disc can go back to its shelf for good.\n\nThis is Spirited Drive Manager. " MANAGER_WELCOME_NEXT;
    static const char *const MANAGED =
        "\n\nFrom now on, Play opens the game. To open the Manager instead, change \"Open at start\" in your launcher's settings for this game.";
    const float pt = TEXT_PT - 2.0f, width = says_width(p) + 100;
    float y = top + 40;
    says(p, TEXT_X, y, INTRO, CREAM, pt, width);
    y += ImGui::GetFont()->CalcTextSizeA(pt * p.s, 1e6f, width * p.s, INTRO).y / p.s + 8.0f;
    says_state(p, TEXT_X, y, MANAGER_WELCOME_STATE, pt, width);   // apart, in the state colour: the player's question here is whether the CD is wanted again
    ImGui::SetCursorScreenPos(ImVec2(p.x(TEXT_X), p.y(y)));
    ImGui::Dummy(ImVec2(width * p.s, pt * p.s));
    ui_probe("welcome_state");
    y += pt + 8.0f;
    char text[600];
    SDL_snprintf(text, sizeof text, "%s%s", AFTER, m->managed ? MANAGED : "");
    says(p, TEXT_X, y, text, CREAM, pt, width);
    says(p, TEXT_X, PANEL_BOTTOM - 60,   // the counts of this first start are sent from here on
         "The Manager sends anonymous counts (version and system only).\n"
         "To turn this off: Customize Spirited Drive, Miscellaneous, Updates and statistics.", DIM, SMALL_PT, end_of(p) - TEXT_X);
    if (word(p, "welcome_next", "NEXT", end_of(p), PANEL_BOTTOM - 40.0f, true, true)) m->first_welcome = 0;
}

// once the CD is copied: the one question of a first start, instead of the rows
void usage_question(Manager *m, const Page &p)
{
    put(p, p.x(TEXT_X), p.y(ROW_TOP[0]), MANAGER_TITLE_USAGE, LABEL_PT, CREAM);
    says_state(p, TEXT_X, ROW_TOP[0] + 40.0f, MANAGER_USAGE_ASK, TEXT_PT, end_of(p) - TEXT_X);   // the first line: what the player answers
    says(p, TEXT_X, ROW_TOP[0] + 80.0f, manager_usage_detail(), CREAM, TEXT_PT, end_of(p) - TEXT_X);
    char yes[16], no[16];   // Yes and No of the same weight
    upper(yes, sizeof yes, FIRST_RUN_BUTTON_YES);
    upper(no, sizeof no, FIRST_RUN_BUTTON_NO);
    if (word(p, "setup_usage_no", no, end_of(p), PANEL_BOTTOM - 32)) m->usage_answer = 2;
    if (word(p, "setup_usage_yes", yes, end_of(p) - 100, PANEL_BOTTOM - 32)) m->usage_answer = 1;
}

// the folder location.cfg names is not there: said with its path, in place of the first start's steps, which would look like nothing was ever installed
void data_missing(Manager *m, const Page &p)
{
    const float top = ROW_TOP[0];
    put(p, p.x(TEXT_X), p.y(top), "PLAYER DATA", LABEL_PT, CREAM);
    says_path(p, top + 40, "Not found: ", m->data_missing, "", YELLOW);
    says(p, TEXT_X, top + 80, "Is its drive connected? Nothing was changed. Connect it and start the Manager again.", CREAM, TEXT_PT, end_of(p) - TEXT_X);
}

}

// where the CD's data, the game's program and the player's files are
void manager_setup_page(Manager *m)
{
    const Page p = page_of();
    const bool menu_row_shown = m->setup.installed && manager_menu_state(m) != nullptr && m->copy.state != SETUP_COPY_ASK_USAGE && m->data_missing[0] == '\0'
                                && m->relocate != RELOCATE_ASK_MOVE && m->relocate != RELOCATE_ASK_USE;
    p.d->AddRectFilled(ImVec2(p.x(PANEL_X), p.y(PANEL_TOP)), ImVec2(p.x(p.right), p.y(menu_row_shown ? PANEL_BOTTOM_MENU : PANEL_BOTTOM)), PANEL);
    if (m->first_welcome) {
        first_welcome(m, p);
    } else if (m->copy.state == SETUP_COPY_ASK_USAGE) {
        usage_question(m, p);
    } else if (m->data_missing[0] != '\0') {
        data_missing(m, p);
    } else if (!m->setup.installed) {
        assistant(m, p);
    } else if (m->relocate == RELOCATE_ASK_MOVE || m->relocate == RELOCATE_ASK_USE) {
        relocate_question(m, p);
    } else {
        for (int i = 1; i < (menu_row_shown ? 4 : 3); ++i)
        {   // a whole pixel thick on a whole pixel row, whatever the window: it never rounds away
            const float y = SDL_roundf(p.y(ROW_TOP[i] - 9));
            p.d->AddRectFilled(ImVec2(p.x(TEXT_X), y), ImVec2(p.x(end_of(p)), y + SDL_max(1.0f, SDL_roundf(p.s))), LINE);
        }
        player_row(m, p);
        program_row(m, p);
        usage_row(m, p);
        menu_row(m, p);
        if (m->message[0] != '\0' && !menu_row_shown) says(p, TEXT_X, 428, m->message, YELLOW, TEXT_PT, end_of(p) - TEXT_X);   // what went wrong
    }
    manager_status_block(m);
}

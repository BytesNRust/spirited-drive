// SPDX-License-Identifier: GPL-3.0-or-later
#include "highlight_sound.h"
#include "manager_setup_page.h"

#include "game/sys/dialog_text.h"
#include "imgui.h"
#include "manager_draw.h"
#include "manager_fonts.h"
#include "manager_play_page.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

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

// the panel (x from PANEL_X), its three rows and the right edge their words and buttons end at
const float PANEL_RIGHT = 936.0f, PANEL_TOP = 168.0f, PANEL_BOTTOM = 450.0f;
const float TEXT_X = 260.0f, END_X = 912.0f, SAYS_W = 520.0f;
const float ROW_TOP[3] = { 190.0f, 280.0f, 370.0f };
const ImU32 LINE = IM_COL32(0x80, 0x30, 0x28, 255);
const float LABEL_PT = 18.0f, BUTTON_PT = 18.0f, SMALL_PT = 13.0f;

void says(const Page &p, float x, float y, const char *text, ImU32 colour, float pt, float width)
{
    p.d->AddText(ImGui::GetFont(), pt * p.s, ImVec2(p.x(x), p.y(y)), colour, text, nullptr, width * p.s);
}

// a path on one line: what does not fit is cut at the start, so the folder's own name is read
void says_path(const Page &p, float y, const char *before, const char *path, const char *after, ImU32 colour = CREAM)
{
    char line[1500];   // a path, or a failed copy's reason with a path in it
    for (const char *from = path;;) {
        SDL_snprintf(line, sizeof line, "%s%s%s%s", before, from == path ? "" : "...", from, after);
        if (ImGui::GetFont()->CalcTextSizeA(UI_FONT_BODY * p.s, FLT_MAX, 0.0f, line).x <= SAYS_W * p.s || *from == '\0') break;
        SDL_StepUTF8(&from, nullptr);
    }
    says(p, TEXT_X, y, line, colour, UI_FONT_BODY, 0.0f);
}

// a yellow word ending at `right`; lit on the menu's shade while it is picked
bool word(const Page &p, const char *probe, const char *text, float right, float top, bool enabled = true)
{
    const float x = p.x(right) - width_of(p, text, BUTTON_PT);
    bool lit = false;
    ImGui::BeginDisabled(!enabled);
    const bool pressed = spot(probe, ImVec2(x - 6 * p.s, p.y(top - 4)), ImVec2(p.x(right) + 6 * p.s, p.y(top + 22)), &lit, NAV_RIGHT);
    ImGui::EndDisabled();
    lit = lit && enabled;
    if (lit) highlight_sound_lit(probe);
    if (lit) p.d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), SHADE);
    put(p, x, p.y(top), text, BUTTON_PT, lit ? LIT : enabled ? YELLOW : SHADED);
    return pressed;
}

// CHOOSE… asks which of the two the CD is: one dialog cannot take both
void cd_kinds(Manager *m, const Page &p)
{
    ImGui::SetNextWindowPos(ImVec2(p.x(END_X), p.y(ROW_TOP[0] + 40)), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    if (!ImGui::BeginPopup("cd_kind")) return;
    if (ImGui::Selectable("A folder...")) m->pick_cd_asked = 1;
    if (ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)) highlight_sound_lit("A folder...");
    ui_probe("setup_choose_folder");
    if (ImGui::Selectable("An .iso image...")) m->pick_cd_asked = 2;
    if (ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)) highlight_sound_lit("An .iso image...");
    ui_probe("setup_choose_iso");
    ImGui::EndPopup();
}

void cd_row(Manager *m, const Page &p)
{
    const float top = ROW_TOP[0];
    put(p, p.x(TEXT_X), p.y(top), "CD DATA", LABEL_PT, CREAM);
    if (m->setup.installed) {
        const bool given = m->data_given;
        char size[64] = "";
        if (given) SDL_strlcpy(size, "  (not copied by us)", sizeof size);
        else if (m->data.size[SETUP_FOLDER_DATA][0] != '\0') SDL_snprintf(size, sizeof size, "  (%s)", m->data.size[SETUP_FOLDER_DATA]);
        says_path(p, top + 30, "Installed: ", m->data.folder[SETUP_FOLDER_DATA], size);
        if (word(p, "setup_open_data", "OPEN", END_X, top + 16)) m->folder_wanted = SETUP_FOLDER_DATA + 1;
        return;
    }
    says(p, TEXT_X, top + 30, "Your original CD, as a folder or an .iso. We copy it; the disc is not changed.", CREAM, UI_FONT_BODY, SAYS_W + 60);
    char why[1500];
    manager_copy_why(&m->copy, why, sizeof why);
    if (m->copy.state == SETUP_COPY_FAILED) {   // the reason carries a path: one line, cut at its start, so the cause at the end stays
        says_path(p, top + 50, "Not copied: ", why, "", YELLOW);
        ImGui::SetCursorScreenPos(ImVec2(p.x(TEXT_X), p.y(top + 50)));
        ImGui::Dummy(ImVec2(SAYS_W * p.s, UI_FONT_BODY * p.s));
        ui_probe("setup_why");
    } else if (why[0] != '\0') says(p, TEXT_X, top + 50, why, YELLOW, UI_FONT_BODY, SAYS_W);
    if (word(p, "setup_choose", "CHOOSE...", END_X, top + 12, m->installing == 0)) ImGui::OpenPopup("cd_kind");
    cd_kinds(m, p);
    if (m->copy.state == SETUP_COPY_REFUSED && m->copy.snap.state == CD_INSTALL_UNEXPECTED && data_can_use_anyway(&m->copy.snap.check))
        if (word(p, "setup_use_anyway", "USE ANYWAY", END_X, top + 46, m->installing == 0)) m->use_anyway_asked = 1;
}

void program_row(Manager *m, const Page &p)
{
    const float top = ROW_TOP[1];
    put(p, p.x(TEXT_X), p.y(top), "GAME PROGRAM", LABEL_PT, CREAM);
    SDL_PathInfo info;
    if (m->game[0] != '\0' && SDL_GetPathInfo(m->game, &info) && info.type == SDL_PATHTYPE_FILE) says_path(p, top + 32, "Found: ", m->game, "");
    else says(p, TEXT_X, top + 32, manager_game_state(m), YELLOW, UI_FONT_BODY, SAYS_W);
    if (word(p, "setup_choose_game", "CHOOSE...", END_X, top + 16, m->running == 0)) m->game_asked = 1;
    const char *const entries = manager_menu_state(m);
    if (entries == nullptr) return;
    char line[64];
    SDL_snprintf(line, sizeof line, "Menu entries: %s", entries);
    says(p, TEXT_X, top + 52, line, CREAM, UI_FONT_BODY, SAYS_W);
    if (word(p, "setup_menu", m->menu == APPIMAGE_MENU_PRESENT ? "REMOVE" : "ADD", END_X, top + 48)) m->menu_asked = 1;
}

void player_row(Manager *m, const Page &p)
{
    const float top = ROW_TOP[2];
    put(p, p.x(TEXT_X), p.y(top), "PLAYER FOLDER", LABEL_PT, CREAM);
    char size[64] = "";
    if (m->setup.installed && m->data.size[SETUP_FOLDER_USER][0] != '\0') SDL_snprintf(size, sizeof size, "  (%s)", m->data.size[SETUP_FOLDER_USER]);
    const bool known = m->player_folder[0] != '\0';
    if (known) says_path(p, top + 32, "", m->player_folder, size);
    else says(p, TEXT_X, top + 32, "Not found.", YELLOW, UI_FONT_BODY, SAYS_W);
    if (word(p, "setup_open_user", "OPEN", END_X, top + 16, known)) m->folder_asked = 1;
}

// once the CD is copied: the one question of a first start, instead of the rows
void usage_question(Manager *m, const Page &p)
{
    says(p, TEXT_X, ROW_TOP[0], FIRST_RUN_USAGE_TEXT, CREAM, UI_FONT_BODY, END_X - TEXT_X);
    char yes[16], no[16];   // Yes and No of the same weight
    upper(yes, sizeof yes, FIRST_RUN_BUTTON_YES);
    upper(no, sizeof no, FIRST_RUN_BUTTON_NO);
    if (word(p, "setup_usage_no", no, END_X, PANEL_BOTTOM - 32)) m->usage_answer = 2;
    if (word(p, "setup_usage_yes", yes, END_X - 100, PANEL_BOTTOM - 32)) m->usage_answer = 1;
}

}

// where the CD's data, the game's program and the player's files are
void manager_setup_page(Manager *m)
{
    const Page p = page_of();
    p.d->AddRectFilled(ImVec2(p.x(PANEL_X), p.y(PANEL_TOP)), ImVec2(p.x(PANEL_RIGHT), p.y(PANEL_BOTTOM)), PANEL);
    if (m->copy.state == SETUP_COPY_ASK_USAGE) {
        usage_question(m, p);
    } else {
        for (int i = 1; i < 3; ++i)
            p.d->AddRectFilled(ImVec2(p.x(TEXT_X), p.y(ROW_TOP[i] - 18)), ImVec2(p.x(END_X), p.y(ROW_TOP[i] - 17)), LINE);
        cd_row(m, p);
        program_row(m, p);
        player_row(m, p);
        // what went wrong, or before there is a copy what is counted and how to turn it off
        if (m->message[0] != '\0') says(p, TEXT_X, 428, m->message, YELLOW, UI_FONT_BODY, END_X - TEXT_X);
        else if (!m->setup.installed)
            says(p, TEXT_X, 418,
                 "The Manager sends anonymous counts (version and system only).\n"
                 "To turn this off: Customize Spirited Drive, Miscellaneous, Updates and statistics.", DIM, SMALL_PT, END_X - TEXT_X);
    }
    manager_status_block(m);
}

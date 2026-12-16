// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_ui.h"

#include "catalogue_page.h"
#include "editions_page.h"
#include "help_marker.h"
#include "imgui.h"
#include "manager_fonts.h"
#include "play.h"
#include "text_elided.h"
#include "tnfs_version.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

namespace {

const char *const NAMES[PAGE_COUNT] = { "Play", "Editions", "Mods", "Catalogue", "Settings" };
const char *const PROBES[PAGE_COUNT] = { "page_play", "page_editions", "page_installed", "page_catalogue", "page_settings" };

// the art is 960 x 640 points: the window the program opens
const float ART_W = 960.0f, ART_H = 640.0f;
const int ART_TILES = 4;
const float HEADER_H = 90.0f;   // the header band at its top
const float PANEL_GAP = 16.0f, PANEL_SHADE = 0.72f;
// the text menu at the left, as in the 1996 installer: its width, its first row, the rows' height and step, the left margin
const float MENU_W = 216.0f, MENU_Y = 168.0f, MENU_ROW = 40.0f, MENU_STEP = 50.0f, LEFT = 16.0f;
const ImU32 CREAM = IM_COL32(0xE8, 0xD0, 0xB0, 255), BAR = IM_COL32(0xF8, 0xC8, 0x00, 255), ON_BAR = IM_COL32(0x50, 0, 0, 255);
const ImU32 LINE = IM_COL32(0x70, 0x30, 0x28, 255), SHADOW = IM_COL32(0, 0, 0, 255), TITLE_RED = IM_COL32(0xEE, 0, 0, 255);
const float UI_FONT_HEADING = 36.0f;

const char *const MODE_NAMES[PLAY_MODES] = { "Stock", "Restored", "Restomod" };
const char *const STANDARD = "Standard";
const float EDITION_CHARS = 20.0f;

void edition_row(Manager *m, const char *id, const char *name)
{
    char probe[sizeof("edition_original") + EDITION_ID_MAX];
    SDL_snprintf(probe, sizeof probe, "edition_%s", id[0] != '\0' ? id : "original");
    ImGui::PushID(probe);   // two editions may share a name
    if (ImGui::Selectable(name, SDL_strcmp(m->choice.edition, id) == 0)) SDL_strlcpy(m->choice.edition, id, sizeof m->choice.edition);
    ui_probe(probe);
    ImGui::PopID();
}

// the edition is Restomod's: greyed with the other modes
void edition_combo(Manager *m, float right)   // `right`: where the combo and its name must end
{
    const char *shown = STANDARD;
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) shown = m->editions[i].name;
    ImGui::BeginDisabled(m->choice.mode != PLAY_RESTOMOD);
    const float name_w = ImGui::CalcTextSize("Edition").x + ImGui::GetStyle().ItemInnerSpacing.x;
    ImGui::SetNextItemWidth(SDL_min(ImGui::CalcTextSize("0").x * EDITION_CHARS, right - ImGui::GetCursorPosX() - name_w));
    const bool open = ImGui::BeginCombo("Edition", shown);
    ui_probe("edition");
    if (open) {
        edition_row(m, "", STANDARD);
        for (int i = 0; i < m->edition_count; ++i) edition_row(m, m->editions[i].id, m->editions[i].name);
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (m->choice.mode != PLAY_RESTOMOD) why_disabled("Editions are Restomod's.");
}

void choose_game_button(Manager *m, const char *probe)
{
    ImGui::BeginDisabled(m->running != 0);
    if (ImGui::Button("Choose the game...")) m->game_asked = 1;
    ui_probe(probe);
    ImGui::EndDisabled();
}

void play_bar(Manager *m)
{
    static const char *const MODE_PROBES[PLAY_MODES] = { "mode_stock", "mode_restored", "mode_restomod" };
    const bool no_game = m->game[0] == '\0';
    // Play: the big button at the right of the bar, a margin from the window's edge; the rest of the bar is to its left
    const float margin = ImGui::GetTextLineHeight() * 1.5f;
    const float play_w = ImGui::CalcTextSize("0").x * 16.0f, play_h = ImGui::GetFrameHeight() * 2.0f;
    const float top = ImGui::GetCursorPosY(), left = ImGui::GetCursorPosX();
    const float play_x = ImGui::GetWindowContentRegionMax().x - play_w - margin;
    ImGui::SetCursorPos(ImVec2(play_x, top));
    const bool can_play = !(no_game || m->running || m->installing);
    ImGui::BeginDisabled(!can_play);
    ImGui::PushFont(manager_font_display(), UI_FONT_PLAY);
    if (ImGui::Button(m->running ? "RUNNING" : "PLAY", ImVec2(play_w, play_h))) m->play_asked = 1;
    ui_probe("play");
    ImGui::PopFont();
    ImGui::EndDisabled();
    // a pad needs no first move to reach Play: it has the focus when the Manager starts and whenever the Play page is opened; Start plays from anywhere
    static int settled = 0;
    if (m->page != PAGE_PLAY) settled = 0;
    else if (++settled == 1 && can_play) ImGui::SetKeyboardFocusHere(-1);
    if (can_play && ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false)) m->play_asked = 1;
    // the row is level with the button's middle: a D-pad left from Play goes to what is beside its centre, not above it
    ImGui::SetCursorPos(ImVec2(left, top + (play_h - ImGui::GetFrameHeight()) * 0.5f));
    for (int i = 0; i < PLAY_MODES; ++i) {
        if (ImGui::RadioButton(MODE_NAMES[i], m->choice.mode == i)) m->choice.mode = i;
        ui_probe(MODE_PROBES[i]);
        ImGui::SameLine();
    }
    edition_combo(m, play_x - ImGui::GetStyle().ItemSpacing.x);
    if (no_game) {
        ImGui::SameLine();
        why_disabled("The game was not found.");
        ImGui::SameLine();
        choose_game_button(m, "choose_game");
    }
    ImGui::TextDisabled("%s", play_mode_note(m->choice.mode));
    ImGui::PushTextWrapPos(play_x - ImGui::GetStyle().ItemSpacing.x);   // the notes stay left of the button
    if (m->choice.mode == PLAY_RESTOMOD && m->notice[0] != '\0') ImGui::TextWrapped("%s", m->notice);
    if (m->message[0] != '\0') ImGui::TextWrapped("%s", m->message);
    ImGui::PopTextWrapPos();
    if (ImGui::GetCursorPosY() < top + play_h) ImGui::SetCursorPosY(top + play_h);
    ImGui::Separator();
}

// the Play page's top: the Manager's icon, the game's name and its version
void play_header(const Manager *m)
{
    const float side = ImGui::GetTextLineHeight() * 3.0f;
    if (m->icon != nullptr) {
        ImGui::Image(reinterpret_cast<ImTextureID>(m->icon), ImVec2(side, side));
        ImGui::SameLine();
    }
    ImGui::BeginGroup();
    ImGui::PushFont(manager_font_display(), UI_FONT_TITLE);
    ImGui::TextUnformatted("Spirited Drive");
    ImGui::PopFont();
    ImGui::TextDisabled("Version %s", TNFS_VERSION);
    ImGui::EndGroup();
}

// the bottom of the Play page, set apart by a rule: where to say a bug, an idea or hello (no icon: it is plain text and a button)
void feedback_block(Manager *m)
{
    const float room = ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() - 3.0f * ImGui::GetTextLineHeightWithSpacing();
    if (room > 0.0f) ImGui::Dummy(ImVec2(0.0f, room));
    ImGui::Separator();
    ImGui::TextUnformatted("Found a bug? Got an idea? Or just want to say hi?");
    ImGui::TextUnformatted("We read everything, in the open, on GitHub Discussions.");
    if (ImGui::Button("Open Discussions in your browser")) m->feedback_asked = 1;
    ui_probe("feedback_link");
}

// the pages the menu has: Editions and Mods stay hidden until they ship, the Catalogue until it is published
bool page_shown(int page)
{
#ifndef TNFS_CONTENT_PAGES
    if (page == PAGE_EDITIONS || page == PAGE_INSTALLED) return false;
#endif
#ifndef TNFS_CATALOGUE_PAGE
    if (page == PAGE_CATALOGUE) return false;
#endif
    (void)page;
    return true;
}

// the pages' names down the left, the one shown on a yellow bar; `top` is the window's row the first one is on
void text_menu(Manager *m, float scale)
{
    ImDrawList *const d = ImGui::GetWindowDrawList();
    ImFont *const font = manager_font_display();
    const float size = UI_FONT_TITLE * scale;
    int row = 0;
    for (int i = 0; i < PAGE_COUNT; ++i) {
        if (!page_shown(i)) continue;
        char label[48], name[48];
        if (i == PAGE_INSTALLED && m->updates > 0) SDL_snprintf(label, sizeof label, "%s (%d)", NAMES[i], m->updates);
        else SDL_snprintf(label, sizeof label, "%s", NAMES[i]);
        for (char *c = label; *c != '\0'; ++c) *c = static_cast<char>(SDL_toupper(*c));
        SDL_snprintf(name, sizeof name, "###%s", NAMES[i]);
        const ImVec2 at(ImGui::GetMainViewport()->WorkPos.x, ImGui::GetMainViewport()->WorkPos.y + (MENU_Y + MENU_STEP * row++) * scale);
        const bool on = m->page == i;
        ImGui::SetCursorScreenPos(at);
        ImGui::PushStyleColor(ImGuiCol_Header, BAR);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, BAR);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, on ? BAR : IM_COL32(0xF8, 0xC8, 0x00, 60));
        if (ImGui::Selectable(name, on, 0, ImVec2(MENU_W * scale, MENU_ROW * scale))) m->page = static_cast<ManagerPage>(i);
        ui_probe(PROBES[i]);
        ImGui::PopStyleColor(3);
        const ImVec2 text(at.x + LEFT * scale, at.y + (MENU_ROW * scale - size) * 0.5f);
        if (!on) d->AddText(font, size, ImVec2(text.x + 2 * scale, text.y + 2 * scale), SHADOW, label);
        d->AddText(font, size, text, on ? ON_BAR : CREAM, label);
        const float y = at.y + (MENU_ROW + 5) * scale;
        d->AddRectFilled(ImVec2(at.x + LEFT * scale, y), ImVec2(at.x + (MENU_W - LEFT) * scale, y + scale), LINE);
    }
}

// the page's name, big, under the header: red with a cream edge and a black shadow
void page_title(Manager *m, float scale)
{
    char title[32];
    SDL_strlcpy(title, NAMES[m->page], sizeof title);
    for (char *c = title; *c != '\0'; ++c) *c = static_cast<char>(SDL_toupper(*c));
    ImDrawList *const d = ImGui::GetWindowDrawList();
    ImFont *const font = manager_font_display();
    const float size = UI_FONT_HEADING * scale, edge = 2 * scale;
    const ImVec2 view = ImGui::GetMainViewport()->WorkPos, at(view.x + LEFT * scale, view.y + (HEADER_H + 24) * scale);
    d->AddText(font, size, ImVec2(at.x + edge + 2 * scale, at.y + edge + 2 * scale), SHADOW, title);
    for (int i = 0; i < 9; ++i) {
        if (i != 4) d->AddText(font, size, ImVec2(at.x + edge * (i % 3 - 1), at.y + edge * (i / 3 - 1)), CREAM, title);
    }
    d->AddText(font, size, at, TITLE_RED, title);
}

const float DETAIL_CHARS = 32.0f;

/* the panel's width, and the gap before it */
float detail_width() { return ImGui::CalcTextSize("0").x * DETAIL_CHARS + ImGui::GetStyle().ItemSpacing.x; }

/* the car or track picked: its picture, name, whose it is, what it is and the editions that have it */
void detail_panel(const DetailSheet *d)
{
    ImGui::BeginChild("detail", ImVec2(0, 0), ImGuiChildFlags_Borders);
    if (d->id[0] != '\0') {
        if (d->card != nullptr) {
            const float w = ImGui::GetContentRegionAvail().x;
            ImGui::Image(reinterpret_cast<ImTextureID>(d->card), ImVec2(w, w * static_cast<float>(d->card_h) / static_cast<float>(d->card_w)));
        }
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.82f, 0.30f, 1.0f));
        ImGui::TextWrapped("%s", d->name);
        ImGui::PopStyleColor();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", d->by);
        ImGui::PopStyleColor();
        ImGui::Separator();
        ImGui::TextWrapped("%s", d->description);
        ImGui::Spacing();
        ImGui::Text("Used in: %d edition%s", d->used, d->used == 1 ? "" : "s");
    }
    ImGui::EndChild();
}

const float CARD_WIDTH_CHARS = 8.0f;    // a car's card is 309 x 166
const float CARD_ASPECT = 166.0f / 309.0f;

// the list "Add to edition..." opens: the editions and a new one; the choice asks main to switch `id` on there
void add_popup(Manager *m, const char *id)
{
    if (!ImGui::BeginPopup("add_to")) return;
    char probe[sizeof("add_in_") + EDITION_ID_MAX];
    for (int i = 0; i < m->edition_count; ++i) {
        SDL_snprintf(probe, sizeof probe, "add_in_%s", m->editions[i].id);
        ImGui::PushID(probe);
        if (ImGui::Selectable(m->editions[i].name)) {
            SDL_strlcpy(m->add_to, m->editions[i].id, sizeof m->add_to);
            SDL_strlcpy(m->add_id, id, sizeof m->add_id);
            m->add_asked = 1;
        }
        ui_probe(probe);
        ImGui::PopID();
    }
    if (ImGui::Selectable("New edition")) {
        m->add_to[0] = '\0';
        SDL_strlcpy(m->add_id, id, sizeof m->add_id);
        m->add_asked = 1;
    }
    ui_probe("add_new");
    ImGui::EndPopup();
}

// asks before a mod is removed; opened by its row's button
void remove_dialog(Manager *m, const InstalledRow *row)
{
    if (!ImGui::BeginPopupModal("Remove mod", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    const bool broken = row->state == INSTALLED_UNREADABLE;
    ImGui::Text("Remove %s?", broken ? row->id : row->name);
    if (row->used > 0) ImGui::Text(row->used == 1 ? "%d edition uses it and will skip it." : "%d editions use it and will skip it.", row->used);
    ImGui::TextUnformatted(broken ? "Its folder is moved to mods_unreadable in the player folder. Nothing is deleted." : "A backup is kept: Previous version brings it back.");
    if (ImGui::Button("Remove")) {
        SDL_strlcpy(broken ? m->aside_id : m->remove_id, row->id, broken ? sizeof m->aside_id : sizeof m->remove_id);
        ImGui::CloseCurrentPopup();
    }
    ui_probe("remove_yes");
    ImGui::SameLine();
    if (ImGui::Button("Keep it")) ImGui::CloseCurrentPopup();
    ui_probe("remove_no");
    ImGui::EndPopup();
}

void row_actions(Manager *m, int at)
{
    const InstalledRow *row = &m->rows[at];
    char probe[sizeof("previous_") + MOD_INI_ID_MAX];
    ImGui::BeginDisabled(m->installing != 0);
    // a mod no edition uses does nothing yet, however long ago it came
    if (row->state == INSTALLED_OK && row->used == 0) {
        if (ImGui::Button("Add to edition...")) ImGui::OpenPopup("add_to");
        SDL_snprintf(probe, sizeof probe, "use_%s", row->id);
        ui_probe(probe);
        add_popup(m, row->id);
        ImGui::SameLine();
    }
    if (row->state != INSTALLED_REMOVED) {
        if (m->row_update[at] >= 0) {
            if (ImGui::Button("Update")) m->catalogue->install_asked = m->row_update[at];
            SDL_snprintf(probe, sizeof probe, "update_%s", row->id);
            ui_probe(probe);
            ImGui::SameLine();
        }
        if (ImGui::Button(m->row_withdrawn[at] != nullptr ? "Uninstall" : "Remove")) ImGui::OpenPopup("Remove mod");
        SDL_snprintf(probe, sizeof probe, "remove_%s", row->id);
        ui_probe(probe);
        remove_dialog(m, row);
        ImGui::SameLine();
    }
    if (row->backups > 0) {
        if (ImGui::Button("Previous version")) SDL_strlcpy(m->previous_id, row->id, sizeof m->previous_id);
        SDL_snprintf(probe, sizeof probe, "previous_%s", row->id);
        ui_probe(probe);
    }
    ImGui::EndDisabled();
}

void installed_row(Manager *m, int i)
{
    const InstalledRow *row = &m->rows[i];
    ImGui::PushID(row->id);
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    if (m->cards[i] != nullptr) {
        const float w = ImGui::CalcTextSize("0").x * CARD_WIDTH_CHARS;
        ImGui::Image(reinterpret_cast<ImTextureID>(m->cards[i]), ImVec2(w, w * CARD_ASPECT));
    }
    ImGui::TableNextColumn();
    if (ImGui::Selectable("##show", SDL_strcmp(m->detail.id, row->id) == 0, ImGuiSelectableFlags_AllowOverlap,
                          ImVec2(0, ImGui::GetTextLineHeight())))
        SDL_strlcpy(m->picked, row->id, sizeof m->picked);
    char probe[MOD_INI_ID_MAX + 8];
    SDL_snprintf(probe, sizeof probe, "show_%s", row->id);
    ui_probe(probe);
    ImGui::SameLine(0, 0);
    if (row->state == INSTALLED_UNREADABLE) ImGui::TextUnformatted(row->id);
    else text_elided(row->name);
    if (row->state == INSTALLED_REMOVED) ImGui::TextDisabled("(removed)");
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(row->version);
    ImGui::TableNextColumn();
    text_elided(row->author);
    if (row->licence[0] != '\0') ImGui::TextDisabled("%s", row->licence);
    ImGui::TableNextColumn();
    if (row->state == INSTALLED_UNREADABLE) ImGui::TextWrapped("Cannot be read: %s", row->why);
    else if (m->row_withdrawn[i] != nullptr) ImGui::TextWrapped("Withdrawn from the catalogue: %s", m->row_withdrawn[i]);
    else ImGui::TextUnformatted("OK");
    ImGui::TableNextColumn();
    if (row->used > 0) ImGui::Text(row->used == 1 ? "%d edition" : "%d editions", row->used);
    else ImGui::TextDisabled("none");
    ImGui::TableNextColumn();
    row_actions(m, i);
    ImGui::PopID();
}

// a mod just installed that no edition uses does nothing yet: says so and offers the editions
void add_offer(Manager *m)
{
    const InstalledRow *row = nullptr;
    for (int i = 0; i < m->row_count; ++i)
        if (m->rows[i].state == INSTALLED_OK && SDL_strcmp(m->rows[i].id, m->fresh_id) == 0) row = &m->rows[i];
    if (row == nullptr || row->used > 0) return;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("It is off until you add it to an edition.");
    ImGui::SameLine();
    if (ImGui::Button("Add to edition...")) ImGui::OpenPopup("add_to");
    ui_probe("add_to_edition");
    add_popup(m, row->id);
}

void installed_page(Manager *m)
{
    ImGui::TextDisabled("%s", MANAGER_MODS_NOTE);
    ImGui::BeginDisabled(m->installing != 0);
    if (ImGui::Button("Install a mod...")) m->pick_asked = 1;
    ui_probe("install");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled(m->installing ? "Installing..." : "or drop its zip on this window");
    if (m->installed_message[0] != '\0') ImGui::TextWrapped("%s", m->installed_message);
    if (m->installing) return;   // the folders are being written: the rows come back when it ends
    add_offer(m);
    if (m->row_count == 0) {
        ImGui::TextDisabled("No mods are installed.");
        return;
    }
    if (!ImGui::BeginTable("mods", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY,
                           ImVec2(-detail_width(), 0))) return;
    ImGui::TableSetupColumn("Card", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Version", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Author", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Used in", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (int i = 0; i < m->row_count; ++i) installed_row(m, i);
    ImGui::EndTable();
    ImGui::SameLine();
    detail_panel(&m->detail);
}

void path_line(const char *label, const char *path)
{
    if (path[0] != '\0') text_elided_after(label, path);
    else ImGui::Text("%snot found", label);
}

void page(Manager *m)
{
    if (m->page == PAGE_EDITIONS && m->shown != PAGE_EDITIONS) editions_model_load(m->model);
    m->shown = m->page;
    ImGui::BeginChild("page", ImVec2(0, 0));
    if (m->page == PAGE_PLAY) play_header(m);
    else {
        ImGui::PushFont(manager_font_display(), UI_FONT_TITLE);
        ImGui::TextUnformatted(manager_page_name(m->page));
        ImGui::PopFont();
    }
    ImGui::Separator();
    if (m->page == PAGE_EDITIONS) {
        editions_page(m->model, m->picked, m->detail.id, detail_width());
        ImGui::SameLine();
        detail_panel(&m->detail);
    } else if (m->page == PAGE_SETTINGS) {
        path_line("Player folder: ", m->player_folder);
        ImGui::BeginDisabled(m->player_folder[0] == '\0');
        if (ImGui::Button("Open player folder")) m->folder_asked = 1;
        ui_probe("open_folder");
        ImGui::EndDisabled();
        path_line("Game: ", m->game);
        ImGui::TextUnformatted(manager_game_state(m));
        choose_game_button(m, "settings_choose_game");
    } else if (m->page == PAGE_INSTALLED) {
        installed_page(m);
    } else if (m->page == PAGE_CATALOGUE) {
        catalogue_page(m);
    } else {
        ImGui::TextWrapped("Choose a mode above (and, for Restomod, an edition), then press Play.");
        ui_probe("play_hint");
#ifdef TNFS_CONTENT_PAGES
        ImGui::TextWrapped("%s", MANAGER_PLAY_HELP);   // it names the Mods and Editions pages
#endif
        feedback_block(m);
    }
    ImGui::EndChild();
}

}   // namespace

const char *manager_page_name(ManagerPage p) { return NAMES[p]; }

// Settings' line under the game's path: whether the Manager can start it, and which version this is
const char *manager_game_state(const Manager *m)
{
    static char text[96];
    SDL_PathInfo info;
    if (m->game[0] == '\0') return "The game was not found: choose its program below.";
    if (!SDL_GetPathInfo(m->game, &info) || info.type != SDL_PATHTYPE_FILE) return "That file is missing: choose the game again.";
    SDL_snprintf(text, sizeof text, "Game found. Version %s.", TNFS_VERSION);
    return text;
}

int catalogue_entry_state(const Manager *m, const CatalogueEntry *e)
{
    int update = 0;
    for (int i = 0; i < m->row_count; ++i) {
        if (m->rows[i].state != INSTALLED_OK || SDL_strcmp(m->rows[i].id, e->id) != 0) continue;
        if (m->row_update[i] >= 0) update = 1;
        else if (SDL_strcmp(m->rows[i].version, e->version) == 0) return CATALOGUE_ENTRY_INSTALLED;
    }
    switch (catalogue_model_block(e, m->cd_set)) {
    case CATALOGUE_NEEDS_NEWER_GAME: return CATALOGUE_ENTRY_NEWER_GAME;
    case CATALOGUE_NEEDS_CD: return CATALOGUE_ENTRY_CD;
    default: return update ? CATALOGUE_ENTRY_UPDATE : CATALOGUE_ENTRY_INSTALL;
    }
}

// L1 and R1 go to the page before and after in the menu's order, round
static void pages_by_pad(Manager *m)
{
    const int step = (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) ? -1 : 0) + (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) ? 1 : 0);
    if (step == 0) return;
    int page = m->page;
    do {
        page = (page + step + PAGE_COUNT) % PAGE_COUNT;
    } while (!page_shown(page));
    m->page = static_cast<ManagerPage>(page);
}

// The header band keeps its size: the words at the left, the logo at the right, one column of the art stretched between them.
// The rest of the art covers the window below, cut at the right or the bottom when the shape differs.
void draw_art(SDL_Texture *art, const ImVec2 &at, const ImVec2 &size, float scale)
{
    ImDrawList *const d = ImGui::GetBackgroundDrawList();
    const ImTextureID id = reinterpret_cast<ImTextureID>(art);
    const float top = HEADER_H * scale, v = HEADER_H / ART_H;
    const float half = SDL_min(ART_W * scale, size.x) * 0.5f, u = half / (ART_W * scale), one = 1.0f / ART_W;
    d->AddImage(id, at, ImVec2(at.x + half, at.y + top), ImVec2(0, 0), ImVec2(u, v));
    d->AddImage(id, ImVec2(at.x + half, at.y), ImVec2(at.x + size.x - half, at.y + top), ImVec2(u, 0), ImVec2(u + one, v));
    d->AddImage(id, ImVec2(at.x + size.x - half, at.y), ImVec2(at.x + size.x, at.y + top), ImVec2(1.0f - u, 0), ImVec2(1, v));
    const float body_h = size.y - top, cover = SDL_max(size.x / ART_W, body_h / (ART_H - HEADER_H));
    // in tiles: SDL's software renderer draws nothing of a triangle as large as the whole body ("triangle area overflow")
    const float u1 = size.x / (ART_W * cover), v1 = body_h / (ART_H * cover);
    for (int i = 0; i < ART_TILES * ART_TILES; ++i) {
        const float x0 = (float)(i % ART_TILES) / ART_TILES, y0 = (float)(i / ART_TILES) / ART_TILES;
        const float x1 = x0 + 1.0f / ART_TILES, y1 = y0 + 1.0f / ART_TILES;
        d->AddImage(id, ImVec2(at.x + size.x * x0, at.y + top + body_h * y0), ImVec2(at.x + size.x * x1, at.y + top + body_h * y1),
                    ImVec2(u1 * x0, v + v1 * y0), ImVec2(u1 * x1, v + v1 * y1));
    }
}

void manager_ui_frame(Manager *m)
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(view->WorkPos);
    ImGui::SetNextWindowSize(view->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Manager", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                                     | ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();
    // the pages sit on a shaded panel under the header, so their text reads on the art
    const float scale = ImGui::GetStyle().FontScaleDpi, gap = PANEL_GAP * scale;
    if (m->background != nullptr) draw_art(m->background, view->WorkPos, view->WorkSize, scale);
    // the menu sits on a shade of its own, the page on a shaded panel at its right
    const ImVec2 at = view->WorkPos;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(at.x, at.y + MENU_Y * scale - gap * 0.5f),
                                              ImVec2(at.x + MENU_W * scale, at.y + view->WorkSize.y - gap), IM_COL32(0x18, 0, 0, 165));
    pages_by_pad(m);
    page_title(m, scale);
    text_menu(m, scale);
    const float x = MENU_W * scale + gap, y = HEADER_H * scale + gap;
    ImGui::SetCursorPos(ImVec2(x, y));
    ImVec4 shade = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
    shade.w = PANEL_SHADE;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, shade);
    ImGui::BeginChild("body", ImVec2(view->WorkSize.x - x - gap, view->WorkSize.y - y - gap), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened);   // one window to a pad, the menu included
    ImGui::PopStyleColor();
    play_bar(m);
    page(m);
    ImGui::EndChild();
    ImGui::End();
}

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

const char *const NAMES[PAGE_COUNT] = { "Play", "Setup", "Editions", "Mods", "Catalogue", "Settings" };
const char *const PROBES[PAGE_COUNT] = { "page_play", "page_setup", "page_editions", "page_installed", "page_catalogue", "page_settings" };

const float SIDEBAR_CHARS = 16.0f;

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
    const bool installed = m->setup.installed != 0;
    const bool can_play = !(m->running || (installed && (no_game || m->installing)));
    ImGui::BeginDisabled(!can_play);
    if (ImGui::Button(MANAGER_PLAY_LABEL(m), ImVec2(play_w, play_h))) {
        if (installed) m->play_asked = 1;
        else m->page = PAGE_SETUP;
    }
    ui_probe("play");
    ImGui::EndDisabled();
    // a pad needs no first move to reach Play: it has the focus when the Manager starts and whenever the Play page is opened; Start plays from anywhere
    static int settled = 0;
    if (m->page != PAGE_PLAY) settled = 0;
    else if (++settled == 1 && can_play) ImGui::SetKeyboardFocusHere(-1);
    if (can_play && installed && ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false)) m->play_asked = 1;
    // the row is level with the button's middle: a D-pad left from Play goes to what is beside its centre, not above it
    ImGui::SetCursorPos(ImVec2(left, top + (play_h - ImGui::GetFrameHeight()) * 0.5f));
    ImGui::BeginDisabled(!installed);
    for (int i = 0; i < PLAY_MODES; ++i) {
        if (ImGui::RadioButton(MODE_NAMES[i], m->choice.mode == i)) m->choice.mode = i, m->mode_chosen = 1;
        ui_probe(MODE_PROBES[i]);
        ImGui::SameLine();
    }
    edition_combo(m, play_x - ImGui::GetStyle().ItemSpacing.x);
    ImGui::EndDisabled();
    if (no_game) {
        ImGui::SameLine();
        why_disabled("The game was not found.");
        ImGui::SameLine();
        choose_game_button(m, "choose_game");
    }
    ImGui::PushTextWrapPos(play_x - ImGui::GetStyle().ItemSpacing.x);   // the notes stay left of the button
    if (m->choice.mode == PLAY_RESTOMOD && m->notice[0] != '\0') ImGui::TextWrapped("%s", m->notice);
    if (m->message[0] != '\0') ImGui::TextWrapped("%s", m->message);
    ImGui::PopTextWrapPos();
    if (ImGui::GetCursorPosY() < top + play_h) ImGui::SetCursorPosY(top + play_h);
    ImGui::Separator();
}

// a five-pointed star inside a square of `side`: drawn, as the font has no such letter
void draw_star(ImVec2 at, float side, ImU32 colour)
{
    const float r = side * 0.5f;
    const ImVec2 mid(at.x + r, at.y + r);
    ImVec2 p[10];
    for (int i = 0; i < 10; ++i) {
        const float a = -SDL_PI_F * 0.5f + static_cast<float>(i) * SDL_PI_F / 5.0f, d = i % 2 == 0 ? r : r * 0.42f;
        p[i] = ImVec2(mid.x + SDL_cosf(a) * d, mid.y + SDL_sinf(a) * d);
    }
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    for (int i = 0; i < 10; i += 2) draw->AddTriangleFilled(p[(i + 9) % 10], p[i], p[i + 1], colour);   // a point each
    ImVec2 inner[5];
    for (int i = 0; i < 5; ++i) inner[i] = p[2 * i + 1];
    draw->AddConvexPolyFilled(inner, 5, colour);
}

// at the right of the Play page's top, seen before playing: the project is on GitHub and asks for a star. A button only: nothing is fetched
void star_block(Manager *m)
{
    static const char LINE[] = "Free and open source. Like it?", LABEL[] = "Star us on GitHub";
    const float star = ImGui::GetTextLineHeight(), pad = ImGui::GetStyle().FramePadding.x * 3.0f;
    const float button_w = ImGui::CalcTextSize(LABEL).x + star + pad * 2.0f;
    const float w = SDL_max(button_w, ImGui::CalcTextSize(LINE).x);
    ImGui::SameLine(SDL_max(ImGui::GetWindowContentRegionMax().x - w, ImGui::GetCursorPosX()));
    ImGui::BeginGroup();
    ImGui::TextUnformatted(LINE);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(240, 185, 50, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(255, 205, 80, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(215, 160, 40, 255));
    if (ImGui::Button("##star", ImVec2(button_w, ImGui::GetFrameHeight() * 1.4f))) m->star_asked = 1;
    ui_probe("star_link");
    ImGui::PopStyleColor(3);
    const ImU32 ink = IM_COL32(25, 20, 10, 255);
    const float y = at.y + (ImGui::GetFrameHeight() * 1.4f - star) * 0.5f;
    draw_star(ImVec2(at.x + pad, y), star, ink);
    ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + pad + star + pad * 0.5f, y), ink, LABEL);
    ImGui::EndGroup();
}

// the Play page's top: the Manager's icon, the game's name and its version, and the star asked for
void play_header(Manager *m)
{
    const float side = ImGui::GetTextLineHeight() * 3.0f;
    if (m->icon != nullptr) {
        ImGui::Image(reinterpret_cast<ImTextureID>(m->icon), ImVec2(side, side));
        ImGui::SameLine();
    }
    ImGui::BeginGroup();
    ImGui::PushFont(manager_font_display(), UI_FONT_TITLE);
    ImGui::TextUnformatted("SPIRITED DRIVE");
    ImGui::PopFont();
    ImGui::TextDisabled("Version %s", TNFS_VERSION);
    ImGui::EndGroup();
    star_block(m);
}

// the edition the Play bar has chosen, by name ("" the standard one)
const char *chosen_edition_name(const Manager *m)
{
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) return m->editions[i].name;
    return "";
}

// the picture frame: no picture yet, so a dark 16:9 frame with the game's logo, a thin line in the mode's colour on top and one grey line saying why.
// No title and no tag line inside: they are printed beside it.
void picture_frame(const Manager *m, float w)
{
    static const ImU32 ACCENT[PLAY_MODES] = { IM_COL32(150, 150, 150, 255), IM_COL32(190, 50, 50, 255), IM_COL32(215, 150, 40, 255) };
    const float h = w * 9.0f / 16.0f;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, ImVec2(at.x + w, at.y + h), IM_COL32(24, 24, 28, 255));
    draw->AddRectFilled(at, ImVec2(at.x + w, at.y + 3.0f), ACCENT[m->choice.mode]);
    if (m->logo != nullptr) {
        float lw = 0.0f, lh = 0.0f;
        SDL_GetTextureSize(m->logo, &lw, &lh);
        const float draw_w = w * 0.6f, draw_h = lw > 0.0f ? draw_w * lh / lw : 0.0f;
        const float x = at.x + (w - draw_w) * 0.5f, y = at.y + h * 0.5f - draw_h;
        draw->AddImage(reinterpret_cast<ImTextureID>(m->logo), ImVec2(x, y), ImVec2(x + draw_w, y + draw_h));
    }
    const char *const why = play_picture_reason();
    const ImVec2 size = ImGui::CalcTextSize(why);
    draw->AddText(ImVec2(at.x + (w - size.x) * 0.5f, at.y + h * 0.5f + ImGui::GetTextLineHeight()), ImGui::GetColorU32(ImGuiCol_TextDisabled), why);
    ImGui::Dummy(ImVec2(w, h));
}

// the selected mode: the picture frame, and beside it the tag line (A), the sentence (B) and the fine print (C); then the edition's line
void showcase(const Manager *m)
{
    const int mode = m->choice.mode;
    picture_frame(m, ImGui::GetContentRegionAvail().x * 0.55f);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextUnformatted(MODE_NAMES[mode]);
    ImGui::TextUnformatted(play_mode_tag(mode));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextWrapped("%s", play_mode_body(mode));
    ImGui::TextDisabled("%s", play_mode_fine(mode));
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();
    char edition[EDITION_NAME_MAX + 64];
    play_edition_line(mode, chosen_edition_name(m), edition, sizeof edition);
    ImGui::TextUnformatted(edition);
    ImGui::Spacing();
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

void sidebar(Manager *m)
{
    ImGui::BeginChild("sidebar", ImVec2(ImGui::CalcTextSize("0").x * SIDEBAR_CHARS, 0), ImGuiChildFlags_Borders);
    for (int i = 0; i < PAGE_COUNT; ++i) {
#ifndef TNFS_CATALOGUE_PAGE
        if (i == PAGE_CATALOGUE) continue;   // off until the catalogue is published
#endif
        char label[48];
        if (i == PAGE_INSTALLED && m->updates > 0) SDL_snprintf(label, sizeof label, "%s (%d)###%s", NAMES[i], m->updates, NAMES[i]);
        else SDL_snprintf(label, sizeof label, "%s###%s", NAMES[i], NAMES[i]);
        const bool locked = !m->setup.installed && i != PAGE_SETUP;
        ImGui::BeginDisabled(locked);
        if (ImGui::Selectable(label, m->page == i)) m->page = static_cast<ManagerPage>(i);
        ui_probe(PROBES[i]);
        ImGui::EndDisabled();
        if (locked) why_disabled("Set up first.");
    }
    ImGui::EndChild();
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

// once installed: where the program, the copy of the CD and the player's files are, each with its size and a button that opens it
void setup_folders(Manager *m)
{
    static const char *const LABEL[SETUP_FOLDERS] = { "Game installed in: ", "CD copy (game data): ", "Your data: " };
    static const char *const PROBE[SETUP_FOLDERS] = { "setup_open_game", "setup_open_data", "setup_open_user" };
    ImGui::Spacing();
    ImGui::Separator();
    for (int i = 0; i < SETUP_FOLDERS; ++i) {
        if (m->data.folder[i][0] == '\0') continue;
        const bool given = i == SETUP_FOLDER_DATA && m->data_given;
        ImGui::PushID(i);
        text_elided_after(given ? "Your game data: " : LABEL[i], m->data.folder[i]);
        if (given) ImGui::TextDisabled("(not copied by us)");
        else if (m->data.size[i][0] != '\0') ImGui::TextDisabled("%s", m->data.size[i]);
        if (given || m->data.size[i][0] != '\0') ImGui::SameLine();
        if (ImGui::Button("Open folder")) m->folder_wanted = i + 1;
        ui_probe(PROBE[i]);
        ImGui::PopID();
    }
}

// the four steps of a first install, ticked from the files
void setup_page(Manager *m)
{
    static const char *const NAME[SETUP_STEPS] = { "Give it your game", "Check it", "Pick a mode", "Press Play" };
    static const char *const SAYS[SETUP_STEPS] = { "Your original CD (a folder or an .iso). We copy it; your disc is untouched.",
                                                   "We make sure the copy is whole.", "Stock, Restored or Restomod. Change it any time.",
                                                   "The big button." };
    ImGui::TextDisabled("No boot disk needed.");
    for (int i = 0; i < SETUP_STEPS; ++i) {
        const bool done = m->setup.done[i] != 0, waits = i > 0 && !m->setup.done[i - 1];
        ImGui::BeginDisabled(waits);
        ImGui::Text("%s  %d  %s", done ? "[x]" : "[ ]", i + 1, NAME[i]);
        ImGui::Indent();
        ImGui::TextWrapped("%s", SAYS[i]);
        if (i == 0 && !m->setup.installed) {
            ImGui::BeginDisabled(m->game[0] == '\0' || m->running != 0 || m->installing != 0);
            if (ImGui::Button("Choose...")) m->setup_asked = 1;
            ui_probe("setup_choose");
            ImGui::EndDisabled();
        }
        ImGui::Unindent();
        ImGui::EndDisabled();
    }
    if (m->setup.installed) setup_folders(m);
    ImGui::TextDisabled("Versions: Manager %s", TNFS_VERSION);
    ImGui::Spacing();
    ImGui::TextWrapped("Later: add cars and tracks on Mods, switch them on in an edition on Editions.");
}

void page(Manager *m)
{
    if (m->page == PAGE_EDITIONS && m->shown != PAGE_EDITIONS) editions_model_load(m->model);
    m->shown = m->page;
    ImGui::BeginChild("page", ImVec2(0, 0));
    if (m->page == PAGE_PLAY) play_header(m);
    else ImGui::TextUnformatted(manager_page_name(m->page));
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
        ImGui::Separator();
        ImGui::TextDisabled("Type: Michroma and Atkinson Hyperlegible, SIL Open Font License 1.1 (LICENSES/ in the source).");
    } else if (m->page == PAGE_SETUP) {
        setup_page(m);
    } else if (m->page == PAGE_INSTALLED) {
        installed_page(m);
    } else if (m->page == PAGE_CATALOGUE) {
        catalogue_page(m);
    } else {
        showcase(m);
        ImGui::TextWrapped("Choose a mode above (and, for Restomod, an edition), then press Play.");
        ui_probe("play_hint");
        ImGui::TextWrapped("%s", MANAGER_PLAY_HELP);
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

// L1 and R1 go to the page before and after in the sidebar's order, round
static void pages_by_pad(Manager *m)
{
    const int step = (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) ? -1 : 0) + (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) ? 1 : 0);
    if (step == 0) return;
    int page = m->page;
    do {
        page = (page + step + PAGE_COUNT) % PAGE_COUNT;
#ifndef TNFS_CATALOGUE_PAGE
    } while (page == PAGE_CATALOGUE);   // off until the catalogue is published
#else
    } while (0);
#endif
    m->page = static_cast<ManagerPage>(page);
}

void manager_ui_frame(Manager *m)
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(view->WorkPos);
    ImGui::SetNextWindowSize(view->WorkSize);
    ImGui::Begin("Manager", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    play_bar(m);
    pages_by_pad(m);
    sidebar(m);
    ImGui::SameLine();
    page(m);
    ImGui::End();
}

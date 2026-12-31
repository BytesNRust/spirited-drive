// SPDX-License-Identifier: GPL-3.0-or-later
#include "highlight_sound.h"
#include "manager_ui.h"
#include "manager_words.h"

#include "catalogue_page.h"
#include "editions_page.h"
#include "tournaments_page.h"
#include "help_marker.h"
#include "imgui.h"
#include "manager_draw.h"
#include "manager_fonts.h"
#include "manager_gauge.h"
#include "manager_play_page.h"
#include "manager_setup_page.h"
#include "text_elided.h"
#include "tnfs_version.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>
#include <cfloat>
#include <stdio.h>

namespace {

const char *const NAMES[PAGE_COUNT] = { "Drive", "Setup", "Editions", "Tournaments", "Mods", "Catalogue" };
const char *const PROBES[PAGE_COUNT] = { "page_play", "page_setup", "page_editions", "page_tournaments", "page_installed", "page_catalogue" };

// the art is 960 x 640 points: the window the program opens
const float ART_W = 960.0f, ART_H = 640.0f;
const int ART_TILES = 4;
const float HEADER_H = 90.0f;   // the header band at its top
const float HEADER_LOGO = 264.0f, HEADER_WORDS = 420.0f;   // the logo and its margin at the art's right; what BYTES&RUST needs at the left
const float HEADER_SLICE = 0.0625f;   // of the art's width (60 px: whole, so no seam at the joints): the plain band between RUST and the middle
const float PANEL_GAP = 16.0f, PANEL_SHADE = 0.72f;
// the text menu at the left, as in the 1996 installer: its width, its first row, the rows' height and step, the left margin
const float MENU_W = 216.0f, MENU_Y = 168.0f, MENU_ROW = 40.0f, MENU_STEP = 50.0f, LEFT = 16.0f, MENU_IN = 8.0f;
const ImU32 BAR = IM_COL32(0xF8, 0xC8, 0x00, 255), ON_BAR = IM_COL32(0x50, 0, 0, 255);
const ImU32 LINE = IM_COL32(0x70, 0x30, 0x28, 255);
const float PLAY_HEADING = 64.0f, MENU_PT = 27.0f;   // every page's title is the same size, but a name wider than the menu (page_title)

// the title keeps its size relative to the page: it shrinks with the window as the pages' own text does
static float title_scale(float scale)
{
    const ImVec2 size = ImGui::GetMainViewport()->WorkSize;
    return SDL_min(scale, SDL_min(size.x / DESIGN_W, size.y / DESIGN_H));
}

// where the menu (and the pages' content) starts: under the header, the gap to it shrinks with the window as the title does
static float content_top(float scale) { return HEADER_H * scale + (MENU_Y - HEADER_H) * title_scale(scale); }

// the pages the menu has: all of them, unless a build turns Editions, Tournaments and Mods (TNFS_CONTENT_PAGES) or the Catalogue (TNFS_CATALOGUE) off
bool page_shown(int page)
{
#ifndef TNFS_CONTENT_PAGES
    if (page == PAGE_EDITIONS || page == PAGE_TOURNAMENTS || page == PAGE_INSTALLED) return false;
#endif
#ifndef TNFS_CATALOGUE_PAGE
    if (page == PAGE_CATALOGUE) return false;
#endif
    (void)page;
    return true;
}

// the menu as last drawn (screen pixels): its rows shrink together where they would not all fit above the status block
static struct {
    float shrink, text, step, column, names_end, exit_bottom, footer;   // text: the names' size, smaller still where one would not fit the column
} g_menu = { 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

static float menu_column(float scale) { return MENU_W * menu_factor() * scale; }


// every page's rows and EXIT fit between the menu's top and the status block; where they shrink, the column is only as wide as its names
static void fit_menu(float scale)
{
    int rows = 1;   // EXIT
    for (int i = 0; i < PAGE_COUNT; ++i) rows += page_shown(i) ? 1 : 0;
    menu_narrow(1.0f);
    g_menu.footer = manager_footer_top();
    const float room = g_menu.footer - ImGui::GetMainViewport()->WorkPos.y - content_top(scale);
    g_menu.step = SDL_min(MENU_STEP * scale, room / rows);
    g_menu.shrink = g_menu.step / (MENU_STEP * scale);
    float widest = 0.0f;
    for (int i = 0; i < PAGE_COUNT; ++i) {
        if (!page_shown(i)) continue;
        char shown[48];
        upper(shown, sizeof shown, NAMES[i]);
        widest = SDL_max(widest, manager_font_display()->CalcTextSizeA(MENU_PT * scale * g_menu.shrink, FLT_MAX, 0.0f, shown).x);
    }
    const float needed = widest + 2.0f * LEFT * scale;
    if (g_menu.shrink < 1.0f && needed < menu_column(scale)) menu_narrow(needed / menu_column(scale));
    g_menu.column = menu_column(scale);
    g_menu.text = g_menu.shrink * SDL_min(1.0f, (g_menu.column - 2.0f * LEFT * scale) / widest);
    g_menu.names_end = LEFT * scale + widest * g_menu.text / g_menu.shrink;
}

// one row of the text menu, `row` counted from its top: true when it was pressed
bool menu_row(const char *label, const char *name, const char *probe, int row, bool on, bool locked, float scale)
{
    ImDrawList *const d = ImGui::GetWindowDrawList();
    ImFont *const font = manager_font_display();
    const float k = g_menu.shrink * scale, size = MENU_PT * g_menu.text * scale;
    char shown[48];
    upper(shown, sizeof shown, label);
    const ImVec2 at(ImGui::GetMainViewport()->WorkPos.x, ImGui::GetMainViewport()->WorkPos.y + content_top(scale) + g_menu.step * row);
    // the row's shade stays MENU_IN inside the menu's box; ImGui draws it half the items' spacing wider on each side
    const float reach = SDL_floorf(ImGui::GetStyle().ItemSpacing.x * 0.5f);
    ImGui::SetCursorScreenPos(ImVec2(at.x + MENU_IN * scale + reach, at.y));
    ImGui::PushStyleColor(ImGuiCol_Header, BAR);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, on ? BAR : SHADE);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, on ? BAR : SHADE);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, 0);
    ImGui::BeginDisabled(locked);
    take_focus(probe);
    const bool pressed = ImGui::Selectable(name, on, 0, ImVec2(menu_column(scale) - 2.0f * MENU_IN * scale - 2.0f * reach, MENU_ROW * k));
    ui_probe(probe);
    nav_item(probe, NAV_MENU, on);
    const bool hovered = ImGui::IsItemHovered(), focused = ImGui::IsItemFocused() && ImGui::GetIO().NavVisible;
    const bool lit = !on && !locked && (hovered || focused);
    if (lit) highlight_sound_lit(name);
    if (lit && !hovered) d->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), SHADE);   // a pad's or a key's focus, shaded as the pointer's
    ImGui::EndDisabled();
    if (locked) why_disabled("Set up first.");
    ImGui::PopStyleColor(4);
    const ImVec2 text(at.x + LEFT * scale, at.y + (MENU_ROW * k - size) * 0.5f);
    if (!on) d->AddText(font, size, ImVec2(text.x + shadow_of(MENU_PT) * scale, text.y + shadow_of(MENU_PT) * scale), SHADOW, shown);
    d->AddText(font, size, text, on ? ON_BAR : locked ? LINE : lit ? LIT : CREAM, shown);
    const float y = at.y + (MENU_ROW + 5) * k;
    g_menu.exit_bottom = y + scale;   // EXIT is the last row drawn
    d->AddRectFilled(ImVec2(at.x + LEFT * scale, y), ImVec2(at.x + menu_column(scale) - LEFT * scale, y + scale), LINE);
    return pressed;
}

// the pages' names down the left, the one shown on a yellow bar, and EXIT after them
void text_menu(Manager *m, float scale)
{
    int row = 0;
    for (int i = 0; i < PAGE_COUNT; ++i) {
        if (!page_shown(i)) continue;
        char label[48], name[48];
        if (i == PAGE_INSTALLED && m->updates > 0) SDL_snprintf(label, sizeof label, "%s (%d)", NAMES[i], m->updates);
        else SDL_snprintf(label, sizeof label, "%s", NAMES[i]);
        SDL_snprintf(name, sizeof name, "###%s", NAMES[i]);
        const bool locked = !m->setup.installed && i != PAGE_SETUP;   // Setup first: nothing else opens with no copy of the CD
        if (menu_row(label, name, PROBES[i], row++, m->page == i, locked, scale)) m->page = static_cast<ManagerPage>(i);
    }
    if (menu_row("Exit", "###Exit", "page_exit", row, false, false, scale)) m->quit_asked = 1;
}

// the page's name, big, under the header: cream with a black shadow, as the original installer's
void page_title(Manager *m, float scale)
{
    char title[32];
    SDL_strlcpy(title, NAMES[m->page], sizeof title);
    for (char *c = title; *c != '\0'; ++c) *c = static_cast<char>(SDL_toupper(*c));
    ImDrawList *const d = ImGui::GetWindowDrawList();
    ImFont *const font = manager_font_display();
    const float full = PLAY_HEADING * title_scale(scale), left = (LEFT - 3) * scale;
    // a name wider than the menu's column shrinks to it: the page's panel would cover its end. It stands on the same line as the others.
    const float room = MENU_W * menu_factor() * scale - left - shadow_of(full / scale) * scale;
    const float size = SDL_min(full, SDL_floorf(full * room / font->CalcTextSizeA(full, FLT_MAX, 0.0f, title).x)), shadow = shadow_of(size / scale) * scale;
    const ImVec2 view = ImGui::GetMainViewport()->WorkPos, at(view.x + left, view.y + (HEADER_H + 3) * scale + full - size);
    d->AddText(font, size, ImVec2(at.x + shadow, at.y + shadow), SHADOW, title);
    d->AddText(font, size, at, CREAM, title);
    ui_probe_rect("heading", at.x, at.y, font->CalcTextSizeA(size, FLT_MAX, 0.0f, title).x + shadow, size);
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

// the editions' names on one line: as many whole ones as fit (the first at least), then how many are left out; the whole list is in the tooltip
void edition_names(const char *names, int count)
{
    const float room = ImGui::GetContentRegionAvail().x;
    char shown[INSTALLED_EDITIONS_TEXT + 16];
    SDL_strlcpy(shown, names, sizeof shown);
    for (int kept = count - 1; kept >= 1 && ImGui::CalcTextSize(shown).x > room; --kept) {
        const char *end = names;
        for (int i = 0; i < kept && end != nullptr; ++i) end = SDL_strstr(i == 0 ? end : end + 2, ", ");
        if (end != nullptr) SDL_snprintf(shown, sizeof shown, "%.*s, +%d", static_cast<int>(end - names), names, count - kept);
    }
    ImGui::TextUnformatted(shown);
    if (SDL_strcmp(shown, names) != 0 && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", names);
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
    if (row->licence[0] != '\0') ImGui::TextDisabled("%s", mod_ini_licence_label(row->licence));
    ImGui::TableNextColumn();
    if (row->state == INSTALLED_UNREADABLE) ImGui::TextWrapped("Cannot be read: %s", row->why);
    else if (m->row_withdrawn[i] != nullptr) ImGui::TextWrapped("Withdrawn from the catalogue: %s", m->row_withdrawn[i]);
    else ImGui::TextUnformatted("OK");
    ImGui::TableNextColumn();
    if (row->used > 0) edition_names(row->editions, row->used);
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
    ImGui::TableSetupColumn("Used in", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (int i = 0; i < m->row_count; ++i) installed_row(m, i);
    ImGui::EndTable();
    ImGui::SameLine();
    detail_panel(&m->detail);
}

void page(Manager *m)
{
    if (m->page == PAGE_EDITIONS && m->shown != PAGE_EDITIONS) editions_model_load(m->model);
    if (m->page == PAGE_TOURNAMENTS && m->shown != PAGE_TOURNAMENTS) tournaments_model_load(m->tournaments);
    m->shown = m->page;
    ImGui::BeginChild("page", ImVec2(0, 0));
    ImGui::PushFont(manager_font_display(), UI_FONT_TITLE);
    ImGui::TextUnformatted(m->page == PAGE_CATALOGUE ? MANAGER_TITLE_CATALOGUE : manager_page_name(m->page));
    ImGui::PopFont();
    ImGui::Separator();
    if (m->page == PAGE_EDITIONS) {
        editions_page(m->model, m->picked, m->detail.id, detail_width());
        ImGui::SameLine();
        detail_panel(&m->detail);
    } else if (m->page == PAGE_TOURNAMENTS) {
        tournaments_page(m->tournaments);
    } else if (m->page == PAGE_INSTALLED) {
        installed_page(m);
    } else if (m->page == PAGE_CATALOGUE) {
        catalogue_page(m);
    }
    ImGui::EndChild();
}

}   // namespace

const char *manager_page_name(ManagerPage p) { return NAMES[p]; }

// the game program's state: whether the Manager can start it, and which version this is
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

// L1 and R1 go to the page before and after in the menu's order, round; not with a popup open, which the change would drop
static void pages_by_pad(Manager *m)
{
    const int step = (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) ? -1 : 0) + (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) ? 1 : 0);
    if (step == 0 || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) return;
    int page = m->page;
    do {
        page = (page + step + PAGE_COUNT) % PAGE_COUNT;
    } while (!page_shown(page));
    m->page = static_cast<ManagerPage>(page);
}

// The header band keeps its size: the words at the left, the logo at the right, the art's plain middle repeated between them.
// The rest of the art covers the window below, cut at the right or the bottom when the shape differs.
void draw_art(SDL_Texture *art, const ImVec2 &at, const ImVec2 &size, float scale)
{
    ImDrawList *const d = ImGui::GetBackgroundDrawList();
    const ImTextureID id = reinterpret_cast<ImTextureID>(art);
    const float top = HEADER_H * scale, v = HEADER_H / ART_H;
    if (size.x < ART_W * scale) {   // narrower than the art: BYTES&RUST at the left, the logo at the right if both fit, else the words alone (the band between is plain)
        const float logo = HEADER_LOGO * scale, words = size.x - logo;
        if (words >= HEADER_WORDS * scale) {
            d->AddImage(id, at, ImVec2(at.x + words, at.y + top), ImVec2(0, 0), ImVec2(words / (ART_W * scale), v));
            d->AddImage(id, ImVec2(at.x + words, at.y), ImVec2(at.x + size.x, at.y + top), ImVec2(1.0f - HEADER_LOGO / ART_W, 0), ImVec2(1, v));
        } else {
            d->AddImage(id, at, ImVec2(at.x + size.x, at.y + top), ImVec2(0, 0), ImVec2(size.x / (ART_W * scale), v));
        }
    } else {
    const float half = SDL_min(ART_W * scale, size.x) * 0.5f, u = half / (ART_W * scale);
    d->AddImage(id, at, ImVec2(at.x + half, at.y + top), ImVec2(0, 0), ImVec2(u, v));
    // a window wider than the art: the plain middle of the band repeated between the two halves, mirrored at every joint so none shows
    const float gap = (size.x - 2.0f * half) * 0.5f, slice = HEADER_SLICE * ART_W * scale;
    for (float done = 0.0f, i = 0.0f; done < gap; done += slice, i += 1.0f) {
        const float w = SDL_min(slice, gap - done), from = 0.5f - HEADER_SLICE, part = w / (ART_W * scale);
        const bool mirrored = SDL_fmodf(i, 2.0f) == 0.0f;   // the first one mirrors the half it continues
        const float a = mirrored ? 0.5f : from, b = mirrored ? 0.5f - part : from + part;
        const float left = at.x + half + done, right = at.x + size.x - half - done;
        d->AddImage(id, ImVec2(left, at.y), ImVec2(left + w, at.y + top), ImVec2(a, 0), ImVec2(b, v));
        d->AddImage(id, ImVec2(right - w, at.y), ImVec2(right, at.y + top), ImVec2(1.0f - b, 0), ImVec2(1.0f - a, v));
    }
    d->AddImage(id, ImVec2(at.x + size.x - half, at.y), ImVec2(at.x + size.x, at.y + top), ImVec2(1.0f - u, 0), ImVec2(1, v));
    }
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

void manager_menu_print(void) { printf("menu column: %.0f|%.0f|%.0f|%.0f\n", g_menu.column, g_menu.names_end, g_menu.exit_bottom, g_menu.footer); }

void manager_ui_frame(Manager *m)
{
    if (m->copy.state == SETUP_COPY_RUNNING) {   // the CD being checked and copied: the whole window is the progress screen
        const CdInstallSnapshot *const s = &m->copy.snap;
        const float f = s->total > 0 ? (float)((double)s->done / (double)s->total) : 0.0f;
        const char *const file = s->state == CD_INSTALL_COPYING ? s->file : "Checking your game...";
        if (manager_gauge_draw(m->gauge, f, file, (long)(s->done >> 20), (long)(s->total >> 20))) m->cancel_asked = 1;
        return;
    }
    if (m->relocate == RELOCATE_RUNNING) {   // the data moving: the same screen
        const DataMoveProgress *const d = &m->relocate_progress;
        const float f = d->bytes_total > 0 ? (float)((double)d->bytes_done / (double)d->bytes_total) : 0.0f;
        const char *const doing = d->removing ? "Removing the old files..." : "Moving your data...";
        if (manager_gauge_draw(m->gauge, f, doing, (long)(d->bytes_done >> 20), (long)(d->bytes_total >> 20))) m->relocate_answer = 2;
        return;
    }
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
    fit_menu(scale);
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(at.x, at.y + content_top(scale) - gap * 0.5f),
                                              ImVec2(at.x + MENU_W * menu_factor() * scale, m->page == PAGE_PLAY && m->setup.installed ? manager_footer_top() : at.y + view->WorkSize.y - gap), IM_COL32(0x18, 0, 0, 165));
    pages_by_pad(m);
    page_title(m, scale);
    text_menu(m, scale);
    if (!m->setup.installed) m->page = PAGE_SETUP;   // whatever asked for another page (a click, L1 or R1, a game that left no copy)
    if (m->page == PAGE_PLAY) {
        m->shown = PAGE_PLAY;
        if (m->focus_play) {
            focus_on("play");
            m->focus_play = 0;
        }
        manager_play_page(m);
        manager_status_block(m);
    } else if (m->page == PAGE_SETUP) {
        m->shown = PAGE_SETUP;
        manager_setup_page(m);
    } else {
        const float x = MENU_W * menu_factor() * scale + gap, y = HEADER_H * scale + gap;
        ImGui::SetCursorPos(ImVec2(x, y));
        ImVec4 shade = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
        shade.w = PANEL_SHADE;
        ImGui::PushStyleColor(ImGuiCol_ChildBg, shade);
        ImGui::BeginChild("body", ImVec2(view->WorkSize.x - x - gap, view->WorkSize.y - y - gap), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened);   // one window to a pad, the menu included
        ImGui::PopStyleColor();
        page(m);
        ImGui::EndChild();
        ui_probe("body");
    }
    nav_end();
    ImGui::End();
}

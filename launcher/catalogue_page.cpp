// SPDX-License-Identifier: GPL-3.0-or-later
#include "catalogue_page.h"

#include "imgui.h"
#include "text_elided.h"
#include "manager_words.h"
#include "ui_probe.h"
extern "C" {
#include "game/sys/edition_file.h"
}

#include <SDL3/SDL.h>

namespace {

const float PICTURE_CHARS = 12.0f;
const float FIELD_CHARS = 14.0f;

const char *const TYPE_NAMES[] = { "Any type", "Tweak", "Car", "Track", "Edition", "Tournament" };
const char *const TYPE_PROBES[] = { "catalogue_type_any", "catalogue_type_tweak", "catalogue_type_car", "catalogue_type_track", "catalogue_type_edition", "catalogue_type_tournament" };
const char *const CD_NAMES[] = { "CD: any", "Requires the CD", "No CD needed" };
const int CD_VALUES[] = { -1, 1, 0 };

void filters(CatalogueRun *r)
{
    const float wide = ImGui::CalcTextSize("0").x * FIELD_CHARS;
    ImGui::SetNextItemWidth(wide);
    ImGui::InputTextWithHint("##search", "Search", r->filter.search, sizeof r->filter.search);
    ui_probe("catalogue_search");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(wide);
    const bool type_open = ImGui::BeginCombo("##type", TYPE_NAMES[r->filter.type + 1]);
    ui_probe("catalogue_type");
    if (type_open) {
        for (int i = 0; i < (edition_mods_on() ? 6 : 4); ++i) {
            if (ImGui::Selectable(TYPE_NAMES[i], r->filter.type == i - 1)) r->filter.type = i - 1;
            ui_probe(TYPE_PROBES[i]);
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(wide);
    const bool licence_open = ImGui::BeginCombo("##licence", r->filter.licence[0] != '\0' ? mod_ini_licence_label(r->filter.licence) : "Any licence");
    ui_probe("catalogue_licence");
    if (licence_open) {
        if (ImGui::Selectable("Any licence", r->filter.licence[0] == '\0')) r->filter.licence[0] = '\0';
        static const char *licences[64];
        const int n = catalogue_model_licences(&r->catalogue, licences, 64);
        for (int i = 0; i < n; ++i)
            if (ImGui::Selectable(mod_ini_licence_label(licences[i]), SDL_strcmp(r->filter.licence, licences[i]) == 0))
                SDL_strlcpy(r->filter.licence, licences[i], sizeof r->filter.licence);
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(wide);
    int cd = 0;
    for (int i = 0; i < 3; ++i)
        if (CD_VALUES[i] == r->filter.requires_cd) cd = i;
    const bool cd_open = ImGui::BeginCombo("##cd", CD_NAMES[cd]);
    ui_probe("catalogue_cd");
    if (cd_open) {
        for (int i = 0; i < 3; ++i)
            if (ImGui::Selectable(CD_NAMES[i], cd == i)) r->filter.requires_cd = CD_VALUES[i];
        ImGui::EndCombo();
    }
}

void action(Manager *m, int at)
{
    CatalogueRun *const r = m->catalogue;
    const CatalogueEntry *const e = &r->catalogue.entry[at];
    switch (catalogue_entry_state(m, e)) {
    case CATALOGUE_ENTRY_INSTALLED: ImGui::TextDisabled("Installed"); return;
    case CATALOGUE_ENTRY_NEWER_GAME: ImGui::TextDisabled("Needs a newer game"); return;
    case CATALOGUE_ENTRY_CD: ImGui::TextDisabled("Requires the CD"); return;
    default: break;
    }
    const bool update = catalogue_entry_state(m, e) == CATALOGUE_ENTRY_UPDATE;
    char probe[sizeof("install_") + MOD_INI_ID_MAX];
    ImGui::BeginDisabled(m->installing != 0);
    if (ImGui::Button(update ? "Update" : "Install")) r->install_asked = at;
    SDL_snprintf(probe, sizeof probe, "%s_%s", update ? "update" : "install", e->id);
    ui_probe(probe);
    ImGui::EndDisabled();
}

void entry_row(Manager *m, int at)
{
    const CatalogueRun *const r = m->catalogue;
    const CatalogueEntry *const e = &r->catalogue.entry[at];
    ImGui::PushID(at);
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    if (r->pictures[at] != nullptr) {
        float w = 0, h = 0;
        SDL_GetTextureSize(r->pictures[at], &w, &h);
        const float wide = ImGui::CalcTextSize("0").x * PICTURE_CHARS;
        ImGui::Image(reinterpret_cast<ImTextureID>(r->pictures[at]), ImVec2(wide, wide * h / w));
    }
    ImGui::TableNextColumn();
    text_elided(e->name);
    if (e->description[0] != '\0' && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", e->description);
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(TYPE_NAMES[e->type + 1]);
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(e->version);
    ImGui::TableNextColumn();
    text_elided(mod_ini_licence_label(e->licence));
    ImGui::TableNextColumn();
    text_elided(e->author);
    ImGui::TableNextColumn();
    action(m, at);
    ImGui::PopID();
}

void replace_dialog(Manager *m)
{
    CatalogueRun *const r = m->catalogue;
    if (r->asks < 0) return;
    if (!ImGui::IsPopupOpen("Replace mod")) ImGui::OpenPopup("Replace mod");
    if (!ImGui::BeginPopupModal("Replace mod", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::Text("%s is already installed, not from the catalogue.", r->catalogue.entry[r->asks].name);
    ImGui::TextUnformatted("Replace it with the catalogue's? A backup is kept.");
    ImGui::BeginDisabled(m->installing != 0);   // a zip dropped on the window meanwhile is being installed
    if (ImGui::Button("Replace")) {
        r->replace_yes = 1;
        ImGui::CloseCurrentPopup();
    }
    ui_probe("replace_yes");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Keep it")) {
        r->asks = -1;
        ImGui::CloseCurrentPopup();
    }
    ui_probe("replace_no");
    ImGui::EndPopup();
}

}   // namespace

void catalogue_page(Manager *m)
{
    CatalogueRun *const r = m->catalogue;
    ImGui::TextDisabled("%s", MANAGER_CATALOGUE_NOTE);
    if (r->fetch != nullptr) {
        ImGui::TextDisabled("Reading the catalogue...");
        return;
    }
    if (r->catalogue.date[0] != '\0') ImGui::Text("Catalogue of %s%s", r->catalogue.date, catalogue_model_old_today(r->catalogue.date) ? " (may be out of date)" : "");
    if (r->message[0] != '\0') ImGui::TextWrapped("%s", r->message);
    if (r->installed_message[0] != '\0') ImGui::TextWrapped("%s", r->installed_message);
    if (r->install != nullptr) ImGui::TextDisabled("Installing...");
    replace_dialog(m);
    if (r->catalogue.entries == 0) return;
    filters(r);
    static int at[CATALOGUE_ENTRIES_MAX];
    const int count = catalogue_model_list(&r->catalogue, &r->filter, at, CATALOGUE_ENTRIES_MAX);
    if (!ImGui::BeginTable("catalogue", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY)) return;
    ImGui::TableSetupColumn("Picture", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("0").x * PICTURE_CHARS);   // pictures arrive later
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Version", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Licence", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("0").x * (SDL_strlen(mod_ini_licence_label("LicenseRef-third-party")) + 1));   // read whole (text_elided counts in "0"s): it is a warning
    ImGui::TableSetupColumn("Author", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Needs a newer game").x);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (int i = 0; i < count; ++i) entry_row(m, at[i]);
    ImGui::EndTable();
}

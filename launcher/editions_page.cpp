// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/export_popup.h"
#include "editions_page.h"

#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

#include <stdio.h>

namespace {

const float LIST_CHARS = 20.0f;
const char *const TAB_NAMES[CONTENT_TABS] = { "Cars", "Tracks", "Tweaks", "Tournaments" };
const char *const TAB_PROBES[CONTENT_TABS] = { "tab_cars", "tab_tracks", "tab_tweaks", "tab_tournaments" };

char g_name[EDITION_NAME_MAX + 1];

bool button(const char *label, const char *probe, bool enabled, const char *why_not)
{
    if (!enabled) ImGui::BeginDisabled();
    const bool pressed = ImGui::Button(label);
    ui_probe(probe);
    if (!enabled) {
        ImGui::EndDisabled();
        why_disabled(why_not);
    }
    return pressed;
}

void rename_popup(EditionsModel *m)
{
    if (!ImGui::BeginPopupModal("Rename edition", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    const bool entered = ImGui::InputText("##name", g_name, sizeof g_name,
                                          ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    ui_probe("name_field");
    const bool ok = ImGui::Button("Rename");
    ui_probe("name_ok");
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (ok || entered) {
        editions_model_rename(m, g_name);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void delete_popup(EditionsModel *m)
{
    if (!ImGui::BeginPopupModal("Delete edition", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::Text("Delete \"%s\"? This cannot be undone.", m->list[m->selected].name);
    const bool ok = ImGui::Button("Delete");
    ui_probe("delete_ok");
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (ok) {
        editions_model_delete(m);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void edition_list(EditionsModel *m)
{
    ImGui::BeginChild("editions", ImVec2(ImGui::CalcTextSize("0").x * LIST_CHARS, 0), ImGuiChildFlags_Borders);
    for (int i = 0; i < m->count; ++i) {
        char label[EDITION_NAME_MAX + 32], probe[24];
        snprintf(label, sizeof label, "%s##%d", m->list[i].name, i);
        snprintf(probe, sizeof probe, "edition%d", i);
        if (ImGui::Selectable(label, m->selected == i)) editions_model_select(m, i);
        ui_probe(probe);
    }
    ImGui::Separator();
    const bool own = m->selected > 0;
    if (button("New", "ed_new", true, "")) editions_model_new(m);
    if (button("Duplicate", "ed_duplicate", true, "")) editions_model_duplicate(m);
    if (button("Rename...", "ed_rename", own, "The standard edition cannot be renamed.")) {
        snprintf(g_name, sizeof g_name, "%.*s", EDITION_NAME_MAX, m->list[m->selected].name);
        ImGui::OpenPopup("Rename edition");
    }
    if (button("Delete...", "ed_delete", own, "The standard edition cannot be deleted.")) ImGui::OpenPopup("Delete edition");
    if (button("Make a mod...", "ed_mod", own, "The standard edition is the game itself: duplicate it first.")) export_popup_open(m->list[m->selected].id);
    rename_popup(m);
    delete_popup(m);
    const char *id, *version, *author;
    if (export_popup(&id, &version, &author)) editions_model_export(m, id, version, author);
    ImGui::EndChild();
}

/* what follows a row's name: "(game)", the mod's version, "(missing)" or "(removed)" */
void row_note(const ContentRow &r)
{
    if (r.kind == CONTENT_ROW_GAME) ImGui::TextDisabled("game");
    else if (r.kind == CONTENT_ROW_MOD) ImGui::TextDisabled("mod %s", r.version);
    else if (r.kind == CONTENT_ROW_MISSING) ImGui::TextDisabled("missing");
    else if (r.kind == CONTENT_ROW_REMOVED) ImGui::TextDisabled("removed");
}

/* the rows are rebuilt by every change, so one change ends the frame's loop */
void rows(EditionsModel *m, char *picked, const char *shown)
{
    if (m->rows.count == 0) {
        ImGui::TextDisabled("Nothing to choose here yet.");
        return;
    }
    const bool locked = m->rows.locked != 0;
    ImGui::BeginDisabled(locked);
    /* two bits of three, so ImGui draws the mixed state: some on, not all */
    const int state = locked ? CONTENT_ALL_ON : content_rows_all(&m->rows);   /* locked: every row shown is on */
    int bits = state == CONTENT_ALL_ON ? 3 : state == CONTENT_ALL_MIXED ? 1 : 0;
    const bool take_all = ImGui::CheckboxFlags("All", &bits, 3);
    ui_probe("rows_all");
    ImGui::EndDisabled();
    if (take_all) {
        editions_model_switch_all(m);
        return;
    }
    ImGui::BeginChild("rows", ImVec2(0, -ImGui::GetTextLineHeightWithSpacing()));
    int toggled = -1, moved = -1, step = 0;
    if (ImGui::BeginTable("table", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("on");
        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("kind");
        ImGui::TableSetupColumn("order");
        for (int i = 0; i < m->rows.count; ++i) {
            const ContentRow &r = m->rows.row[i];
            char probe[24];
            ImGui::PushID(i);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            bool on = r.on != 0;
            ImGui::BeginDisabled(!r.switchable);
            if (ImGui::Checkbox("##on", &on)) toggled = i;
            snprintf(probe, sizeof probe, "row%d", i);
            ui_probe(probe);
            ImGui::EndDisabled();
            ImGui::TableNextColumn();
            /* a tournament is no mod: nothing to show on the side */
            if (ImGui::Selectable("##pick", SDL_strcmp(shown, r.id) == 0, ImGuiSelectableFlags_AllowOverlap, ImVec2(0, ImGui::GetFrameHeight())) &&
                m->tab != CONTENT_TOURNAMENTS)
                SDL_strlcpy(picked, r.id, MOD_INI_ID_MAX + 1);
            snprintf(probe, sizeof probe, "pick%d", i);
            ui_probe(probe);
            ImGui::SameLine(0, 0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(r.name);
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            row_note(r);
            ImGui::TableNextColumn();
            if (m->tab == CONTENT_TOURNAMENTS) {   /* the game's order: no arrows */
                ImGui::PopID();
                continue;
            }
            ImGui::BeginDisabled(!r.movable);
            if (ImGui::ArrowButton("up", ImGuiDir_Up)) moved = i, step = -1;
            snprintf(probe, sizeof probe, "row_up%d", i);
            ui_probe(probe);
            ImGui::SameLine();
            if (ImGui::ArrowButton("down", ImGuiDir_Down)) moved = i, step = 1;
            snprintf(probe, sizeof probe, "row_down%d", i);
            ui_probe(probe);
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
    if (toggled >= 0) editions_model_switch(m, toggled);
    else if (moved >= 0) editions_model_move(m, moved, step);
}

void edition_content(EditionsModel *m, char *picked, const char *shown, float right)
{
    ImGui::BeginChild("edition", ImVec2(-right, 0));
    if (m->selected == 0) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("The standard edition cannot be changed. Duplicate it to make your own.");
        ImGui::PopStyleColor();
    }
    if (ImGui::BeginTabBar("tabs")) {
        for (int tab = 0; tab < CONTENT_TABS; ++tab) {
            const bool open = ImGui::BeginTabItem(TAB_NAMES[tab], nullptr, m->open_tab == tab + 1 ? ImGuiTabItemFlags_SetSelected : 0);
            ui_probe(TAB_PROBES[tab]);
            if (!open) continue;
            if (m->open_tab == 0 && m->tab != tab) editions_model_tab(m, tab);
            rows(m, picked, shown);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
        m->open_tab = 0;   /* SetSelected takes effect on the next frame */
    }
    export_popup_done(m->made);
    if (m->why[0] != '\0') ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", m->why);
    ImGui::EndChild();
}

}   // namespace

void editions_page(EditionsModel *m, char picked[MOD_INI_ID_MAX + 1], const char *shown, float right)
{
    edition_list(m);
    ImGui::SameLine();
    edition_content(m, picked, shown, right);
}

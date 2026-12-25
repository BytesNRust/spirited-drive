// SPDX-License-Identifier: GPL-3.0-or-later
#include "tournaments_page.h"

#include "imgui.h"
#include "ui_probe.h"

extern "C" {
#include "formats/stock_content.h"
#include "game/sys/tournament_file.h"
}

#include <stdio.h>

namespace {

const float LIST_CHARS = 18.0f;
const int CD_CARS = 8, CD_TRACKS = 9;
const char *const TIMES[] = { "Day", "Dawn", "Dusk", "Night" };
const char *const WEATHERS[] = { "Clear", "Fog", "Rain", "Storm" };

char g_name[TOURNAMENT_NAME_MAX + 1];
bool g_locked;   /* ours: its values and controls are shaded, its labels stay as ever */

bool button(const char *label, const char *probe, bool enabled = true)
{
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::Button(label);
    ui_probe(probe);
    ImGui::EndDisabled();
    return pressed;
}

bool check(const char *label, const char *probe, int n, bool on)
{
    char name[24];
    snprintf(name, sizeof name, "%s%d", probe, n);
    ImGui::BeginDisabled(g_locked);
    ImGui::PushID(name);   /* a locked one's box has no label of its own */
    const bool pressed = ImGui::Checkbox(g_locked ? "##locked" : label, &on);
    ui_probe(name);
    ImGui::PopID();
    ImGui::EndDisabled();
    if (g_locked) {
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::TextUnformatted(label);
    }
    return pressed;
}

bool small(const char *label, const char *probe, int n)
{
    char name[24];
    snprintf(name, sizeof name, "%s%d", probe, n);
    ImGui::BeginDisabled(g_locked);
    const bool pressed = ImGui::Button(label);
    ui_probe(name);
    ImGui::EndDisabled();
    return pressed;
}

void rename_popup(TournamentsModel *m)
{
    if (!ImGui::BeginPopupModal("Rename tournament", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    const bool entered = ImGui::InputText("##name", g_name, sizeof g_name,
                                          ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    ui_probe("name_field");
    const bool ok = button("Rename", "name_ok");
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (ok || entered) {
        tournaments_model_rename(m, g_name);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void delete_popup(TournamentsModel *m)
{
    if (!ImGui::BeginPopupModal("Delete tournament", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::Text("Delete \"%s\"? This cannot be undone.", m->list[m->selected].name);
    const bool ok = button("Delete", "delete_ok");
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (ok) {
        tournaments_model_delete(m);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void list(TournamentsModel *m)
{
    ImGui::BeginChild("tournaments", ImVec2(ImGui::CalcTextSize("0").x * LIST_CHARS, 0), ImGuiChildFlags_Borders);
    for (int i = 0; i < m->count; ++i) {
        char label[sizeof m->list[0].name + 16], probe[24];
        snprintf(label, sizeof label, "%s##%d", m->list[i].name, i);
        snprintf(probe, sizeof probe, "tourn%d", i);
        if (ImGui::Selectable(label, m->selected == i)) tournaments_model_select(m, i);
        ui_probe(probe);
    }
    ImGui::Separator();
    const bool own = !m->list[m->selected].ours;
    if (button("New", "tn_new")) tournaments_model_new(m);
    if (button("Duplicate", "tn_duplicate")) tournaments_model_duplicate(m);
    if (button("Rename...", "tn_rename", own)) {
        snprintf(g_name, sizeof g_name, "%.*s", TOURNAMENT_NAME_MAX, m->list[m->selected].name);
        ImGui::OpenPopup("Rename tournament");
    }
    if (button("Delete...", "tn_delete", own)) ImGui::OpenPopup("Delete tournament");
    rename_popup(m);
    delete_popup(m);
    ImGui::EndChild();
}

/* one change ends the frame's loop: the races move under it */
void race_row(TournamentsModel *m, int track, int race)
{
    ImGui::PushID(track);
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    if (check(stock_track_name(track), "trk", track, race >= 0)) tournaments_model_track(m, track);
    if (race < 0 || race >= m->tournament.races) {
        ImGui::PopID();
        return;
    }
    const TournamentRace r = m->tournament.race[race];
    ImGui::TableNextColumn();
    if (small(TIMES[r.time], "time", race)) tournaments_model_time(m, race, 1);
    ImGui::TableNextColumn();
    ImGui::PushID("weather");
    if (small(WEATHERS[r.weather], "weather", race)) tournaments_model_weather(m, race, 1);
    ImGui::PopID();
    ImGui::TableNextColumn();
    const int laps = tournament_race_laps(&r);
    if (laps > 0) {
        if (small("-", "laps_down", race)) tournaments_model_laps(m, race, -1);
        ImGui::SameLine();
        ImGui::BeginDisabled(g_locked);
        ImGui::Text("%d laps", laps);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (small("+", "laps_up", race)) tournaments_model_laps(m, race, 1);
    }
    ImGui::TableNextColumn();
    if (check("Mirror", "mirror", race, r.mirror != 0)) tournaments_model_variant(m, race, TOURNAMENTS_MIRROR);
    ImGui::SameLine();
    if (check("Reverse", "reverse", race, r.reverse != 0)) tournaments_model_variant(m, race, TOURNAMENTS_REVERSE);
    ImGui::SameLine();
    if (check("Rally", "rally", race, r.rally != 0)) tournaments_model_variant(m, race, TOURNAMENTS_RALLY);
    ImGui::TableNextColumn();
    ImGui::BeginDisabled(g_locked);
    char probe[24];
    snprintf(probe, sizeof probe, "race_up%d", race);
    if (ImGui::ArrowButton("up", ImGuiDir_Up)) tournaments_model_move(m, race, -1);
    ui_probe(probe);
    ImGui::SameLine();
    snprintf(probe, sizeof probe, "race_down%d", race);
    if (ImGui::ArrowButton("down", ImGuiDir_Down)) tournaments_model_move(m, race, 1);
    ui_probe(probe);
    ImGui::EndDisabled();
    ImGui::PopID();
}

/* the raced tracks first, in the races' order, then the others */
void races(TournamentsModel *m)
{
    int order[CD_TRACKS], of[CD_TRACKS], n = 0;
    for (int race = 0; race < m->tournament.races && n < CD_TRACKS; ++race)
        for (int t = 0; t < CD_TRACKS; ++t)
            if (tournaments_model_race_of(m, t) == race) order[n] = t, of[n] = race, ++n;
    for (int t = 0; t < CD_TRACKS; ++t)
        if (tournaments_model_race_of(m, t) < 0) order[n] = t, of[n] = -1, ++n;
    if (!ImGui::BeginTable("races", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollX)) return;
    const int revision = m->revision;
    for (int i = 0; i < n && revision == m->revision; ++i) race_row(m, order[i], of[i]);
    ImGui::EndTable();
}

/* the car's facts beside its box, ours (stock_car_facts): an invented car has none */
void cars(TournamentsModel *m)
{
    if (!ImGui::BeginTable("cars", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) return;
    static const char *const COLUMNS[] = { "Car", "Year", "Country", "Category" };
    for (const char *column : COLUMNS) ImGui::TableSetupColumn(column);
    ImGui::TableHeadersRow();
    for (int i = 0; i <= CD_CARS; ++i) {
        const int car = i < CD_CARS ? i : STOCK_CAR_WARRIOR;
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        if (check(stock_car_name(car), "car", car, tournaments_model_car_on(m, car) != 0)) tournaments_model_car(m, car);
        const StockCarFacts *f = stock_car_facts(car);
        if (f == nullptr) continue;
        ImGui::TableNextColumn();
        ImGui::Text("%d", f->year);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(f->country);
        ImGui::TableNextColumn();
        ImGui::Text("%c%s", f->category[0] - 'a' + 'A', f->category + 1);
    }
    ImGui::EndTable();
}

void rule(TournamentsModel *m, TournamentsRule which, const char *name, const char *value)
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(name);
    ImGui::SameLine(ImGui::CalcTextSize("0").x * 14.0f);
    ImGui::PushID(static_cast<int>(which));
    if (small(value, "rule", static_cast<int>(which))) tournaments_model_rule(m, which);
    ImGui::PopID();
}

void rules(TournamentsModel *m)
{
    const TournamentIni &t = m->tournament;
    rule(m, TOURNAMENTS_ORDER, "Order", t.order_fixed ? "Fixed" : "Free");
    rule(m, TOURNAMENTS_CAR_CHANGE, "Car change", t.car_locked ? "Locked" : "Free");
    rule(m, TOURNAMENTS_CONDITIONS, "Conditions", t.conditions_free ? "Free" : "Fixed");
}

void content(TournamentsModel *m)
{
    static const struct { const char *name, *probe; void (*draw)(TournamentsModel *); } TABS[] = {
        { "Races", "tn_tab_races", races }, { "Cars", "tn_tab_cars", cars }, { "Rules", "tn_tab_rules", rules },
    };
    ImGui::BeginChild("tournament");
    if (ImGui::BeginTabBar("tabs")) {
        for (const auto &tab : TABS) {
            const bool open = ImGui::BeginTabItem(tab.name);
            ui_probe(tab.probe);
            if (!open) continue;
            g_locked = m->list[m->selected].ours || m->tournament.races == 0;
            tab.draw(m);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    if (m->why[0] != '\0') ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", m->why);
    ImGui::EndChild();
}

}   // namespace

void tournaments_page(TournamentsModel *m)
{
    list(m);
    ImGui::SameLine();
    content(m);
}

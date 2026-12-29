// The Track light window's Rows list: the light of each node of the road, point by point (light_track_panel.cpp shows it).
#include "panels.h"
#include "light_track_ui.h"

#include "help_marker.h"
#include "light_strip_bar.h"
#include "table_fit.h"
#include "ui_probe.h"
#include <imgui_internal.h>   // GetActiveID
#include "light_strip.h"
extern "C" {
#include "light_rows.h"
}

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace lt;

namespace {

// ---- Rows ---------------------------------------------------------------------------------------------------------------------------------------------------------------------

// the grid's columns are the points of the row as the strip bar draws them, left to right
constexpr int ROW_ORDER[LT_POINTS] = { 10, 9, 8, 7, 6, 0, 1, 2, 3, 4, 5 };
constexpr const char *ROW_LABEL[LT_POINTS] = { "10", "9", "8", "7", "6", "C", "1", "2", "3", "4", "5" };
constexpr int ROWS_LEAST = 8, ROWS_NEXT = 3;

// the values in force at a node: its `rows` line, else what the game made
void row_values(const LightTrack &f, int time, unsigned node, const unsigned char *made, unsigned char out[LT_POINTS])
{
    LightTrackRows r;
    const int line = light_rows_line(&f, time, node);
    if (line >= 0 && light_track_get_rows(&f, time, line, &r)) memcpy(out, r.value, LT_POINTS);
    else memcpy(out, made, LT_POINTS);
}

void rows_node(App *a, unsigned node, const char *made_track, char letter)
{
    LightTrack &f = file_of(a);
    const int time = time_of(a);
    const unsigned char *made = light_photo_made_rows(&a->light.photo, made_track, letter, node);
    if (made == nullptr) {   // past what the photo's run dumped: the line keeps its place in the list
        ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().CellPadding.y);
        ImGui::TableNextColumn();
        ImGui::Text("%u", node);
        return;
    }
    char why[LT_WHY];
    const bool set = light_rows_line(&f, time, node) >= 0;
    unsigned char value[LT_POINTS];
    row_values(f, time, node, made, value);
    ImGui::TableNextRow();
    if (node == static_cast<unsigned>(a->light.node)) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImGuiCol_HeaderActive, 0.6f));
    ImGui::PushID(static_cast<int>(node));
    { char scope[24]; snprintf(scope, sizeof scope, "rows%u", node); ui_probe_scope(scope); }
    ImGui::TableNextColumn();
    char label[16];
    snprintf(label, sizeof label, "%u", node);
    if (ImGui::Selectable(label, node == static_cast<unsigned>(a->light.node))) app_light_set_node(a, static_cast<long>(node));
    ui_probe("node");
    for (int c = 0; c < LT_POINTS; ++c) {
        const int point = ROW_ORDER[c];
        int v = value[point];
        const bool differs = set && value[point] != made[point];
        ImGui::TableNextColumn();
        ImGui::PushID(point);
        if (differs) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.75f, 0.2f, 1.0f));
        ImGui::SetNextItemWidth(table_fit_cell());
        const bool changed = ImGui::DragInt("##v", &v, 1.0f, 0, 255, "%d", ImGuiSliderFlags_AlwaysClamp);
        if (differs) {
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("Made value: %u", made[point]);
        }
        char probe[8];
        snprintf(probe, sizeof probe, "c%d", point);
        ui_probe(probe);
        ImGui::PopID();
        if (!changed) continue;
        if (light_rows_set_value(&f, time, node, point, non_negative(v), made, why, sizeof why)) edited(a);
        else refused(a, why);
    }
    ImGui::TableNextColumn();
    if (set) {
        if (ImGui::SmallButton("x")) {
            if (light_rows_revert(&f, time, node, why, sizeof why) >= 0) edited(a);
            else refused(a, why);
        }
        ImGui::SetItemTooltip("Revert: take off every rows line over this node");
        ui_probe("revert");
    }
    ui_probe_scope("");
    ImGui::PopID();
}

// below the grid, for the node in focus: its line to another time, and its values over the nodes after it
void rows_copy(App *a, unsigned node, const unsigned char *made)
{
    LightTrack &f = file_of(a);
    const int time = time_of(a);
    const int line = light_rows_line(&f, time, node);
    char scope[24];
    snprintf(scope, sizeof scope, "rows%u", node);
    ui_probe_scope(scope);
    if (line >= 0) copy_menu(a, LT_ROWS, line);
    else {
        ImGui::BeginDisabled();
        ImGui::SmallButton("Copy to...");
        ui_probe("copy");
        ImGui::EndDisabled();
        why_disabled("This node has no line of its own");
    }
    ui_probe_scope("");
    ImGui::SameLine();
    const unsigned last = last_node(a);
    if (a->light.rows_next < 1) a->light.rows_next = ROWS_NEXT;
    ImGui::BeginDisabled(node >= last);
    const bool copy = ImGui::Button("Copy to the next");
    ui_probe("rows_next");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(60.0f);
    ImGui::InputInt("nodes##next", &a->light.rows_next, 0, 0);
    if (!copy) return;
    LightTrackRows r;
    r.from = node + 1;
    const unsigned more = non_negative(a->light.rows_next);
    r.to = more > last - node ? last : node + more;
    row_values(f, time, node, made, r.value);
    char why[LT_WHY];
    if (light_track_set_rows(&f, time, -1, &r, why, sizeof why)) edited(a);
    else refused(a, why);
}

// every node of the road in a list as tall as the tab has room for; only the rows in view are drawn
void rows_list(App *a, const char *made_track, char letter)
{
    static FitColumn cols[LT_POINTS + 2];
    cols[0] = { "Node", 34.0f };
    for (int c = 0; c < LT_POINTS; ++c) cols[1 + c] = { ROW_LABEL[c], 24.0f };
    cols[LT_POINTS + 1] = { "", 16.0f };
    const ImGuiStyle &style = ImGui::GetStyle();
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(1.0f, style.CellPadding.y));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(1.0f, style.FramePadding.y));
    const float row_h = ImGui::GetFrameHeight() + 2.0f * style.CellPadding.y;
    const float head_h = ImGui::GetTextLineHeight() + 2.0f * style.CellPadding.y;
    const float around = head_h + style.ScrollbarSize + 2.0f;
    const float under = ImGui::GetFrameHeightWithSpacing() + style.WindowPadding.y;   // Copy to the next
    const float least = row_h * ROWS_LEAST + around;
    // what is left of the tab: the list scrolls by itself and a taller window shows more rows
    float height = ImGui::GetContentRegionAvail().y - under;
    if (height < least) height = least;
    const unsigned last = last_node(a);
    const float all = row_h * static_cast<float>(last + 1) + around;
    if (height > all) height = all;
    if (table_fit_begin("##rows", cols, LT_POINTS + 2, height, true)) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        ui_probe("rows_head");   // the last column's header
        const unsigned node = static_cast<unsigned>(a->light.node);
        if (a->light.rows_at != a->light.node + 1) {   // the list opens, or the photo moved: its node in view, in the middle when it was not
            const float view = height - around, top = row_h * static_cast<float>(node), scroll = ImGui::GetScrollY();
            if (a->light.rows_at == 0 || top < scroll || top + row_h > scroll + view) ImGui::SetScrollY(top > (view - row_h) * 0.5f ? top - (view - row_h) * 0.5f : 0.0f);
            a->light.rows_at = a->light.node + 1;
        }
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(last + 1), row_h);
        while (clipper.Step())
        for (int n = clipper.DisplayStart; n < clipper.DisplayEnd; ++n) rows_node(a, static_cast<unsigned>(n), made_track, letter);
        table_fit_end();
        ui_probe("rows_table");
    }
    ImGui::PopStyleVar(2);
}

}   // namespace

void lt::rows_rows(App *a)
{
    help_marker("Rows: the light of each point of the road, node by node, 0 to 255, as the game makes it (C is the centre point, then the points out to each side). Drag a value, or "
                "double click to type it: the node then has a line of its own that replaces the made row. A value not as made is coloured; x takes the line off. The list has every node "
                "of the road and opens at the photo's one, which is marked; any node is edited where it is. Click a node's number to move the photo there.");
    const char letter = light_ui_time_letter(a->light.time);
    const char *track = a->light.session.track;
    const unsigned node = static_cast<unsigned>(a->light.node);
    if (light_photo_made_rows(&a->light.photo, track, letter, node) == nullptr) {
        ImGui::TextDisabled(app_live_retouch(a) ? "No values of this time yet: start the Live view." : "No photo of this time yet.");
        return;
    }
    rows_list(a, track, letter);
    rows_copy(a, static_cast<unsigned>(a->light.node), light_photo_made_rows(&a->light.photo, track, letter, static_cast<unsigned>(a->light.node)));
}


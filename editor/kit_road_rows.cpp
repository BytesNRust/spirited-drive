// What is typed for the picked stretch of a whole track's road: its ground, edges, pictures and shape.
#include "kit_panel_internal.h"
extern "C" {
#include "formats/road_reshape.h"
#include "kit_reshape.h"
}
#include "help_marker.h"
#include "panels.h"
#include "ui_probe.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace kit_ui {

// a number for all the picked stretch, the first node's shown until one is typed: a distance in metres, or a whole number
void stretch_value(App *a, const KitPlan &p, KitRoadField f, float width, const char *probe = nullptr)
{
    static float typed;
    static ImGuiID editing;
    const bool distance = f < KIT_ROAD_LEFT_LANES;
    const double unit = distance ? KIT_ROAD_UNIT : 1;
    ImGui::PushID(f);
    float now = (float)(p.field[f][a->kit_from] * unit);
    if (editing == ImGui::GetID("##v")) now = typed;
    ImGui::SetNextItemWidth(width);
    ImGui::InputFloat("##v", &now, 0, 0, distance ? "%.3f" : "%.0f");
    static const char *const PROBE[KIT_ROAD_TEXTURE] = { "kit_road_left_wall", "kit_road_right_wall", "kit_road_left_shoulder", "kit_road_right_shoulder",
                                                        "kit_road_left_lanes", "kit_road_right_lanes", "kit_road_left_kind", "kit_road_right_kind",
                                                        "kit_road_left_ground", "kit_road_right_ground", "kit_road_property",
                                                        "kit_road_left_fence", "kit_road_right_fence", "kit_road_low_fence", "kit_road_fence_picture",
                                                        "kit_road_speed_limit", "kit_road_chase_speed", "kit_road_speed_cap" };
    ui_probe(probe != nullptr ? probe : PROBE[f]);
    if (ImGui::IsItemActive()) editing = ImGui::GetID("##v"), typed = now;
    if (ImGui::IsItemDeactivatedAfterEdit())
        app_kit_road_set(a, f, (int)std::lround(std::min(std::max((double)now, 0.0), kit_road_max(f) * unit) / unit));
    if (ImGui::IsItemDeactivated()) editing = 0;
    ImGui::PopID();
}

// the picture of one strip of the picked stretch, by its name ("37B"), the first segment's shown until one is typed
void texture_value(App *a, const KitPlan &p, int strip, float width)
{
    static char typed[8];
    static ImGuiID editing;
    const KitRoadField f = (KitRoadField)(KIT_ROAD_TEXTURE + strip);
    ImGui::PushID(f);
    char now[8], label[16], probe[32];
    kit_road_texture_name(p.field[f][a->kit_from], now, sizeof now);
    if (editing == ImGui::GetID("##v")) std::memcpy(now, typed, sizeof now);
    std::snprintf(label, sizeof label, "%s %d", strip < 5 ? "Right" : "Left", strip % 5 + 1);
    std::snprintf(probe, sizeof probe, "kit_road_texture_%s%d", strip < 5 ? "right" : "left", strip % 5 + 1);
    ImGui::SetNextItemWidth(width);
    ImGui::InputText("##v", now, sizeof now, ImGuiInputTextFlags_AutoSelectAll);
    ui_probe(probe);
    if (ImGui::IsItemActive()) editing = ImGui::GetID("##v"), std::memcpy(typed, now, sizeof typed);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        const int value = kit_road_texture_value(now);
        if (value >= 0) app_kit_road_set(a, f, value);
        else std::snprintf(a->status, sizeof a->status, "road: \"%s\" names no picture: a group 0 to 47 and a letter A, B or C", now);
    }
    if (ImGui::IsItemDeactivated()) editing = 0;
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    ImGui::PopID();
}

// the pictures of the terrain strips: shut at first, the plan keeps the room
void texture_rows(App *a, const KitPlan &p, float width)
{
    const bool open = ImGui::CollapsingHeader("Textures of the picked stretch");
    ui_probe("kit_road_textures");
    if (!open) return;
    ImGui::TextUnformatted("Strips from the road's centre outward.");
    ImGui::SameLine();
    help_marker("A picture's name is its group and letter: 37B is picture B of group c37 in the Pictures window. Pictures belong to segments of 4 nodes: a pick changes "
                "every segment it touches.");
    for (int s = 0; s < KIT_ROAD_STRIPS; ++s) {
        if (s % 5 != 0) ImGui::SameLine();
        texture_value(a, p, s, width);
    }
}

// the ground across the road at the stretch's first node: a point picked in the drawing, raised for the whole stretch
void terrain_rows(App *a, const KitPlan &p)
{
    const bool open = ImGui::CollapsingHeader("Terrain of the picked stretch");
    ui_probe("kit_road_terrain");
    if (!open) return;
    if (a->kit_point < 1 || a->kit_point >= KIT_ROAD_POINTS) a->kit_point = 1;
    const KitRoadPoint *point = p.profile[a->kit_from];
    const ImVec2 size(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 8), origin = ImGui::GetCursorScreenPos();
    if (size.x < 1) return;
    double reach = 1, low = point[0].height, high = point[0].height;
    for (int i = 0; i < KIT_ROAD_POINTS; ++i)
        reach = std::max(reach, std::fabs(point[i].side)), low = std::min(low, point[i].height), high = std::max(high, point[i].height);
    const double middle = (low + high) / 2, tall = std::max(high - low, 4.0);   // flat ground stays flat
    const float margin = 8;
    ImVec2 at[KIT_ROAD_POINTS];
    for (int i = 0; i < KIT_ROAD_POINTS; ++i)
        at[i] = ImVec2(origin.x + size.x / 2 + (float)(point[i].side / reach) * (size.x / 2 - margin),
                       origin.y + size.y / 2 - (float)((point[i].height - middle) / tall) * (size.y - 2 * margin));
    ImGui::InvisibleButton("kit_terrain", size);
    if (ImGui::IsItemClicked()) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        double near = 0;
        for (int i = 1; i < KIT_ROAD_POINTS; ++i) {
            const double d = std::hypot(at[i].x - mouse.x, at[i].y - mouse.y);
            if (i == 1 || d < near) near = d, a->kit_point = i;
        }
    }
    ImDrawList *list = ImGui::GetWindowDrawList();
    list->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), PLAN_BACKGROUND);
    for (int side = 1; side <= 6; side += 5)
        for (int i = side; i < side + 5; ++i) list->AddLine(at[i == side ? 0 : i - 1], at[i], PLAN_ROAD, 2);
    for (int i = 0; i < KIT_ROAD_POINTS; ++i) {
        list->AddCircleFilled(at[i], i == a->kit_point ? 6.0f : 3.0f, i == a->kit_point ? PLAN_PICKED : PLAN_EDGE);
        if (i == 0) continue;
        char probe[32];
        std::snprintf(probe, sizeof probe, "kit_terrain_%s%d", i <= 5 ? "right" : "left", (i - 1) % 5 + 1);
        ui_probe_rect(probe, at[i].x - 4, at[i].y - 4, 8, 8);
    }
    list->AddText(ImVec2(origin.x + 8, origin.y + 4), PLAN_EDGE, "Left");
    list->AddText(ImVec2(origin.x + size.x - ImGui::CalcTextSize("Right").x - 8, origin.y + 4), PLAN_EDGE, "Right");
    static float typed;
    float by = typed;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5);
    ImGui::InputFloat("##raise", &by, 0, 0, "%.2f");
    ui_probe("kit_road_raise");   // the label apart: a probe's click goes to its middle
    if (ImGui::IsItemActive()) typed = by;
    if (ImGui::IsItemDeactivatedAfterEdit() && by != 0) app_kit_road_raise(a, by);
    if (ImGui::IsItemDeactivated()) typed = 0;
    ImGui::SameLine();
    ImGui::TextUnformatted("Raise by (m)");
    ImGui::SameLine();
    const bool smooth = ImGui::Button("Smooth along");
    ui_probe("kit_road_smooth");
    if (smooth) app_kit_road_smooth(a);
    ImGui::SameLine();
    ImGui::Text("Point %s %d: %.1f m from the middle, %+.2f m from the road", a->kit_point <= 5 ? "right" : "left", (a->kit_point - 1) % 5 + 1,
                std::fabs(point[a->kit_point].side), point[a->kit_point].height - point[0].height);
    ImGui::SameLine();
    help_marker("The ground across the road at the stretch's first node, heights drawn larger than widths. A raise goes to the picked point of every node of the stretch; "
                "the other points stay where they are. Smooth along evens the picked point out over the stretch (3 nodes or more, the ends stay): each node takes the mean of itself and its neighbours, again with each click. The car drives at the road's own height: a raised point under the road is picture only.");
}

// the picked stretch of the road: its node numbers, and what is typed for all of it
// the picked stretch's ends, typed
void stretch_ends(App *a, const KitPlan &p, float width)
{
    ImGui::SetNextItemWidth(width);
    ImGui::InputInt("From node", &a->kit_from, 0, 0);
    ui_probe("kit_road_from");
    if (ImGui::IsItemDeactivatedAfterEdit()) a->kit_to = std::max(a->kit_to, a->kit_from);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width);
    ImGui::InputInt("to", &a->kit_to, 0, 0);
    ui_probe("kit_road_to");
    a->kit_from = std::min(std::max(a->kit_from, 0), p.nodes - 1);
    a->kit_to = std::min(std::max(a->kit_to, a->kit_from), p.nodes - 1);
}

void drive_button(App *a)
{
    if (car_race_busy(&a->race)) {
        if (ImGui::Button("Stop drive")) app_race_stop(a);
        ui_probe("kit_road_drive_stop");
    } else {
        ImGui::BeginDisabled(app_install_busy(a) != 0);
        if (ImGui::Button("Drive from here")) app_kit_drive_here(a);
        ui_probe("kit_road_drive");
        ImGui::EndDisabled();
    }
}

// the Layout step's: the stretch's road width typed, the first node's shown until then
void stretch_width(App *a, const KitPlan &p, float width)
{
    static float typed;
    static bool typing;
    float now = typing ? typed : p.width[a->kit_from];
    ImGui::SetNextItemWidth(width);
    ImGui::InputFloat("##road_width", &now, 0, 0, "%.2f", ImGuiInputTextFlags_AutoSelectAll);
    ui_probe("kit_road_width");
    typing = ImGui::IsItemActive();
    if (typing) typed = now;
    if (ImGui::IsItemDeactivatedAfterEdit()) app_kit_road_width(a, std::min(std::max((double)now, 2.0), 30.0));
    ImGui::SameLine();
    ImGui::TextUnformatted("Road width (m)");
    if (ImGui::Button("Whole road")) a->kit_from = 0, a->kit_to = p.nodes - 1;
    ui_probe("kit_road_whole");
    ImGui::SameLine();
    help_marker("The tarmac's width, edge to edge, of every node of the picked stretch: the road eases into it over a few nodes on each side. Whole road picks all of it. "
                "The walls, shoulders and objects beside the road move with its edge. A point's width (above) widens or narrows the road there on top of it.");
}

// the Layout step's: Repeat, Cut and taking them away
void splice_buttons(App *a, const KitPlan &p)
{
    ImGui::BeginDisabled(p.circuit != 0);   // a circuit's ring is a power of two segments
    if (ImGui::Button("Repeat stretch")) app_kit_reshape_splice(a, 1);
    ui_probe("kit_road_repeat");
    ImGui::SameLine();
    if (ImGui::Button("Cut stretch")) app_kit_reshape_splice(a, -1);
    ui_probe("kit_road_cut");
    ImGui::EndDisabled();
    bool spliced = false;
    for (int i = 0; i < p.splices; ++i) spliced = spliced || kit_reshape_touches(&p.splice[i], a->kit_from, a->kit_to) != 0;
    if (spliced) {
        if (ImGui::Button("Take cut or repeat away")) app_kit_reshape_splice(a, 0);
        ui_probe("kit_road_unsplice");
    }
    if (p.circuit != 0) ImGui::TextDisabled("A circuit's road cannot be cut or lengthened.");
    if (p.splices > 0 || p.redraws > 0) ImGui::Text("Built road  %d nodes (%d before cuts and repeats)", p.built_nodes, p.nodes);
}

// the Layout step's: the picked stretch drawn anew through points clicked on the plan, asked first
void redraw_buttons(App *a, const KitPlan &p)
{
    if (a->kit_drawing && a->kit_draw_stage != p.stage) a->kit_drawing = 0;
    if (!a->kit_drawing) {
        const int first = a->kit_from / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT, last = (a->kit_to + TRI_NODES_PER_SEGMENT - 1) / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT;
        ImGui::BeginDisabled(p.circuit != 0 || last - first < ROAD_REDRAW_MIN_SEGMENTS * TRI_NODES_PER_SEGMENT || last >= p.nodes);
        if (ImGui::Button("Draw stretch anew")) a->kit_drawing = 1, a->kit_draw_count = 0, a->kit_draw_first = first, a->kit_draw_last = last, a->kit_draw_stage = p.stage;
        ui_probe("kit_redraw");
        ImGui::EndDisabled();
        ImGui::SameLine();
        help_marker("Pick a stretch of 32 nodes or more. Its two ends stay; the road between them is laid anew through the points you click on the plan.");
        bool drawn = false;
        for (int i = 0; i < p.redraws; ++i) drawn = drawn || (a->kit_from < p.redraw[i].last && a->kit_to > p.redraw[i].first);
        if (drawn) {
            if (ImGui::Button("Take new drawing away")) app_kit_redraw(a, 1);
            ui_probe("kit_redraw_remove");
        }
        return;
    }
    ImGui::TextWrapped("Nodes %d to %d: click the plan where the road should pass (%d of %d).", a->kit_draw_first, a->kit_draw_last, a->kit_draw_count, ROAD_REDRAW_POINTS_MAX);
    if (ImGui::Button("Apply")) ImGui::OpenPopup("Draw stretch anew?");
    ui_probe("kit_redraw_apply");
    ImGui::SameLine();
    ImGui::BeginDisabled(a->kit_draw_count == 0);
    if (ImGui::Button("Remove last point")) --a->kit_draw_count;
    ui_probe("kit_redraw_back");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) a->kit_drawing = 0;
    ui_probe("kit_redraw_cancel");
    if (ImGui::BeginPopupModal("Draw stretch anew?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("The road between nodes %d and %d is laid anew and changes length.", a->kit_draw_first, a->kit_draw_last);
        ImGui::TextUnformatted("The scenery and lamps inside the stretch are not kept. Undo takes it back.");
        if (ImGui::Button("Draw it")) {
            app_kit_redraw(a, 0);
            ImGui::CloseCurrentPopup();
        }
        ui_probe("kit_redraw_ok");
        ImGui::SameLine();
        if (ImGui::Button("Keep the road")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

// the picked stretch mirrored, asked first
void mirror_buttons(App *a)
{
    const KitPlan *p = a->kit_plan;
    const int first = a->kit_from / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT, last = (a->kit_to + TRI_NODES_PER_SEGMENT - 1) / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT;
    const char *why = p == nullptr || p->nodes == 0 ? "No road is loaded."
                      : p->circuit != 0 ? "A circuit's road cannot be mirrored."
                      : last - first < ROAD_REDRAW_MIN_SEGMENTS * TRI_NODES_PER_SEGMENT || last >= p->nodes ? "Pick a stretch of 32 nodes or more (Shift+click its last point)."
                      : nullptr;
    static const struct { const char *label, *probe, *tip; int how; } WAY[2] = {
        { "Mirror L/R", "kit_mirror_lr", "The stretch's bends turn the other way. The road after it goes with its end. Again takes it back.", ROAD_MIRROR_LEFT_RIGHT },
        { "Mirror F/B", "kit_mirror_fb", "The stretch's bends come in the opposite order. The road after it goes with its end. Again takes it back.", ROAD_MIRROR_FRONT_BACK },
    };
    static int asked = 0;
    for (int i = 0; i < 2; ++i) {
        if (i > 0) ImGui::SameLine();
        ImGui::BeginDisabled(why != nullptr);
        if (ImGui::Button(WAY[i].label)) asked = WAY[i].how;
        ui_probe(WAY[i].probe);
        ImGui::EndDisabled();
        why_disabled(why);
        if (why == nullptr) ImGui::SetItemTooltip("%s", WAY[i].tip);
    }
    if (asked != 0 && !ImGui::IsPopupOpen("Mirror the stretch?")) ImGui::OpenPopup("Mirror the stretch?");
    if (ImGui::BeginPopupModal("Mirror the stretch?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Nodes %d to %d are mirrored, and the road after them moves with their end.", first, last);
        ImGui::TextUnformatted("The scenery and lamps inside the stretch are not kept. Undo takes it back.");
        if (ImGui::Button("Mirror it")) {
            app_kit_mirror(a, asked);
            asked = 0;
            ImGui::CloseCurrentPopup();
        }
        ui_probe("kit_mirror_ok");
        ImGui::SameLine();
        if (ImGui::Button("Keep the road")) asked = 0, ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

// the Road profile window of a whole copy: both sides of the picked stretch, as a track from scratch has them per point; a value typed sets every node of it
void road_profile_rows(App *a, const KitPlan &p, float width)
{
    static const struct { const char *label; KitRoadField left, right; const char *probe_left, *probe_right; } SIDE[] = {
        { "Shoulder (m)", KIT_ROAD_LEFT_SHOULDER, KIT_ROAD_RIGHT_SHOULDER, "kit_profile_left_shoulder", "kit_profile_right_shoulder" },
        { "Barrier (m)", KIT_ROAD_LEFT_WALL, KIT_ROAD_RIGHT_WALL, "kit_profile_left_wall", "kit_profile_right_wall" },
        { "Barrier", KIT_ROAD_LEFT_WALL_KIND, KIT_ROAD_RIGHT_WALL_KIND, "kit_profile_left_kind", "kit_profile_right_kind" },
        { "Ground", KIT_ROAD_LEFT_GROUND, KIT_ROAD_RIGHT_GROUND, "kit_profile_left_ground", "kit_profile_right_ground" },
        { "Lanes", KIT_ROAD_LEFT_LANES, KIT_ROAD_RIGHT_LANES, "kit_profile_left_lanes", "kit_profile_right_lanes" },
        { "Fence", KIT_ROAD_LEFT_FENCE, KIT_ROAD_RIGHT_FENCE, "kit_profile_left_fence", "kit_profile_right_fence" },
    };
    ImGui::Text("Road profile, nodes %d to %d", a->kit_from, a->kit_to);
    ImGui::SameLine();
    help_marker("A value typed here is set on every node of the picked stretch. Shift+click a later point to pick up to it.");
    stretch_ends(a, p, width);
    if (ImGui::BeginTable("kit_road_profile", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("");
        ImGui::TableSetupColumn("Left");
        ImGui::TableSetupColumn("Right");
        ImGui::TableHeadersRow();
        for (const auto &row : SIDE) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(row.label);
            ImGui::TableNextColumn();
            stretch_value(a, p, row.left, width, row.probe_left);
            ImGui::TableNextColumn();
            stretch_value(a, p, row.right, width, row.probe_right);
        }
        ImGui::EndTable();
    }
    static const struct { const char *label; KitRoadField field; const char *probe; } ROAD[] = {
        { "Road property", KIT_ROAD_PROPERTY, "kit_profile_property" },
        { "Low fence", KIT_ROAD_LOW_FENCE, "kit_profile_low_fence" },
        { "Fence picture", KIT_ROAD_FENCE_PICTURE, "kit_profile_fence_picture" },
    };
    for (const auto &row : ROAD) {
        stretch_value(a, p, row.field, width, row.probe);
        ImGui::SameLine();
        ImGui::TextUnformatted(row.label);
    }
}

// the edges of the road (walls, shoulders, their kinds, the ground past them, fences): the Edges and scenery step's; the rest of the stretch is the Card's
bool edge_field(int f)
{
    return f != KIT_ROAD_LEFT_LANES && f != KIT_ROAD_RIGHT_LANES && f != KIT_ROAD_PROPERTY && f < KIT_ROAD_SPEED_LIMIT;
}

// the fields of one of the two steps, four to a line
void field_rows(App *a, const KitPlan &p, bool edges, float width)
{
    static const char *const LABEL[KIT_ROAD_TEXTURE] = { "Left wall (m)", "Right wall (m)", "Left shoulder (m)", "Right shoulder (m)", "Left lanes", "Right lanes",
                                                        "Left wall kind", "Right wall kind", "Left ground", "Right ground", "Road property",
                                                        "Left fence", "Right fence", "Low fence", "Fence picture", "Speed limit (m/s)", "Chase speed (m/s)", "Speed cap (m/s)" };
    for (int f = 0, shown = 0; f < KIT_ROAD_TEXTURE; ++f) {
        if (edge_field(f) != edges) continue;
        if (shown++ % 4 != 0) ImGui::SameLine();
        stretch_value(a, p, (KitRoadField)f, width);
        ImGui::SameLine();
        ImGui::TextUnformatted(LABEL[f]);
    }
}

void edge_rows(App *a, const KitPlan &p)
{
    const bool open = ImGui::CollapsingHeader("Edges of the picked stretch");
    ui_probe("kit_road_edges");
    if (!open) return;
    const float width = ImGui::GetFontSize() * 5;
    stretch_ends(a, p, width);
    ImGui::SameLine();
    help_marker("The nodes are the plan's; what is typed here goes to every node of the stretch. Wall kind 0 is an open wall in a crash. Ground is what is past the shoulder. "
                "A fence is of segments of 4 nodes, so a pick changes every segment it touches: 0 none or 1 there, low or tall for both sides, with one of 32 pictures. "
                "A changed road starts the track's records anew.");
    field_rows(a, p, true, width);
}

void stretch_rows(App *a, const KitPlan &p)
{
    const float width = ImGui::GetFontSize() * 5;
    stretch_ends(a, p, width);
    ImGui::SameLine();
    help_marker("Click the road in the plan to pick a node, Shift+click to stretch the pick to another. Drive from here runs a time trial from the stretch's first node, with the car of the Drive dialog. "
                "The road's shape is changed on the Layout step, and the plan keeps the road's own nodes: red is cut, violet repeated, the thin line the road that will be built. What is typed below goes to every node of the stretch. A changed road "
                "starts the track's records anew. Walls, shoulders and fences are on the Edges and scenery step.\nRoad property: 4 a roof (tunnel), "
                "5 an open wall, 7, 9, 12 and 13 closed in. The plan marks a road's own roof in brown, a tunnel of the light file in blue.\n"
                "Speeds are of segments of 4 nodes: a pick changes every segment it touches. They are the computer drivers'.");
    ImGui::SameLine();
    drive_button(a);
    if (a->kit_info.looks_like[0] != '\0') {
        ImGui::SameLine();   // on the row above where it fits: a row of its own pushes the plan out of the smallest window
        if (ImGui::GetContentRegionAvail().x < ImGui::CalcTextSize("A/B with the original").x + ImGui::GetStyle().FramePadding.x * 2) ImGui::NewLine();
        ImGui::BeginDisabled(car_race_busy(&a->race) != 0 || app_install_busy(a) != 0 || app_ab_busy(a) != 0);
        if (ImGui::Button("A/B with the original")) app_track_ab_start(a);
        ui_probe("kit_road_ab");
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("The game's photo of this track and of the CD's at this node: Space flips between them.");
        ImGui::EndDisabled();
    }
    if (p.splices > 0 || p.redraws > 0) ImGui::Text("Built road  %d nodes (%d before cuts and repeats)", p.built_nodes, p.nodes);
    field_rows(a, p, false, width);
    texture_rows(a, p, width);
    terrain_rows(a, p);
}

}   // namespace kit_ui

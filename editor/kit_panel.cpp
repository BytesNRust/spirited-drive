// The Card of a whole track (track_kit_project.h): what it is and what it was made from. Its road, scenery and pictures are files.
#include "panels.h"

#include "app.h"
extern "C" {
#include "formats/road_reshape.h"
#include "kit_reshape.h"
}
#include "help_marker.h"
#include "imgui.h"
#include "step_nav.h"
#include "ui_probe.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

const char *const PANEL_KIT = "Whole track";

namespace {

const char *base_name(const char *traits)
{
    return strcmp(traits, "alpine") == 0 ? "Alpine" : strcmp(traits, "city") == 0 ? "City" : strcmp(traits, "coastal") == 0 ? "Coastal" : "no track";
}

}   // namespace

namespace {

// mod.ini's name= is printable ASCII: nothing else gets into the box
int name_chars(ImGuiInputTextCallbackData *data)
{
    return data->EventChar < 0x20 || data->EventChar > 0x7e;
}

// the times of day of an imported track: one box each, written back in the order mod.ini lists them
void import_times(App *a)
{
    ModInfo *m = &a->kit_info;
    static const char *const WORD[] = { "dawn", "day", "dusk" };
    static const char *const LABEL[] = { "Dawn", "Day", "Dusk" };
    static const char *const PROBE[] = { "import_dawn", "import_day", "import_dusk" };
    bool on[3], changed = false;
    for (int i = 0; i < 3; ++i) on[i] = strstr(m->times, WORD[i]) != nullptr;
    ImGui::TextUnformatted("Times of day");
    ImGui::SameLine();
    help_marker("When the track can be raced: one at least. Dawn and Dusk need the dusk pictures, which not every imported track has.");
    for (int i = 0; i < 3; ++i) {
        ImGui::BeginDisabled(i != 1 && !a->aw6_dusk);
        if (i > 0) ImGui::SameLine();
        if (ImGui::Checkbox(LABEL[i], &on[i])) changed = true;
        ui_probe(PROBE[i]);
        ImGui::EndDisabled();
    }
    if (!changed) return;
    m->times[0] = '\0';
    for (int i = 0; i < 3; ++i)
        if (on[i]) snprintf(m->times + strlen(m->times), sizeof m->times - strlen(m->times), "%s%s", m->times[0] != '\0' ? "," : "", WORD[i]);
    a->aw6_edited = 1;
}

// a track made from another program's file: its card (name, description and times of day can be changed; the author stays) and what the conversion changed
void import_card(App *a)
{
    ModInfo *m = &a->kit_info;
    ImGui::TextUnformatted("Name");
    if (ImGui::InputText("##import_name", m->name, sizeof m->name, ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CallbackCharFilter, name_chars)) a->aw6_edited = 1;
    ui_probe("import_name");
    ImGui::TextUnformatted("Description");
    if (ImGui::InputText("##import_description", m->description, sizeof m->description)) a->aw6_edited = 1;
    ui_probe("import_description");
    import_times(a);
    if (m->author[0] != '\0') {   // the credits of the imported track: shown, never typed
        ImGui::Text("By %s", m->author);
        ImGui::SameLine();
        help_marker("Comes from the imported track and stays with it, also in the zip you share.");
        ui_probe("import_author_help");
    }
    ImGui::Text("Id  %s", m->id);
    ImGui::Text("Stem  %s", m->stem);
    ImGui::Text("%s  %s", strcmp(m->kind, "circuit") == 0 ? "Circuit, laps" : "Stages", strcmp(m->kind, "circuit") == 0 ? m->laps : m->segments);
    ImGui::Text("Imported");
    ImGui::SameLine();
    help_marker("The road is the one of the imported file and cannot be edited here; its name, description and times of day can. The scenery is not imported. Drive and Deliver > Install for testing build it; "
                "sharing it comes later.");
    if (a->aw6_clamped > 0) ImGui::TextWrapped("%d terrain points were moved to fit the game's format.", a->aw6_clamped);
    if (a->aw6_ring_gap_m > 0) ImGui::TextWrapped("The circuit does not close by %u m: there is a jump at the start line.", a->aw6_ring_gap_m);
    ImGui::TextDisabled("%s", a->dir);
    ui_probe("import_card");
}

const ImU32 PLAN_BACKGROUND = IM_COL32(18, 20, 24, 255), PLAN_ROAD = IM_COL32(200, 204, 212, 255), PLAN_EDGE = IM_COL32(110, 116, 128, 255), PLAN_SCENERY = IM_COL32(90, 200, 90, 255), PLAN_EDITED = IM_COL32(230, 150, 50, 255),
            PLAN_PICKED = IM_COL32(80, 170, 255, 255), PLAN_CUT = IM_COL32(235, 80, 70, 255), PLAN_TIGHT = IM_COL32(240, 210, 60, 255),
            PLAN_REPEATED = IM_COL32(190, 110, 255, 255), PLAN_BUILT = IM_COL32(120, 220, 120, 160), PLAN_TUNNEL = IM_COL32(60, 110, 170, 255),
            PLAN_ROOF = IM_COL32(170, 120, 60, 255),
            PLAN_LAMP = IM_COL32(255, 220, 90, 255);

// the view that shows the whole stage, with a margin
void plan_line(ImDrawList *list, const View &v, const ImVec2 &origin, const KitPlanPoint *points, int count, bool closed, ImU32 colour, float width)
{
    static ImVec2 screen[TRI_NODE_CAPACITY];
    for (int i = 0; i < count; ++i) {
        double x, y;
        view_to_screen(&v, points[i].x, points[i].z, &x, &y);
        screen[i] = ImVec2(origin.x + (float)x, origin.y + (float)y);
    }
    list->AddPolyline(screen, count, colour, closed ? ImDrawFlags_Closed : ImDrawFlags_None, width);
}

// each run of nodes with `bit` of KitPlan::light as a wide band under the road's line
void plan_band(ImDrawList *list, const View &v, const ImVec2 &origin, const KitPlan &p, int bit, ImU32 colour, float width)
{
    for (int i = 0, from = -1; i <= p.nodes; ++i) {
        const bool in = i < p.nodes && (p.light[i] & bit) != 0;
        if (in && from < 0) from = i;
        if (!in && from >= 0) plan_line(list, v, origin, p.centre + from, std::min(i - from + 1, p.nodes - from), false, colour, width), from = -1;
    }
}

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

// Drive from here and the live view start at the picked node
void follow_pick(App *a, const KitPlan &p)
{
    static KitNumbering cuts;
    cuts.list.splice_count = std::min(p.splices, (int)ROAD_SPLICE_MAX);
    std::copy(p.splice, p.splice + cuts.list.splice_count, cuts.list.splice);
    cuts.redraws = p.redraws;
    std::copy(p.redraw, p.redraw + p.redraws, cuts.redraw);
    unsigned built;
    a->live_along = (int)kit_reshape_built_node(&cuts, (unsigned)a->kit_from, (unsigned)p.nodes, &built);
}

// the Layout step: point `i` picked, its node the picked one; with Shift the stretch grows to it
void select_point(App *a, int i, bool grow)
{
    const KitPoints *points = a->kit_points;
    const KitPlan *p = a->kit_plan;
    if (points == NULL || p == NULL || i < 0 || i >= points->count) return;
    const int node = points->node[i];
    a->kit_point_sel = i;
    a->kit_to = grow ? std::max(a->kit_to, node) : node;
    a->kit_from = grow ? std::min(a->kit_from, node) : node;
    follow_pick(a, *p);
}

// a click in the plan picks the nearest node within reach; with Shift the pick grows to it
void pick_node(App *a, const KitPlan &p, const View &v, ImVec2 origin, ImVec2 mouse, bool grow)
{
    int best = -1;
    double reach = 12.0 * 12.0;
    for (int i = 0; i < p.nodes; ++i) {
        double x, y;
        view_to_screen(&v, p.centre[i].x, p.centre[i].z, &x, &y);
        const double dx = origin.x + x - mouse.x, dy = origin.y + y - mouse.y, d = dx * dx + dy * dy;
        if (d <= reach) best = i, reach = d;
    }
    if (best < 0) return;
    if (grow) a->kit_from = std::min(a->kit_from, best), a->kit_to = std::max(a->kit_to, best);
    else a->kit_from = a->kit_to = best;
    a->kit_point_sel = -1;
    follow_pick(a, p);
}

// the Edges and scenery step's mouse in the plan: an object is picked by pressing on it and moves with a drag; a click elsewhere places one, when asked to.
// 1 while an object is held, so that the drag does not move the view
bool scenery_mouse(App *a, const KitPlan &p, const View &v, ImVec2 origin)
{
    static int held = -1;
    static double off_x, off_z;   // from the pointer to the held object
    const ImGuiIO &io = ImGui::GetIO();
    double x, z;
    view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &x, &z);
    if (ImGui::IsItemActivated()) {
        held = -1;
        double reach = 8.0 * 8.0;
        for (int i = 0; i < p.marks; ++i) {
            double sx, sy;
            view_to_screen(&v, p.mark[i].x, p.mark[i].z, &sx, &sy);
            const double dx = origin.x + sx - io.MousePos.x, dy = origin.y + sy - io.MousePos.y, d = dx * dx + dy * dy;
            if (d <= reach) held = i, reach = d, off_x = p.mark[i].x - x, off_z = p.mark[i].z - z;
        }
        if (held >= 0) app_kit_scenery_select(a, held, 0);
    }
    const bool holding = held >= 0;
    if (ImGui::IsItemDeactivated()) {
        const bool click = io.MouseDragMaxDistanceSqr[0] < 16;
        if (holding && !click) app_kit_scenery_move(a, held, x + off_x, z + off_z);
        else if (!holding && click) {
            if (a->kit_place) app_kit_scenery_add(a, x, z);
            else a->kit_sel = -1;
        }
        held = -1;
    }
    return holding;
}

// the round handle in the middle of a picked stretch of 5 nodes or more: dragged, the road between the stretch's ends follows it.
// 1 while it is held, so that the drag does not move the view; the road it would make is drawn meanwhile
bool reshape_handle(App *a, const KitPlan &p, const View &v, ImVec2 origin, ImDrawList *list)
{
    static bool held = false;
    static double from_x, from_z;
    const int first = a->kit_from, last = a->kit_to, at = (first + last) / 2;
    if (last - first < 4 || last >= p.nodes) return held = false;
    const ImGuiIO &io = ImGui::GetIO();
    double x, z, hx, hy;
    view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &x, &z);
    view_to_screen(&v, p.centre[at].x, p.centre[at].z, &hx, &hy);
    const ImVec2 handle(origin.x + (float)hx, origin.y + (float)hy);
    if (ImGui::IsItemActivated()) {
        const float dx = handle.x - io.MousePos.x, dy = handle.y - io.MousePos.y;
        held = dx * dx + dy * dy <= 8.0f * 8.0f;
        from_x = x, from_z = z;
    }
    const bool dragged = held && io.MouseDragMaxDistanceSqr[0] >= 16;
    if (held && ImGui::IsItemDeactivated()) {
        held = false;
        if (dragged) app_kit_reshape_drag(a, first, at, last, x - from_x, z - from_z);
        return true;
    }
    const RoadReshape shown = { first, at, last, x - from_x, z - from_z, 0, 0, 0 };
    ImVec2 before;
    for (int i = first; dragged && i <= last; ++i) {
        const double w = road_reshape_weight(&shown, i);
        double sx, sy;
        view_to_screen(&v, p.centre[i].x + w * shown.dx, p.centre[i].z + w * shown.dz, &sx, &sy);
        const ImVec2 now(origin.x + (float)sx, origin.y + (float)sy);
        if (i > first) list->AddLine(before, now, PLAN_PICKED, 2.0f);
        before = now;
    }
    list->AddCircleFilled(dragged ? io.MousePos : handle, 5, PLAN_PICKED);
    ui_probe_rect("kit_reshape_handle", handle.x - 4, handle.y - 4, 8, 8);
    return held;
}

// the Layout step's handles: a press picks the point under the mouse, a drag moves it and the road between its neighbours follows (drawn meanwhile).
// 1 while one is held, so that the drag does not move the view
bool point_handles(App *a, const KitPlan &p, const View &v, ImVec2 origin, ImDrawList *list)
{
    static int held = -1;
    static double from_x, from_z;
    const KitPoints *points = a->kit_points;
    if (points == NULL) return held = -1, false;
    const ImGuiIO &io = ImGui::GetIO();
    const auto screen = [&](double x, double z) {
        double sx, sy;
        view_to_screen(&v, x, z, &sx, &sy);
        return ImVec2(origin.x + (float)sx, origin.y + (float)sy);
    };
    double x, z;
    view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &x, &z);
    if (ImGui::IsItemActivated()) {
        held = -1;
        float reach = 8.0f * 8.0f;
        for (int i = 0; i < points->count; ++i) {
            const int node = points->node[i];
            if (node >= p.nodes) continue;
            const ImVec2 at = screen(p.centre[node].x, p.centre[node].z);
            const float dx = at.x - io.MousePos.x, dy = at.y - io.MousePos.y, d = dx * dx + dy * dy;
            if (d <= reach) held = i, reach = d;
        }
        if (held >= 0) select_point(a, held, io.KeyShift), from_x = x, from_z = z;
    }
    const bool holding = held >= 0;
    const bool movable = holding && kit_points_movable(points, held);
    const bool dragged = movable && io.MouseDragMaxDistanceSqr[0] >= 16;
    if (holding && ImGui::IsItemDeactivated()) {
        const int i = held;
        held = -1;
        if (dragged) app_kit_point_move(a, i, x - from_x, z - from_z);
        return true;
    }
    if (dragged) {
        const RoadReshape shown = { points->node[held - 1], points->node[held], points->node[held + 1], x - from_x, z - from_z, 0, 0, 0 };
        double bx = 0, bz = 0, cx = 0, cz = 0;
        for (int i = shown.first; i <= shown.last && i < p.nodes; ++i) {
            const double w = road_reshape_weight(&shown, i), nx = p.centre[i].x + w * shown.dx, nz = p.centre[i].z + w * shown.dz;
            if (i > shown.first) {
                const int limit = i > shown.first + 1 ? kit_road_limit(bx, bz, cx, cz, nx, nz) : KIT_ROAD_EASY;
                list->AddLine(screen(cx, cz), screen(nx, nz), limit == KIT_ROAD_LIMIT ? PLAN_CUT : limit == KIT_ROAD_TIGHT ? PLAN_TIGHT : PLAN_PICKED, 2.0f);
            }
            bx = cx, bz = cz, cx = nx, cz = nz;
        }
    }
    for (int i = 0; i < points->count; ++i) {
        const int node = points->node[i];
        if (node >= p.nodes) continue;
        const ImVec2 at = screen(p.centre[node].x, p.centre[node].z);
        if (i != a->kit_point_sel) {
            list->AddCircleFilled(at, 3.5f, PLAN_ROAD);
            continue;
        }
        list->AddCircleFilled(dragged ? io.MousePos : at, 5, PLAN_PICKED);
        if (kit_points_movable(points, i)) ui_probe_rect("kit_point_handle", at.x - 4, at.y - 4, 8, 8);
    }
    return holding;
}

// the stage's road from its nodes, the terrain's outline and the scenery: drag to move, wheel to zoom
void plan_view(App *a)
{
    const int stages = kit_art_stages(a->dir);
    if (a->kit_plan == NULL) app_kit_plan_show(a, 1);
    for (int i = 1; stages > 1 && i <= stages; ++i) {
        char label[24], probe[32];
        kit_art_stage_name(app_kit_circuit(a), i, label, sizeof label);
        std::snprintf(probe, sizeof probe, "kit_plan_stage%d", i);
        if (i > 1) ImGui::SameLine();
        if (ImGui::RadioButton(label, a->kit_plan != NULL && a->kit_plan->stage == i)) app_kit_plan_show(a, i);
        ui_probe(probe);
    }
    const KitPlan *p = a->kit_plan;
    if (p == NULL || p->nodes == 0) {
        ImGui::TextDisabled("The road of this stage cannot be shown: the status bar says why.");
        return;
    }
    const bool objects = std::strcmp(step_nav_active(a), "Edges and scenery") == 0;
    const bool layout = std::strcmp(step_nav_active(a), "Layout") == 0;
    const bool card = !objects && !layout;
    if (card) stretch_rows(a, *p);
    if (objects) edge_rows(a, *p);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImVec2 size = ImGui::GetContentRegionAvail();
    if (size.x < 1) return;   // no height left is a scroll, not no plan
    size.y = std::max(size.y, ImGui::GetFontSize() * 16);   // with the sections open the window scrolls; the plan stays usable
    View &v = a->kit_view;
    ImGui::InvisibleButton("kit_plan", size);
    ui_probe("kit_plan");
    const bool resized = v.width != (int)size.x || v.height != (int)size.y;   // the saved layout settles after the first frame
    v.width = (int)size.x, v.height = (int)size.y;
    if (v.scale <= 0 || (resized && !a->kit_view_moved)) kit_plan_fit(p, &v, v.width, v.height);
    const ImGuiIO &io = ImGui::GetIO();
    ImDrawList *list = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    list->PushClipRect(origin, end, true);
    list->AddRectFilled(origin, end, PLAN_BACKGROUND);
    const bool holding = objects && scenery_mouse(a, *p, v, origin);
    static bool reshaping = false, pointing = false;
    if (ImGui::IsItemActivated()) reshaping = false;
    if (ImGui::IsItemActive() && !holding && !reshaping && !pointing && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0))
        {
        double x0, z0, x1, z1;   // the world under the mouse stays under it
        view_to_world(&v, 0, 0, &x0, &z0);
        view_to_world(&v, io.MouseDelta.x, io.MouseDelta.y, &x1, &z1);
        v.cx -= x1 - x0, v.cz -= z1 - z0, a->kit_view_moved = 1;
    }
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);   // over the plan the wheel zooms; the window under it does not scroll
    if (ImGui::IsItemHovered() && io.MouseWheel != 0)   // about the middle of the view
        a->kit_view_moved = 1, v.scale = std::min(std::max(v.scale * std::pow(VIEW_ZOOM_STEP, (double)io.MouseWheel), (double)KIT_PLAN_SCALE_MIN), (double)VIEW_SCALE_MAX);
    const bool drawing = layout && a->kit_drawing && a->kit_draw_stage == p->stage;
    if (!objects && !reshaping && !pointing && ImGui::IsItemDeactivated() && io.MouseDragMaxDistanceSqr[0] < 16) {
        if (!drawing) pick_node(a, *p, v, origin, io.MousePos, io.KeyShift);
        else if (a->kit_draw_count < ROAD_REDRAW_POINTS_MAX) {
            double *const at = a->kit_draw[a->kit_draw_count++];
            view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &at[0], &at[1]);
            std::snprintf(a->status, sizeof a->status, "point %d of %d at x %.0f, z %.0f", a->kit_draw_count, ROAD_REDRAW_POINTS_MAX, at[0], at[1]);
        }
    }
    const float half = std::min(std::max((float)v.scale * 1.5f, 1.0f), 3.0f);   // a mark is small when the whole stage is in view: the road stays readable
    for (int i = 0; i < p->marks; ++i) {
        double x, y;
        view_to_screen(&v, p->mark[i].x, p->mark[i].z, &x, &y);
        const ImVec2 at(origin.x + (float)x, origin.y + (float)y);
        list->AddRectFilled(ImVec2(at.x - half, at.y - half), ImVec2(at.x + half, at.y + half), PLAN_SCENERY);
    }
    plan_line(list, v, origin, p->left, p->nodes, p->circuit != 0, PLAN_EDGE, 1);
    plan_line(list, v, origin, p->right, p->nodes, p->circuit != 0, PLAN_EDGE, 1);
    plan_band(list, v, origin, *p, KIT_PLAN_ROOF, PLAN_ROOF, 15);   // wider: shows as an edge beside the light file's tunnel
    plan_band(list, v, origin, *p, KIT_PLAN_TUNNEL, PLAN_TUNNEL, 9);
    plan_line(list, v, origin, p->centre, p->nodes, p->circuit != 0, PLAN_ROAD, 2);
    for (int i = 0; i < p->nodes; ++i) {
        if ((p->light[i] & KIT_PLAN_LAMP) == 0) continue;
        double x, y;
        view_to_screen(&v, p->centre[i].x, p->centre[i].z, &x, &y);
        list->AddCircleFilled(ImVec2(origin.x + (float)x, origin.y + (float)y), half + 1, PLAN_LAMP);
    }
    if (p->splices > 0 || p->redraws > 0) plan_line(list, v, origin, p->built, p->built_nodes, false, PLAN_BUILT, 1);
    for (int s = 0; s < p->splices; ++s) {   // a cut's nodes, or those a repeat copies
        const RoadSplice &c = p->splice[s];
        const int from = c.nodes < 0 ? c.at : c.at - c.nodes, count = std::abs(c.nodes);
        plan_line(list, v, origin, p->centre + from, std::min(count + 1, p->nodes - from), false, c.nodes < 0 ? PLAN_CUT : PLAN_REPEATED, 4);
    }
    for (int i = 0; i < p->nodes; ++i) {   // the edited stretches, then the picked one over them
        const bool picked = !objects && i >= a->kit_from && i <= a->kit_to;
        if (!picked && !p->changed[i]) continue;
        double x0, y0, x1, y1;
        const int next = i + 1 < p->nodes ? i + 1 : (p->circuit ? 0 : i);
        view_to_screen(&v, p->centre[i].x, p->centre[i].z, &x0, &y0);
        view_to_screen(&v, p->centre[next].x, p->centre[next].z, &x1, &y1);
        const ImVec2 from(origin.x + (float)x0, origin.y + (float)y0), to(origin.x + (float)x1, origin.y + (float)y1);
        list->AddLine(from, to, picked ? PLAN_PICKED : PLAN_EDITED, picked ? 5.0f : 3.0f);
        if (picked && a->kit_from == a->kit_to) list->AddCircle(from, 6, PLAN_PICKED, 0, 2);
    }
    if (objects && a->kit_sel >= 0 && a->kit_sel < p->marks) {
        double x, y;
        view_to_screen(&v, p->mark[a->kit_sel].x, p->mark[a->kit_sel].z, &x, &y);
        const ImVec2 at(origin.x + (float)x, origin.y + (float)y);
        list->AddCircle(at, 7, PLAN_PICKED, 0, 2);
        ui_probe_rect("kit_mark", at.x - 8, at.y - 8, 16, 16);
        if (holding && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) list->AddCircleFilled(io.MousePos, 4, PLAN_PICKED);
    }
    if (layout) {
        for (int i = 1; i + 1 < p->nodes; ++i) {   // where the road is near what a move refuses
            const int limit = kit_road_limit(p->centre[i - 1].x, p->centre[i - 1].z, p->centre[i].x, p->centre[i].z, p->centre[i + 1].x, p->centre[i + 1].z);
            if (limit != KIT_ROAD_EASY) plan_line(list, v, origin, p->centre + i - 1, 3, false, limit == KIT_ROAD_LIMIT ? PLAN_CUT : PLAN_TIGHT, 2);
        }
        pointing = !drawing && point_handles(a, *p, v, origin, list);
        if (!drawing && !pointing) reshaping = reshape_handle(a, *p, v, origin, list) || (reshaping && ImGui::IsItemDeactivated());
    }
    if (drawing) {   // the points clicked, joined from the stretch's first node to its last
        const auto on_screen = [&](double x, double z) {
            double sx, sy;
            view_to_screen(&v, x, z, &sx, &sy);
            return ImVec2(origin.x + (float)sx, origin.y + (float)sy);
        };
        ImVec2 from = on_screen(p->centre[a->kit_draw_first].x, p->centre[a->kit_draw_first].z);
        for (int i = 0; i <= a->kit_draw_count; ++i) {
            const ImVec2 to = i < a->kit_draw_count ? on_screen(a->kit_draw[i][0], a->kit_draw[i][1]) : on_screen(p->centre[a->kit_draw_last].x, p->centre[a->kit_draw_last].z);
            list->AddLine(from, to, PLAN_BUILT, 1);
            if (i < a->kit_draw_count) list->AddCircleFilled(to, 4, PLAN_PICKED);
            from = to;
        }
    }
    char text[128];
    std::snprintf(text, sizeof text, "%d nodes, %d scenery objects. Drag to move, wheel to zoom.%s", p->nodes, p->marks, v.turned ? " North is to the right." : "");
    list->AddText(ImVec2(origin.x + 8, origin.y + 8), PLAN_EDGE, text);
    list->PopClipRect();
}

// the clone's card, typed as an own track's (panels.cpp card_fields); each is written into mod.ini when the box is left, as the Gameplay step's are
struct CardLines {
    char dir[sizeof App::dir] = "";
    ModInfo seen = {};   // the card as the boxes were last read from it
    char name[MOD_INI_NAME_MAX + 1] = "", author[MOD_INI_AUTHOR_MAX + 1] = "", description[sizeof ModInfo::description] = "";
    char why[APP_MSG] = "";
    bool stale = true;   // a refused value: the box shows the card's again

    void follow(const App *a)
    {
        const ModInfo &m = a->kit_info;
        if (!stale && std::strcmp(dir, a->dir) == 0 && std::strcmp(seen.name, m.name) == 0 && std::strcmp(seen.author, m.author) == 0 && std::strcmp(seen.description, m.description) == 0) return;
        if (std::strcmp(dir, a->dir) != 0) why[0] = '\0';
        std::snprintf(dir, sizeof dir, "%s", a->dir);
        std::snprintf(name, sizeof name, "%s", m.name);
        std::snprintf(author, sizeof author, "%s", m.author);
        std::snprintf(description, sizeof description, "%s", m.description);
        seen = m;
        stale = false;
    }
};

// mod.ini's name= is printable ASCII: nothing else gets into the box
int plain_name_only(ImGuiInputTextCallbackData *data)
{
    return data->EventChar < 0x20 || data->EventChar > 0x7e;
}

void card_keep(App *a, CardLines &l, const char *key, const char *value)
{
    if (app_kit_card_set(a, key, value, l.why, sizeof l.why)) l.why[0] = '\0';
    else l.stale = true;   // the reason stays
}

void card_boxes(App *a)
{
    static CardLines l;
    l.follow(a);
    if (!ImGui::BeginTable("##card", 4)) return;   // one row: the plan below keeps its height
    ImGui::TableNextColumn();
    gameplay_label("Name", "card_name_help", "The name players see in the menus: plain letters, digits and signs (no accents).");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputText("##card_name", l.name, sizeof l.name, ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CallbackCharFilter, plain_name_only);
    const bool name_done = ImGui::IsItemDeactivatedAfterEdit();
    ui_probe("card_name");
    if (name_done) card_keep(a, l, "name", l.name);
    ImGui::TableNextColumn();
    gameplay_label("Author", "card_author_help", "Your name or nickname, shown with the track.");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputText("##card_author", l.author, sizeof l.author);
    const bool author_done = ImGui::IsItemDeactivatedAfterEdit();
    ui_probe("card_author");
    if (author_done) card_keep(a, l, "author", l.author);
    ImGui::TableNextColumn();
    gameplay_label("Description", "card_description_help", "A line or two about the track, shown with it in the catalogue.");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputText("##card_description", l.description, sizeof l.description);
    const bool description_done = ImGui::IsItemDeactivatedAfterEdit();
    ui_probe("card_description");
    if (description_done) card_keep(a, l, "description", l.description);
    ImGui::TableNextColumn();
    gameplay_label("Licence", "card_licence_help", "What others may do with your track. Left out, the card says nothing; sending to the catalogue asks for one.");
    const char *licence = a->kit_info.licence;
    ImGui::SetNextItemWidth(-FLT_MIN);
    const bool open = ImGui::BeginCombo("##card_licence", licence[0] != '\0' ? mod_ini_licence_label(licence) : "Not given");
    ui_probe("card_licence");
    if (open) {
        if (ImGui::Selectable("Not given", licence[0] == '\0')) card_keep(a, l, "licence", "");
        ui_probe("card_lic_none");
        for (int i = 0; mod_ini_licence(i) != nullptr; ++i) {
            char probe[24];
            std::snprintf(probe, sizeof probe, "card_lic_%d", i);
            if (ImGui::Selectable(mod_ini_licence_label(mod_ini_licence(i)), std::strcmp(licence, mod_ini_licence(i)) == 0)) card_keep(a, l, "licence", mod_ini_licence(i));
            ui_probe(probe);
        }
        ImGui::EndCombo();
    }
    ImGui::EndTable();
    if (l.why[0] != '\0') {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Not kept: %s", l.why);
        ImGui::PopTextWrapPos();
        ui_probe("kit_card_refused");
    }
}

}   // namespace

void kit_panel(App *a)
{
    if (ImGui::Begin(PANEL_KIT)) {
        if (a->kind == APP_KIND_IMPORT) {
            import_card(a);
            ImGui::End();
            return;
        }
        const ModInfo &m = a->kit_info;
        if (std::strcmp(step_nav_active(a), "Edges and scenery") != 0) {   // on the Edges and scenery step the plan takes the window
            card_boxes(a);
            ImGui::Text("Id  %s    Stem  %s    Made from  %s    Stages  %s", m.id, m.stem, a->kit_made_from != nullptr ? a->kit_made_from : base_name(m.traits_from), m.segments);
            ImGui::SameLine();
            help_marker("A whole copy of the track: every stage with its road, scenery, pictures, light and masks. They are files in the stage folders of the project; change them with your own "
                        "programs, then Drive or Deliver > Zip.");
            ImGui::TextDisabled("%s", a->dir);
            ui_probe("kit_card");
            ImGui::Separator();
        }
        plan_view(a);
    }
    ImGui::End();
}

namespace {

// Insert and Remove of the Layout step, shaded where they cannot act
void point_buttons(App *a)
{
    const KitPoints *points = a->kit_points;
    const int sel = a->kit_point_sel, n = points != NULL ? points->count : 0;
    ImGui::BeginDisabled(sel < 0 || sel >= n - 1);
    if (ImGui::Button("Insert (I)")) app_kit_point_insert(a);
    ui_probe("kit_point_insert");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(sel <= 0 || sel >= n - 1);
    if (ImGui::Button("Remove (Del)")) app_kit_point_remove(a);
    ui_probe("kit_point_remove");
    ImGui::EndDisabled();
}

// the point's place and shape, typed: the road follows as with a drag
void point_place(App *a, int sel)
{
    static const char *const LABEL[5] = { "x (m)", "z (m)", "height (m)", "bank (deg)", "width (m)" };
    static const char *const PROBE[5] = { "kit_point_x", "kit_point_z", "kit_point_height", "kit_point_bank", "kit_point_width" };
    static double value[5];
    static bool typing[5];
    const KitPlan *p = a->kit_plan;
    const int node = a->kit_points->node[sel];
    if (p == NULL || node >= p->nodes) return;
    const double now[5] = { p->centre[node].x, p->centre[node].z, p->height[node], p->bank[node], p->width[node] };
    ImGui::BeginDisabled(!kit_points_movable(a->kit_points, sel));
    for (int k = 0; k < 5; ++k) {
        if (!typing[k]) value[k] = now[k];
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
        ImGui::InputDouble(LABEL[k], &value[k], 0, 0, "%.2f", ImGuiInputTextFlags_AutoSelectAll);
        ui_probe(PROBE[k]);
        typing[k] = ImGui::IsItemActive();
        if (!ImGui::IsItemDeactivatedAfterEdit()) continue;
        double by[5] = {};
        by[k] = value[k] - now[k];
        if (k < 2) app_kit_point_move(a, sel, by[0], by[1]);
        else app_kit_point_shape(a, sel, by[2], by[3], by[4]);
    }
    ImGui::EndDisabled();
}

void point_keys(App *a)
{
    if (!ImGui::IsWindowFocused() || ImGui::GetIO().WantTextInput) return;
    const KitPoints *points = a->kit_points;
    const int sel = a->kit_point_sel;
    if (points == NULL || sel < 0 || sel >= points->count - 1) return;
    if (ImGui::IsKeyPressed(ImGuiKey_I, false)) app_kit_point_insert(a);
    else if (sel > 0 && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) app_kit_point_remove(a);
}

constexpr float BAR_ROW = 16.0f, BAR_LABEL = 110.0f;

// the road's values along it, a row each: a bar is a run of nodes with one value, a click picks them (a track from scratch's Distance strip has them per key)
void value_bars(App *a, const KitPlan &p, const std::vector<double> &along, float left, float width)
{
    static const struct { const char *label; KitRoadField field; const char *probe; } ROW[] = {
        { "Shoulder left", KIT_ROAD_LEFT_SHOULDER, "left_shoulder" }, { "Shoulder right", KIT_ROAD_RIGHT_SHOULDER, "right_shoulder" },
        { "Barrier left (m)", KIT_ROAD_LEFT_WALL, "left_wall" }, { "Barrier right (m)", KIT_ROAD_RIGHT_WALL, "right_wall" },
        { "Barrier left", KIT_ROAD_LEFT_WALL_KIND, "left_kind" }, { "Barrier right", KIT_ROAD_RIGHT_WALL_KIND, "right_kind" },
        { "Ground left", KIT_ROAD_LEFT_GROUND, "left_ground" }, { "Ground right", KIT_ROAD_RIGHT_GROUND, "right_ground" },
        { "Lanes left", KIT_ROAD_LEFT_LANES, "left_lanes" }, { "Lanes right", KIT_ROAD_RIGHT_LANES, "right_lanes" },
        { "Fence left", KIT_ROAD_LEFT_FENCE, "left_fence" }, { "Fence right", KIT_ROAD_RIGHT_FENCE, "right_fence" },
        { "Road property", KIT_ROAD_PROPERTY, "property" }, { "Low fence", KIT_ROAD_LOW_FENCE, "low_fence" },
        { "Fence picture", KIT_ROAD_FENCE_PICTURE, "fence_picture" },
    };
    ImDrawList *list = ImGui::GetWindowDrawList();
    for (const auto &row : ROW) {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const bool distance = row.field < KIT_ROAD_LEFT_LANES;
        ImGui::PushClipRect(at, ImVec2(at.x + BAR_LABEL, at.y + BAR_ROW), true);
        list->AddText(at, ImGui::GetColorU32(ImGuiCol_Text), row.label);
        ImGui::PopClipRect();
        for (int first = 0, run = 0; first < p.nodes; ++run) {
            int end = first + 1;
            while (end < p.nodes && p.field[row.field][end] == p.field[row.field][first]) ++end;
            const float x0 = left + (float)(along[(size_t)first] / along.back()) * width;
            const float x1 = std::max(left + (float)(along[(size_t)end - 1] / along.back()) * width, x0 + 2.0f);
            const ImVec2 lo(x0, at.y + 2), hi(x1, at.y + BAR_ROW - 2);
            ImVec4 fill = ImGui::GetStyleColorVec4(ImGuiCol_PlotHistogram);
            if (run % 2 == 1) fill = ImVec4(fill.x * 0.8f, fill.y * 0.8f, fill.z * 0.8f, fill.w);
            list->AddRectFilled(lo, hi, ImGui::GetColorU32(fill));
            char value[24], probe[48];
            std::snprintf(value, sizeof value, distance ? "%.3f m" : "%.0f", p.field[row.field][first] * (distance ? KIT_ROAD_UNIT : 1.0));
            std::snprintf(probe, sizeof probe, "kit_bar_%s_%d", row.probe, run);
            ui_probe_rect(probe, lo.x, lo.y, hi.x - lo.x, hi.y - lo.y);
            if (ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(lo, hi)) {
                ImGui::SetTooltip("%s: %s\nnodes %d to %d", row.label, value, first, end - 1);
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    a->kit_from = first, a->kit_to = end - 1;
                    std::snprintf(a->status, sizeof a->status, "nodes %d to %d picked: %s %s", first, end - 1, row.label, value);
                }
            }
            first = end;
        }
        ImGui::Dummy(ImVec2(BAR_LABEL + width, BAR_ROW));
    }
}

// the road's height along it, the points' marks on the line: a press picks one, a drag up or down raises it, written when let go
void height_profile(App *a)
{
    static int held = -1;
    static double from_height, from_y, lo, hi;
    const KitPlan *p = a->kit_plan;
    const KitPoints *points = a->kit_points;
    if (p == NULL || points == NULL || p->nodes < 2) {
        held = -1;
        ImGui::TextDisabled("The road is not read yet.");
        return;
    }
    std::vector<double> along((size_t)p->nodes, 0.0);
    for (int i = 1; i < p->nodes; ++i) along[(size_t)i] = along[(size_t)i - 1] + std::hypot(p->centre[i].x - p->centre[i - 1].x, p->centre[i].z - p->centre[i - 1].z);
    if (held < 0) {   // the range stays while a mark is held, so the drag's scale does not move under it
        const auto ends = std::minmax_element(p->height, p->height + p->nodes);
        const double middle = (*ends.first + *ends.second) / 2, tall = std::max<double>(*ends.second - *ends.first, 4.0);
        lo = middle - tall * 0.6, hi = middle + tall * 0.6;
    }
    const ImVec2 at_left = ImGui::GetCursorScreenPos();
    const float wide = ImGui::GetContentRegionAvail().x - BAR_LABEL - ImGui::GetStyle().ScrollbarSize;
    const ImVec2 origin(at_left.x + BAR_LABEL, at_left.y), size(wide, std::clamp(ImGui::GetContentRegionAvail().y, ImGui::GetFontSize() * 5, 130.0f));   // the bars under it, as wide
    if (size.x < 1 || along.back() <= 0) return;
    const auto at = [&](int node, double height) {
        return ImVec2(origin.x + (float)(along[(size_t)node] / along.back()) * size.x, origin.y + (float)((hi - height) / (hi - lo)) * size.y);
    };
    ImDrawList *list = ImGui::GetWindowDrawList();
    list->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), ImGui::GetColorU32(ImGuiCol_FrameBg));
    for (int i = 1; i < p->nodes; ++i) list->AddLine(at(i - 1, p->height[i - 1]), at(i, p->height[i]), PLAN_ROAD, 2.0f);
    char text[32];
    std::snprintf(text, sizeof text, "%.0f m", hi);
    list->AddText(ImVec2(origin.x + 2, origin.y), ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
    std::snprintf(text, sizeof text, "%.0f m", lo);
    list->AddText(ImVec2(origin.x + 2, origin.y + size.y - ImGui::GetFontSize()), ImGui::GetColorU32(ImGuiCol_TextDisabled), text);

    ImGui::SetCursorScreenPos(origin);
    ImGui::InvisibleButton("##height", size);
    const ImGuiIO &io = ImGui::GetIO();
    if (ImGui::IsItemActivated()) {
        float reach = 9.0f * 9.0f;
        for (int i = 0; i < points->count; ++i) {
            const int node = points->node[i];
            if (node >= p->nodes) continue;
            const ImVec2 mark = at(node, p->height[node]);
            const float dx = mark.x - io.MousePos.x, dy = mark.y - io.MousePos.y, d = dx * dx + dy * dy;
            if (d <= reach) held = i, reach = d;
        }
        if (held >= 0) select_point(a, held, io.KeyShift), from_height = p->height[points->node[held]], from_y = io.MousePos.y;
    }
    const double raised = from_height + (from_y - io.MousePos.y) / size.y * (hi - lo);
    const bool dragged = held >= 0 && kit_points_movable(points, held) && io.MouseDragMaxDistanceSqr[0] >= 16;
    for (int i = 0; i < points->count; ++i) {
        const int node = points->node[i];
        if (node >= p->nodes) continue;
        const bool picked = i == a->kit_point_sel;
        const ImVec2 mark = at(node, dragged && i == held ? raised : p->height[node]);
        list->AddCircleFilled(mark, picked ? 5.0f : 3.5f, picked ? PLAN_PICKED : PLAN_ROAD);
        if (picked && kit_points_movable(points, i)) ui_probe_rect("kit_profile_handle", mark.x - 4, mark.y - 4, 8, 8);
    }
    if (held >= 0 && ImGui::IsItemDeactivated()) {
        const int i = held;
        held = -1;
        if (dragged) app_kit_point_shape(a, i, raised - from_height, 0, 0);
    } else if (held < 0 && ImGui::IsItemHovered()) ImGui::SetTooltip("Drag a point up or down to set its height.");
    ImGui::SetCursorScreenPos(ImVec2(at_left.x, origin.y + size.y + 2));
    value_bars(a, *p, along, origin.x, size.x);
}

}   // namespace

// the Distance strip of a whole copy's Layout step: the height of its road
void kit_profile_panel(App *a)
{
    if (ImGui::Begin(PANEL_STRIP)) height_profile(a);
    ImGui::End();
}

// the Layout step of a whole copy: the plan as the Viewport, the points' list and the picked one, as a track made from scratch has them
void kit_layout_panels(App *a, bool view, bool list, bool point, bool profile)
{
    if (view) {
        if (ImGui::Begin("Viewport")) {
            plan_view(a);
            point_keys(a);
        }
        ImGui::End();
    }
    if (list) {
        if (ImGui::Begin(PANEL_POINTS)) {
            const KitPoints *points = a->kit_points;
            const int n = points != NULL ? points->count : 0;
            const bool circuit_now = app_kit_circuit(a) != 0;
            ImGui::BeginDisabled();   // what only a track made from scratch can do
            ImGui::Button("Add (N)");
            bool circuit = circuit_now;
            ImGui::SameLine();
            ImGui::Checkbox("Circuit", &circuit);
            ImGui::EndDisabled();
            mirror_buttons(a);
            ImGui::SameLine();
            ImGui::BeginDisabled();
            ImGui::Button("Reverse");
            ImGui::EndDisabled();
            point_buttons(a);
            ImGui::TextDisabled("%d points", n);
            if (n > 0 && ImGui::BeginTable("##kit_points", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY)) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Point");
                ImGui::TableSetupColumn("Node");
                ImGui::TableHeadersRow();
                for (int i = 0; i < n; ++i) {
                    char label[24], probe[32];
                    std::snprintf(label, sizeof label, "%d", i);
                    std::snprintf(probe, sizeof probe, "kit_point_%d", i);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    if (ImGui::Selectable(label, i == a->kit_point_sel, ImGuiSelectableFlags_SpanAllColumns)) select_point(a, i, ImGui::GetIO().KeyShift);
                    ui_probe(probe);
                    ImGui::TableNextColumn();
                    ImGui::Text("%d", points->node[i]);
                }
                ImGui::EndTable();
            }
            point_keys(a);
        }
        ImGui::End();
    }
    if (point) {
        if (ImGui::Begin(PANEL_NODE)) {
            const KitPoints *points = a->kit_points;
            const int sel = a->kit_point_sel;
            if (points == NULL || sel < 0 || sel >= points->count) ImGui::TextDisabled("Pick a point in the Viewport or in the list.");
            else {
                ImGui::Text("Point %d, road node %d", sel, points->node[sel]);
                if (!kit_points_movable(points, sel)) ImGui::TextDisabled("The road's ends stay where they are.");
                point_place(a, sel);
                point_buttons(a);
            }
            if (a->kit_plan != NULL && a->kit_plan->nodes > 0) {   // the stretch: the round handle in the plan, Repeat, Cut
                ImGui::SeparatorText("Stretch");
                stretch_ends(a, *a->kit_plan, ImGui::GetFontSize() * 4);
                stretch_width(a, *a->kit_plan, ImGui::GetFontSize() * 4);
                splice_buttons(a, *a->kit_plan);
                redraw_buttons(a, *a->kit_plan);
                drive_button(a);
            }
            point_keys(a);
        }
        ImGui::End();
    }
    if (profile) {
        if (ImGui::Begin(PANEL_ROAD_KEY, nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
            if (a->kit_plan == NULL || a->kit_plan->nodes == 0) ImGui::TextDisabled("No road is loaded.");
            else road_profile_rows(a, *a->kit_plan, ImGui::GetFontSize() * 4);
        }
        ImGui::End();
    }
}

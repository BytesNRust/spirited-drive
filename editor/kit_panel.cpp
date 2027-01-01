// The Card of a whole track (track_kit_project.h): what it is and what it was made from. Its road, scenery and pictures are files.
#include "panels.h"
#include "kit_panel_internal.h"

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

namespace kit_ui {

const char *base_name(const char *traits)
{
    return strcmp(traits, "alpine") == 0 ? "Alpine" : strcmp(traits, "city") == 0 ? "City" : strcmp(traits, "coastal") == 0 ? "Coastal" : "no track";
}

}   // namespace kit_ui

namespace kit_ui {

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

}   // namespace kit_ui

using namespace kit_ui;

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

namespace kit_ui {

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

}   // namespace kit_ui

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

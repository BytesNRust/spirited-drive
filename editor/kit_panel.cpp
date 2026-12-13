// The Card of a whole track (track_kit_project.h): what it is and what it was made from. Its road, scenery and pictures are files.
#include "panels.h"

#include "app.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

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
    if (m->author[0] != '\0') ImGui::Text("By %s", m->author);
    ImGui::Text("Id  %s", m->id);
    ImGui::Text("Stem  %s", m->stem);
    ImGui::Text("%s  %s", strcmp(m->kind, "circuit") == 0 ? "Circuit, laps" : "Stages", strcmp(m->kind, "circuit") == 0 ? m->laps : m->segments);
    ImGui::Text("Imported");
    ImGui::SameLine();
    help_marker("The road is the one of the imported file and imported roads are not editable yet. The scenery is not imported. Drive and Deliver > Install for testing build it; "
                "sharing it comes later.");
    if (a->aw6_clamped > 0) ImGui::TextWrapped("%d terrain points were moved to fit the game's format.", a->aw6_clamped);
    if (a->aw6_ring_gap_m > 0) ImGui::TextWrapped("The circuit does not close by %u m: there is a jump at the start line.", a->aw6_ring_gap_m);
    ImGui::TextDisabled("%s", a->dir);
    ui_probe("import_card");
}

const ImU32 PLAN_BACKGROUND = IM_COL32(18, 20, 24, 255), PLAN_ROAD = IM_COL32(200, 204, 212, 255), PLAN_EDGE = IM_COL32(110, 116, 128, 255), PLAN_SCENERY = IM_COL32(90, 200, 90, 255);

// the view that shows the whole stage, with a margin
void fit_plan(View *v, const KitPlan &p, int width, int height)
{
    double x0 = p.centre[0].x, x1 = x0, z0 = p.centre[0].z, z1 = z0;
    for (int i = 0; i < p.nodes; ++i) {
        for (const KitPlanPoint &q : { p.left[i], p.right[i] }) {
            x0 = std::min(x0, q.x), x1 = std::max(x1, q.x), z0 = std::min(z0, q.z), z1 = std::max(z1, q.z);
        }
    }
    v->cx = (x0 + x1) / 2, v->cz = (z0 + z1) / 2;
    v->scale = std::min((width - 2 * VIEW_MARGIN) / std::max(x1 - x0, (double)VIEW_MIN_SPAN), (height - 2 * VIEW_MARGIN) / std::max(z1 - z0, (double)VIEW_MIN_SPAN));
    v->scale = std::min(std::max(v->scale, (double)VIEW_SCALE_MIN), (double)VIEW_SCALE_MAX);
}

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

// the stage's road from its nodes, the terrain's outline and the scenery: read only, drag to move, wheel to zoom
void plan_view(App *a)
{
    const int stages = kit_art_stages(a->dir);
    if (a->kit_plan == NULL) app_kit_plan_show(a, 1);
    for (int i = 1; stages > 1 && i <= stages; ++i) {
        char label[24], probe[32];
        std::snprintf(label, sizeof label, "Stage %d", i);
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
    const ImVec2 size = ImGui::GetContentRegionAvail(), origin = ImGui::GetCursorScreenPos();
    if (size.x < 1 || size.y < 1) return;
    View &v = a->kit_view;
    ImGui::InvisibleButton("kit_plan", size);
    ui_probe("kit_plan");
    v.width = (int)size.x, v.height = (int)size.y;
    if (v.scale <= 0) fit_plan(&v, *p, v.width, v.height);
    const ImGuiIO &io = ImGui::GetIO();
    if (ImGui::IsItemActive()) v.cx -= io.MouseDelta.x / v.scale, v.cz += io.MouseDelta.y / v.scale;
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);   // over the plan the wheel zooms; the window under it does not scroll
    if (ImGui::IsItemHovered() && io.MouseWheel != 0)   // about the middle of the view
        v.scale = std::min(std::max(v.scale * std::pow(VIEW_ZOOM_STEP, (double)io.MouseWheel), (double)VIEW_SCALE_MIN), (double)VIEW_SCALE_MAX);
    ImDrawList *list = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    list->PushClipRect(origin, end, true);
    list->AddRectFilled(origin, end, PLAN_BACKGROUND);
    const float half = std::min(std::max((float)v.scale * 1.5f, 1.0f), 3.0f);   // a mark is small when the whole stage is in view: the road stays readable
    for (int i = 0; i < p->marks; ++i) {
        double x, y;
        view_to_screen(&v, p->mark[i].x, p->mark[i].z, &x, &y);
        const ImVec2 at(origin.x + (float)x, origin.y + (float)y);
        list->AddRectFilled(ImVec2(at.x - half, at.y - half), ImVec2(at.x + half, at.y + half), PLAN_SCENERY);
    }
    plan_line(list, v, origin, p->left, p->nodes, p->circuit != 0, PLAN_EDGE, 1);
    plan_line(list, v, origin, p->right, p->nodes, p->circuit != 0, PLAN_EDGE, 1);
    plan_line(list, v, origin, p->centre, p->nodes, p->circuit != 0, PLAN_ROAD, 2);
    char text[96];
    std::snprintf(text, sizeof text, "%d nodes, %d scenery objects. Read only.", p->nodes, p->marks);
    list->AddText(ImVec2(origin.x + 8, origin.y + 8), PLAN_EDGE, text);
    list->PopClipRect();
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
        ImGui::Text("%s", m.name);
        ImGui::Text("Id  %s", m.id);
        ImGui::Text("Stem  %s", m.stem);
        ImGui::Text("Made from  %s", base_name(m.traits_from));
        ImGui::Text("Stages  %s", m.segments);
        ImGui::SameLine();
        help_marker("A whole copy of the track: every stage with its road, scenery, pictures, light and masks. They are files in the stage folders of the project; change them with your own "
                    "programs, then Drive or Deliver > Zip.");
        ImGui::TextDisabled("%s", a->dir);
        ui_probe("kit_card");
        ImGui::Separator();
        plan_view(a);
    }
    ImGui::End();
}

// The Edges and scenery step of a whole track (kit_scenery.h): the objects of the stage on the plan, the table's caps, and the one picked. The plan itself, where
// objects are picked, placed and dragged, is the Whole track window's (kit_panel.cpp).
#include "panels.h"

#include "app.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

const char *kind_word(const KitScenery &s, int descriptor)
{
    TriDescriptor d;
    if (tri_descriptor(&s.view, (uint32_t)descriptor, &d) != TRI_OK) return "";
    return d.type == 1 ? "3D model" : d.type == 4 ? "board" : d.type == 6 ? "two-sided board" : "other";
}

// a number box: 1 when what was typed in it is done, with the number in *out
bool number(const char *label, const char *probe, float now, float *out, const char *format)
{
    static float typed;
    static ImGuiID editing;
    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##v");
    float value = editing == id ? typed : now;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6);
    ImGui::InputFloat("##v", &value, 0, 0, format);
    ui_probe(probe);   // the box alone: the label is not part of it
    if (ImGui::IsItemActive()) editing = id, typed = value;
    const bool done = ImGui::IsItemDeactivatedAfterEdit();
    if (ImGui::IsItemDeactivated()) editing = 0;
    ImGui::PopID();
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    *out = value;
    return done;
}

int whole(float v, int low, int high) { return std::min(std::max((int)std::lround(v), low), high); }

void picked(App *a, const KitScenery &s)
{
    KitSceneryItem it;
    float typed;
    if (number("Object", "kit_object", (float)(a->kit_sel + 1), &typed, "%.0f")) app_kit_scenery_select(a, whole(typed, 0, s.count) - 1, 1);
    ImGui::SameLine();
    help_marker("Click an object in the plan to pick it, drag it to move it. Or type its number: the plan goes to it.");
    if (!kit_scenery_item(&s, a->kit_sel, &it)) return;
    const int i = a->kit_sel, kinds = (int)s.view.descriptor_count;
    const double turn = it.orientation * 360.0 / 256.0;
    ImGui::Text("At road node %d", it.node);
    if (number("Kind", "kit_kind", (float)it.descriptor, &typed, "%.0f")) app_kit_scenery_set(a, i, whole(typed, 0, kinds - 1), it.orientation, it.height_m);
    ImGui::SameLine();
    ImGui::Text("(%s)", kind_word(s, it.descriptor));
    if (number("Turn (degrees)", "kit_turn", (float)turn, &typed, "%.1f"))
        app_kit_scenery_set(a, i, it.descriptor, (int)std::lround(std::fmod(std::fmod(typed, 360.0) + 360.0, 360.0) * 256.0 / 360.0) & 255, it.height_m);
    if (number("Height (m)", "kit_height", (float)it.height_m, &typed, "%.2f")) app_kit_scenery_set(a, i, it.descriptor, it.orientation, typed);
    if (ImGui::Button("Copy")) app_kit_scenery_copy(a, i);
    ui_probe("kit_copy");
    ImGui::SameLine();
    if (ImGui::Button("Remove") || (!ImGui::GetIO().WantTextInput && a->confirm == APP_ACT_NONE && ImGui::IsKeyPressed(ImGuiKey_Delete, false))) app_kit_scenery_remove(a, i);
    ui_probe("kit_remove");
}

void take_out(App *a, const KitScenery &s)
{
    if (!kit_scenery_own_model(&s, a->kit_kind)) return;
    const int uses = kit_scenery_uses(&s, a->kit_kind);
    ImGui::BeginDisabled(uses > 0);
    if (ImGui::Button("Take out the model")) app_kit_scenery_take_out(a, a->kit_kind);
    ui_probe("kit_take_out");
    ImGui::EndDisabled();
    ImGui::SameLine();
    help_marker(uses > 0 ? "Objects of the track are of this kind: remove them first." : "The model you added leaves the track. Undo brings it back.");
}

void add_model(App *a)
{
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
    ImGui::InputText("##kit_obj", a->kit_obj, sizeof a->kit_obj);
    ui_probe("kit_obj");
    ImGui::SameLine();
    if (ImGui::Button("Choose...")) a->import_dialog = 5;
    // on a line of its own: beside the field it ran out of a narrow panel, where it could not be clicked
    ImGui::BeginDisabled(a->kit_obj[0] == '\0');
    if (ImGui::Button("Add the model")) app_kit_scenery_add_model(a);
    ui_probe("kit_add_model");
    ImGui::EndDisabled();
    ImGui::SameLine();
    help_marker("An OBJ file, its MTL and PNG pictures beside it, in metres, up to 1000 polygons and 200 m across. A track takes 30 3D models, the CD's included.");
}

}   // namespace

void kit_scenery_panel(App *a)
{
    if (ImGui::Begin(PANEL_SCENERY, nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
        ImGui::TextWrapped("Walls, shoulders and fences: open Edges of the picked stretch over the plan.");
        const KitScenery *s = app_kit_scenery(a);
        if (s == nullptr) {
            ImGui::TextWrapped("The objects of this stage cannot be shown: the status bar says why.");
        } else {
            ImGui::Text("%d / %d objects", s->count, s->room);
            ImGui::SameLine();
            help_marker("A stage takes up to 4095 objects. With more than 999, the road gets a longer list and the game draws more of them at once. "
                        "A changed road starts the track's records anew.");
            ImGui::Text("%u kinds", (unsigned)s->view.descriptor_count);
            ImGui::SameLine();
            help_marker("The kinds are the road's own boards and 3D models, by number. A model of your own takes a kind that no object uses.");
            bool place = a->kit_place != 0;
            if (ImGui::Checkbox("Place by clicking", &place)) a->kit_place = place;
            ui_probe("kit_place");
            float typed;
            if (number("New object's kind", "kit_new_kind", (float)a->kit_kind, &typed, "%.0f")) a->kit_kind = whole(typed, 0, (int)s->view.descriptor_count - 1);
            ImGui::SameLine();
            ImGui::Text("(%s)", kind_word(*s, a->kit_kind));
            take_out(a, *s);
            add_model(a);
            ImGui::Separator();
            picked(a, *s);
        }
    }
    ImGui::End();
}

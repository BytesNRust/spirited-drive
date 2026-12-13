// The Card of a whole track (track_kit_project.h): what it is and what it was made from. Its road, scenery and pictures are files.
#include "panels.h"

#include "app.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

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
    }
    ImGui::End();
}

// The Card of a whole track (track_kit_project.h): what it is and what it was made from. Its road, scenery and pictures are files.
#include "panels.h"

#include "app.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

#include <cstring>

const char *const PANEL_KIT = "Whole track";

namespace {

const char *base_name(const char *traits)
{
    return strcmp(traits, "alpine") == 0 ? "Alpine" : strcmp(traits, "city") == 0 ? "City" : strcmp(traits, "coastal") == 0 ? "Coastal" : "no track";
}

}   // namespace

namespace {

// a track made from another program's file: its card and what the conversion changed
void import_card(const App *a)
{
    const ModInfo &m = a->kit_info;
    ImGui::Text("%s", m.name);
    if (m.author[0] != '\0') ImGui::Text("By %s", m.author);
    ImGui::Text("Id  %s", m.id);
    ImGui::Text("Stem  %s", m.stem);
    ImGui::Text("%s  %s", strcmp(m.kind, "circuit") == 0 ? "Circuit, laps" : "Stages", strcmp(m.kind, "circuit") == 0 ? m.laps : m.segments);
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

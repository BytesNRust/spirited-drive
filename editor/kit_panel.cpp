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

void kit_panel(App *a)
{
    if (ImGui::Begin(PANEL_KIT)) {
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

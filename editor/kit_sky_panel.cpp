// The sky of a whole track's stage (kit_sky.h): the horizon, the 3D sky ring and the midday tint. A value is written when its box is left;
// the file is read when a stage is picked, never at each frame.
#include "panels.h"

#include "app.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

#include <cstdio>

const char *const PANEL_KIT_SKY = "Sky";

namespace {

void number(App *a, KitSkyField field, const char *label, const char *probe)
{
    ImGui::SetNextItemWidth(90);
    char id[64];
    snprintf(id, sizeof id, "%s##%s", label, probe);
    ImGui::InputInt(id, &a->ksky.edit[field], 0, 0);
    const bool done = ImGui::IsItemDeactivatedAfterEdit();
    ui_probe(probe);
    if (done) app_kit_sky_set(a, field, a->ksky.edit[field]);
}

int stage_picker(App *a, int stage)
{
    const int stages = kit_art_stages(a->dir);
    char label[32], probe[32];
    kit_art_stage_name(app_kit_circuit(a), stage, label, sizeof label);
    ImGui::SetNextItemWidth(120);
    if (ImGui::BeginCombo("##kit_sky_stage", label)) {
        for (int n = 1; n <= stages && n <= KIT_SKY_STAGES; ++n) {
            kit_art_stage_name(app_kit_circuit(a), n, label, sizeof label);
            if (ImGui::Selectable(label, n == stage)) stage = n;
            snprintf(probe, sizeof probe, "kit_sky_stage_%d", n);
            ui_probe(probe);
        }
        ImGui::EndCombo();
    }
    ui_probe("kit_sky_stage");
    return stage;
}

// two columns, so that a small window shows every field
void fields(App *a)
{
    if (!ImGui::BeginTable("##kit_sky", 2)) return;
    ImGui::TableNextColumn();
    ImGui::SeparatorText("Horizon");
    number(a, KIT_SKY_HORIZON_OFFSET, "Lower by", "kit_sky_horizon");
    ImGui::SameLine();
    help_marker("Only when the horizon is drawn as a 3D sky ring (below). Bigger values put the horizon picture further down, negative ones higher.");
    number(a, KIT_SKY_HORIZON_HEIGHT, "Picture height", "kit_sky_height");

    ImGui::SeparatorText("3D sky ring");
    bool ring = a->ksky.sky.value[KIT_SKY_RING] != 0;
    if (ImGui::Checkbox("Draw the horizon as a ring", &ring)) app_kit_sky_set(a, KIT_SKY_RING, ring ? 1 : 0);
    ui_probe("kit_sky_ring");
    ImGui::BeginDisabled(!ring);
    number(a, KIT_SKY_RADIUS, "Ring radius", "kit_sky_radius");
    number(a, KIT_SKY_HEIGHT, "Ring height", "kit_sky_ring_height");
    number(a, KIT_SKY_VERT, "Ring vertical offset", "kit_sky_vert");
    number(a, KIT_SKY_Z, "Ring forward offset", "kit_sky_z");
    ImGui::EndDisabled();

    ImGui::TableNextColumn();
    ImGui::SeparatorText("Midday tint");
    ImGui::SameLine();
    help_marker("An added track races at midday, so these are the tint it gets. It colours the cars and the instruments; the road, scenery and sky keep their own colours. 256 256 256, saturation 0 and brightness 256 change nothing.");
    number(a, KIT_SKY_RED, "Red", "kit_sky_red");
    number(a, KIT_SKY_GREEN, "Green", "kit_sky_green");
    number(a, KIT_SKY_BLUE, "Blue", "kit_sky_blue");
    number(a, KIT_SKY_SATURATION, "Saturation", "kit_sky_saturation");
    number(a, KIT_SKY_BRIGHTNESS, "Brightness", "kit_sky_brightness");
    ImGui::EndTable();
}

}   // namespace

void kit_sky_panel(App *a)
{
    if (ImGui::Begin(PANEL_KIT_SKY)) {
        const bool own = a->kind == APP_KIND_TRACK;   // a track made from scratch has the one stage
        const int stage = own ? 1 : stage_picker(a, a->ksky.scanned ? a->ksky.stage : 1);
        const bool ok = app_kit_sky_show(a, stage) != 0;
        if (!own) ImGui::SameLine();
        if (ImGui::Button("Read again")) app_kit_sky_reread(a);
        ui_probe("kit_sky_reload");
        ImGui::SameLine();
        if (ImGui::Button("Put it back")) app_kit_sky_back(a);
        ui_probe("kit_sky_back");
        ImGui::SameLine();
        help_marker("The values are in the stage's info.txt. Editing one makes this file rule the sky of the added track; Put it back returns it to what it was when this window first read it.");
        if (ok) fields(a);
        else ImGui::TextUnformatted("This stage's info.txt cannot be read; the status line says why.");
    }
    ImGui::End();
}

// A car's Masks panel (panels.h): the update from the PSDs, the folder buttons and the picked mask over its texture.
#include "panels.h"
#include "help_marker.h"
#include "ui_probe.h"

#include "imgui.h"

extern "C" {
#include "car_export.h"
#include "car_race.h"
}

#include <stdio.h>
#include <string.h>

void masks_panel(App *a, ImTextureID tex)
{
    static char shown[APP_PATH] = "";   // the project whose Masks tab was brought forward: a masks project just opened shows its masks
    static int wait = 0;                // frames to let the dock layout settle first: a focus given in the frame that builds it is lost
    if (strcmp(shown, a->dir) != 0) {
        snprintf(shown, sizeof shown, "%s", a->dir);
        wait = 3;
    }
    if (wait > 0 && --wait == 0 && a->car.masks_only) ImGui::SetNextWindowFocus();   // (a car's own front tab is Preview)
    const bool open = ImGui::Begin(PANEL_MASKS);
    a->mask.focus = open && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);   // the keyboard's + - 0 zoom the view
    if (open) {
        const CarProject &c = a->car;
        const bool original = car_race_original_of(&c) != nullptr;   // an exported original car (or its masks): one of the game's own
        if (c.built || c.masks_only) ImGui::Text("Car file: %s", leaf(c.cfm));
        else ImGui::Text("Car file: %s (not built yet)", leaf(c.cfm));
        char rel[CAR_PROJECT_NAME + 16];   // art-generated/car_masks for a kit, car_masks/<folder> for the other shapes
        car_project_masks_rel(&c, rel, sizeof rel);
        ImGui::Spacing();
        {   // our PSDs of this car, turned into the masks above (the C reader, and the dash's when the folder has a dash.psd)
            char psd[APP_PATH];
            const bool found = app_psd_psd_dir(a, psd, sizeof psd);
            const bool busy = app_psd_busy(a);
            ImGui::BeginDisabled(!found || busy);
            if (ImGui::Button("Update masks from PSD")) app_psd_start(a);
            ui_probe("psd_convert");
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                if (busy) ImGui::SetTooltip("Converting: the masks are replaced when every PSD has been read");
                else if (!found) ImGui::SetTooltip("No folder named %s in %s", c.folder, a->psd_root[0] != '\0' ? a->psd_root : "the PSD folder (--psd-root)");
                else {   // wrapped: the PSD folder's path is long
                    ImGui::BeginTooltip();
                    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
                    ImGui::Text("Reads the PSDs in %s (the car's art-source/masks) and writes the mask PNGs of this car (art-generated/car_masks, and the dash's).\n"
                                "Only the PSDs newer than their PNG are converted. The PSDs are never written.\n"
                                "Those PNGs are Studio's output: a change made to one by hand is replaced.", psd);
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }
            }
            if (a->dash_stale[0] != '\0') {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.69f, 0.13f, 1.0f));
                ImGui::TextWrapped("%s", a->dash_stale);
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("The PSD was painted after the mask the game uses was made: Update masks from PSD makes the masks again.");
            }
            if (busy) {
                ImGui::SameLine();
                ImGui::TextUnformatted("Converting...");
                ImGui::SameLine();
                if (ImGui::Button("Stop")) app_psd_stop(a);
            }
            if (!a->car.masks_only && app_dash_psd_missing(a)) {   // any car's dashboard can be painted for the night: its own cockpit, or its donor's
                if (ImGui::Button("Create dash PSD")) app_dash_psd_create(a);
                ui_probe("dash_psd");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Writes art-source/masks/dash.psd: the car's dashboard with a \"mask\" layer to paint how it is lit at night.\n"
                                      "Blue: the dashboard. Green: a dial (its bright marks light up). Yellow: always lit. Red: a wiper. Cyan: the nose.");
            }
            ImGui::Spacing();
        }
        const bool kit = app_car_is_kit(a);   // a kit's masks are made from its PSDs: art-source/masks is edited, art-generated/car_masks is Studio's
        if (!c.has_masks_dir) ImGui::Text("Masks of the car (%s): none yet", rel);
        else ImGui::Text("Masks of the car (%s): %d", rel, c.mask_count);
        if (kit) {
            ImGui::SameLine();
            help_marker("These PNGs are made from the PSDs: do not edit them, a conversion replaces them.\n"
                        "The PSDs are what you edit; Open PSD folder shows them (art-source/masks).");
        }
        if (c.has_masks_dir || kit) {
            ImGui::SameLine();
            if (ImGui::Button("Open PSD folder")) app_reveal_masks(a);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", kit ? "Show art-source/masks in the Finder: the PSDs you edit.\nart-generated/car_masks is made from them and is not edited."
                                            : "Show the folder in the Finder");
        }
        if (c.has_masks_dir && original) {   // only one of the game's own cars has its masks in the game's source tree; a mod car's stay in its mod
            char repo[256];
            car_export_repo_path(c.folder, repo, sizeof repo);
            ImGui::SameLine();
            char help[320];
            snprintf(help, sizeof help, "In the game's source tree these files are %s:\ncopy them there to change the game's masks.", repo);
            help_marker(help);
        }
        ImGui::Spacing();
        mask_view_section(a, tex);
    }
    ImGui::End();
}

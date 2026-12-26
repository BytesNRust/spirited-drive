// Deliver > Catalogue (app_catalogue.c): the licence, the description and up to three pictures, then Make zip and open the form.
#include "panels.h"

#include "formats/mod_ini.h"
#include "help_marker.h"
#include "ui_probe.h"

#include "imgui.h"

#include <stdio.h>

void catalogue_panel(App *a)
{
    static const char *const TITLE = "Send to the catalogue";
    app_catalogue_poll(a);
    CatalogueUi &c = a->catalogue;
    if (c.open && !ImGui::IsPopupOpen(TITLE)) ImGui::OpenPopup(TITLE);
    if (!ImGui::BeginPopupModal(TITLE, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    const float wide = ImGui::GetFontSize() * 26.0f;
    ImGui::SetNextItemWidth(wide);
    const char *chosen = c.licence >= 0 ? mod_ini_licence_label(mod_ini_licence(c.licence)) : "Choose a licence...";
    const bool combo = ImGui::BeginCombo("Licence", chosen);
    ui_probe("catalogue_licence");
    if (combo) {
        for (int i = 0; mod_ini_licence(i) != nullptr; ++i) {
            if (ImGui::Selectable(mod_ini_licence_label(mod_ini_licence(i)), i == c.licence)) c.licence = i;
            char probe[32];
            snprintf(probe, sizeof probe, "catalogue_licence_%d", i);
            ui_probe(probe);
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    help_marker("What others may do with your mod. CC0: anything. CC-BY: with your name. CC-BY-SA: with your name, changes shared the same way. GPL: for code. No licence from its owner: somebody else's content, taken down if they ask.");
    ImGui::SetNextItemWidth(wide);
    ImGui::InputText("Description", c.description, sizeof c.description);
    ui_probe("catalogue_description");
    for (int i = 0; i < CATALOGUE_SHOTS; ++i) {
        ImGui::PushID(i);
        char label[24], probe[24];
        snprintf(label, sizeof label, "Picture %d", i + 1);
        snprintf(probe, sizeof probe, "catalogue_shot_%d", i + 1);
        ImGui::SetNextItemWidth(wide);
        ImGui::InputTextWithHint(label, "a PNG, optional", c.shot[i], sizeof c.shot[i]);
        ui_probe(probe);
        ImGui::SameLine();
        if (ImGui::Button("Choose...")) c.pick = i + 1;
        ImGui::PopID();
    }
    if (c.note[0] != '\0') ImGui::TextWrapped("%s", c.note);
    if (c.asking) {
        ImGui::Text("Asking where the catalogue is... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
        ui_probe("catalogue_asking");
    }
    ImGui::BeginDisabled(c.licence < 0 || c.asking);
    const bool send = ImGui::Button("Make zip and open form");
    ui_probe("catalogue_send");
    ImGui::EndDisabled();
    ImGui::SameLine();
    help_marker("Studio uploads nothing. It saves the licence and description in the mod's card, makes the zip and opens the catalogue's form in your browser: attach the zip (25 MB at most) or link a release of your own, and add the pictures.");
    ImGui::SameLine();
    const bool cancel = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    ui_probe("catalogue_cancel");
    if (cancel) c.open = 0;
    if (send) app_catalogue_send(a);
    if (!c.open) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

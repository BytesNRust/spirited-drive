// port (BYTES-685): see export_popup.h.
#include "launcher/export_popup.h"

#include "ui_probe.h"

#include "formats/mod_ini.h"
#include "imgui.h"

#include <cstdio>

namespace {

const char *const TITLE = "Make a mod";
char g_id[MOD_INI_ID_MAX + 1], g_version[MOD_INI_VERSION_MAX + 1], g_author[MOD_INI_AUTHOR_MAX + 1];

}   // namespace

void export_popup_open(const char *id)
{
    snprintf(g_id, sizeof g_id, "%s", id);
    snprintf(g_version, sizeof g_version, "1.0");
    ImGui::OpenPopup(TITLE);
}

bool export_popup(const char **id, const char **version, const char **author)
{
    if (!ImGui::BeginPopupModal(TITLE, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return false;
    ImGui::TextUnformatted("A zip of it, ready to share. It names the mods it needs; it does not carry them.");
    ImGui::InputText("Id", g_id, sizeof g_id);
    ImGui::InputText("Version", g_version, sizeof g_version);
    ImGui::InputText("Author", g_author, sizeof g_author);
    const bool ok = ImGui::Button("Make");
    ui_probe("mod_ok");
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ok) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    *id = g_id, *version = g_version, *author = g_author;
    return ok;
}

void export_popup_done(const char *path)
{
    if (path[0] != '\0') ImGui::Text("Made %s, in the player folder.", path);
}

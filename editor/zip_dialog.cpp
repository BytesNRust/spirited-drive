// Deliver > Zip of a kit car or a whole track (app_zip.c): the table of what the zip will hold and where each file comes from, then Write zip or Cancel.
#include "panels.h"

#include "help_marker.h"

#include "ui_probe.h"

#include "imgui.h"

#include <float.h>
#include <stdio.h>

// what the zip does with a file of each kind, and the name its "(?)" goes by in the tests
static const char *const FROM_HELP[] = {
    "Your own file. It goes into the zip as it is.",
    "The CD's file, unchanged. The zip holds only its name and checksum: the player's own copy of the game gives the file at install.",
    "Made from the CD's file. The zip holds only the differences, and the install applies them to the player's own copy of that file.",
    "It starts from this file and the CD in Settings > Sources does not have it, so no zip can be written.",
};
static const char *const FROM_PROBE[] = { "zip_from_own", "zip_from_cd", "zip_from_patched", "zip_from_missing" };

static void from_cell(const ProvenanceRow &r)
{
    if (r.kind == PROVENANCE_OWN) ImGui::TextUnformatted("Yours");
    else if (r.kind == PROVENANCE_CD) ImGui::Text("The CD's %s, as it is", r.cd_path);
    else if (r.kind == PROVENANCE_PATCHED) ImGui::Text("The CD's %s, changed", r.cd_path);
    else ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s is not on the CD", r.cd_path);
}

/* a whole or imported track is being built for Install, Drive or Live view (app_build_async): nothing to answer */
static void build_wait_popup(const App *a)
{
    static const char *const TITLE = "Building the track";
    const bool building = a->build_again != nullptr && !a->drive_dialog;   // the Drive dialog says it itself
    if (building && !ImGui::IsPopupOpen(TITLE)) ImGui::OpenPopup(TITLE);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(TITLE, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    if (!building) ImGui::CloseCurrentPopup();
    ImGui::Text("Building... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    ui_probe("build_waiting");
    ImGui::EndPopup();
}

void zip_dialog(App *a)
{
    build_wait_popup(a);
    static const char *const TITLE = "What the zip holds";
    const bool writing = a->zip_ask == APP_ZIP_WRITING, preparing = a->zip_ask == APP_ZIP_BUILDING || a->zip_ask >= APP_ZIP_PACKING;
    if ((a->zip_ask == APP_ZIP_ASKING || writing || preparing) && !ImGui::IsPopupOpen(TITLE)) ImGui::OpenPopup(TITLE);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));   // a long list would push Write zip off the screen
    if (!ImGui::BeginPopupModal(TITLE, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    if (preparing) {   // the build and the table: nothing to answer yet
        ImGui::Text("%s %c", a->zip_ask == APP_ZIP_PACKING ? "Making the zip of the tweak..." : a->zip_ask == APP_ZIP_CHECKING ? "Checking the tweak..."
                             : a->zip_ask == APP_ZIP_APPLYING ? (a->tweak_job == APP_TWEAK_LIST ? "Reading what the tweak changes..." : "Writing into the game repo...") : a->zip_ask == APP_ZIP_REFRESHING ? "Reading the tweak..." : a->zip_compare ? "Comparing with the CD..." : "Preparing the zip...", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
        ui_probe("zip_preparing");
        ImGui::EndPopup();
        return;
    }
    if (a->zip_ask != APP_ZIP_ASKING && !writing) ImGui::CloseCurrentPopup();
    // a whole track has more files than the screen has rows: the list scrolls, and Write zip stays in view
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, ImGui::GetMainViewport()->Size.y * 0.55f));
    ImGui::BeginChild("zip_rows", ImVec2(0, 0), ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY);
    if (ImGui::BeginTable("zip_files", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("File");
        ImGui::TableSetupColumn("From");
        ImGui::TableSetupColumn("Size");
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < a->zip_table.count; ++i) {
            const ProvenanceRow &r = a->zip_table.row[i];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(r.path);
            ImGui::TableNextColumn();
            from_cell(r);
            ImGui::SameLine();
            help_marker(FROM_HELP[r.kind]);
            ui_probe(FROM_PROBE[r.kind]);
            ImGui::TableNextColumn();
            if (r.size < 1024) ImGui::Text("%zu B", r.size);
            else ImGui::Text("%zu KB", (r.size + 512) / 1024);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
    if (a->zip_table.problems > 0) ImGui::TextUnformatted("No zip while a file is not on the CD: point Settings > Sources at a whole copy of the CD.");
    ImGui::BeginDisabled(writing);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
    ImGui::InputText("Version", a->zip_version, sizeof a->zip_version);
    ui_probe("zip_version");
    ImGui::SameLine();
    help_marker("Write zip saves it in the card (mod.ini). A player who has an older version is offered this one as an update.");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 28.0f);
    ImGui::InputText("What is new", a->zip_notes, sizeof a->zip_notes);
    ui_probe("zip_notes");
    ImGui::SameLine();
    help_marker("The release notes of the zip to share, in one line. Leave it empty for none.");
    ImGui::EndDisabled();
    if (writing) ImGui::Text("Writing the zip... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    ImGui::BeginDisabled(writing || a->zip_table.problems > 0);
    const bool write = ImGui::Button("Write zip");
    ui_probe("zip_write");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(writing);
    const bool cancel = ImGui::Button("Cancel") || (!writing && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
    ui_probe("zip_cancel");
    ImGui::EndDisabled();
    if (write) app_zip_write_start(a);   // the dialog stays, saying so, until the zip is made
    else if (cancel) ImGui::CloseCurrentPopup(), app_zip_close(a);
    ImGui::EndPopup();
}

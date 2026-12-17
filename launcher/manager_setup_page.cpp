// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_setup_page.h"

#include "game/sys/data_check.h"
#include "game/sys/dialog_text.h"
#include "imgui.h"
#include "text_elided.h"
#include "tnfs_version.h"
#include "ui_probe.h"

#include <stdio.h>

void manager_copy_why(const SetupCopy *c, char *out, size_t cap)
{
    const CdInstallSnapshot *const s = &c->snap;
    out[0] = '\0';
    if (c->state == SETUP_COPY_FAILED) snprintf(out, cap, "%s", s->error);
    if (c->state != SETUP_COPY_REFUSED) return;
    if (s->state == CD_INSTALL_UNREADABLE) snprintf(out, cap, "That image cannot be read.");
    else if (s->check.first_different) snprintf(out, cap, "NFS_WIN.EXE is not the PC Special Edition's.");
    else if (!s->check.found) snprintf(out, cap, "The game's files are not there.");
    else snprintf(out, cap, "%d files are missing and %d are different.", s->check.missing, s->check.different);
}

namespace {

// step 1 with no copy of the CD: where it is, why the last one was not taken, and the question once it is copied
void give_game(Manager *m)
{
    if (m->copy.state == SETUP_COPY_ASK_USAGE) {
        ImGui::TextWrapped("%s", FIRST_RUN_USAGE_TEXT);
        const ImVec2 size(ImGui::GetFontSize() * 6.0f, 0.0f);   // Yes and No of the same weight
        if (ImGui::Button(FIRST_RUN_BUTTON_YES, size)) m->usage_answer = 1;
        ui_probe("setup_usage_yes");
        ImGui::SameLine();
        if (ImGui::Button(FIRST_RUN_BUTTON_NO, size)) m->usage_answer = 2;
        ui_probe("setup_usage_no");
        return;
    }
    char why[1500];
    manager_copy_why(&m->copy, why, sizeof why);
    if (why[0] != '\0') ImGui::TextWrapped("%s", why);
    ImGui::BeginDisabled(m->installing != 0);
    if (ImGui::Button("Choose folder...")) m->pick_cd_asked = 1;
    ui_probe("setup_choose");
    ImGui::SameLine();
    if (ImGui::Button("Choose ISO...")) m->pick_cd_asked = 2;
    ui_probe("setup_choose_iso");
    if (m->copy.state == SETUP_COPY_REFUSED && m->copy.snap.state == CD_INSTALL_UNEXPECTED && data_can_use_anyway(&m->copy.snap.check)) {
        ImGui::SameLine();
        if (ImGui::Button("Use anyway")) m->use_anyway_asked = 1;
        ui_probe("setup_use_anyway");
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("The Manager sends anonymous counts (version and system only).");
    ImGui::TextDisabled("To turn this off: Customize Spirited Drive, Miscellaneous, Updates and statistics.");
}

// once installed: where the program, the copy of the CD and the player's files are, each with its size and a button that opens it
void setup_folders(Manager *m)
{
    static const char *const LABEL[SETUP_FOLDERS] = { "Game installed in: ", "CD copy (game data): ", "Your data: " };
    static const char *const PROBE[SETUP_FOLDERS] = { "setup_open_game", "setup_open_data", "setup_open_user" };
    ImGui::Spacing();
    ImGui::Separator();
    for (int i = 0; i < SETUP_FOLDERS; ++i) {
        if (m->data.folder[i][0] == '\0') continue;
        const bool given = i == SETUP_FOLDER_DATA && m->data_given;
        ImGui::PushID(i);
        text_elided_after(given ? "Your game data: " : LABEL[i], m->data.folder[i]);
        if (given) ImGui::TextDisabled("(not copied by us)");
        else if (m->data.size[i][0] != '\0') ImGui::TextDisabled("%s", m->data.size[i]);
        if (given || m->data.size[i][0] != '\0') ImGui::SameLine();
        if (ImGui::Button("Open folder")) m->folder_wanted = i + 1;
        ui_probe(PROBE[i]);
        ImGui::PopID();
    }
}

}

// the four steps of a first install, ticked from the files
void manager_setup_page(Manager *m)
{
    static const char *const NAME[SETUP_STEPS] = { "Give it your game", "Check it", "Pick a mode", "Press Play" };
    static const char *const SAYS[SETUP_STEPS] = { "Your original CD (a folder or an .iso). We copy it; your disc is untouched. You can drop it on this window.",
                                                   "We make sure the copy is whole.", "Stock, Restored or Restomod. Change it any time.",
                                                   "The big button." };
    ImGui::TextDisabled("No boot disk needed.");
    for (int i = 0; i < SETUP_STEPS; ++i) {
        const bool done = m->setup.done[i] != 0, waits = i > 0 && !m->setup.done[i - 1];
        ImGui::BeginDisabled(waits);
        ImGui::Text("%s  %d  %s", done ? "[x]" : "[ ]", i + 1, NAME[i]);
        ImGui::Indent();
        ImGui::TextWrapped("%s", SAYS[i]);
        if (i == 0 && !m->setup.installed) give_game(m);
        ImGui::Unindent();
        ImGui::EndDisabled();
    }
    if (m->setup.installed) setup_folders(m);
    ImGui::TextDisabled("Versions: Manager %s", TNFS_VERSION);
    ImGui::Spacing();
#ifdef TNFS_CONTENT_PAGES
    ImGui::TextWrapped("Later: add cars and tracks on Mods, switch them on in an edition on Editions.");
#endif
}

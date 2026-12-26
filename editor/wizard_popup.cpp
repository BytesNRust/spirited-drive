// See wizard_popup.h.
#include "wizard_popup.h"

extern "C" {
#include "formats/car_piece.h"
#include "original_track.h"
#include "original_track_trace.h"
}
#include "formats/mod_ini.h"
#include "help_marker.h"
#include "imgui.h"
extern "C" {
#include "library.h"
#include "car_new_kit.h"
}
#include "panels.h"
#include "ui_probe.h"

#include <stdio.h>
#include <string.h>

namespace {

const ImVec4 BAD_TEXT(1.0f, 0.35f, 0.35f, 1.0f), WARN_TEXT(0.95f, 0.78f, 0.35f, 1.0f);

char g_why[OT_STEMS][160];   // why an original track cannot be a base ("" when it can), worked out when the window comes up
LibraryRow g_mine[LIBRARY_MAX];   // the workspace's projects, scanned when the window comes up
int g_mine_n;
char g_mine_from[APP_PATH];   // the workspace they were scanned in: another may be chosen with the window up

void base_label(int type, int base, char *out, size_t cap)
{
    if (type == WIZARD_CAR) {
        const char *word = car_piece_word_of_model(base);
        snprintf(out, cap, "%s", word != nullptr ? word : "");
    } else {
        const char *stem = original_track_stem(base);
        snprintf(out, cap, "The road of %s", stem != nullptr ? stem : "");
    }
}

// the originals a clone can copy
void originals_tab(App *a)
{
    Wizard *w = &a->wizard;
    char label[64];
    const bool whole = w->type == WIZARD_TRACK && w->whole != 0;
    if (whole) snprintf(label, sizeof label, "%s", wizard_whole_name(w->track));
    else base_label(w->type, w->base[w->type], label, sizeof label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Copy  ");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::BeginCombo("##base", label)) {
        for (int b = 0; whole && wizard_whole_name(b) != NULL; ++b) {
            if (ImGui::Selectable(wizard_whole_name(b), b == w->track)) w->track = b;
            if (b == w->track) ImGui::SetItemDefaultFocus();
            char probe[32];
            snprintf(probe, sizeof probe, "wizard_base_%d", b);
            ui_probe(probe);
        }
        for (int b = 0; !whole && b < wizard_bases(w->type); ++b) {
            const char *why = w->type == WIZARD_TRACK ? g_why[b] : "";
            base_label(w->type, b, label, sizeof label);
            ImGui::BeginDisabled(why[0] != '\0');
            if (ImGui::Selectable(label, b == w->base[w->type])) w->base[w->type] = b;
            if (b == w->base[w->type]) ImGui::SetItemDefaultFocus();   // the list opens where the choice is
            char probe[32];
            snprintf(probe, sizeof probe, "wizard_base_%d", b);
            ui_probe(probe);
            ImGui::EndDisabled();
            if (why[0] != '\0' && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", why);
        }
        ImGui::EndCombo();
    }
    ui_probe("wizard_base");
    ImGui::SameLine();
    help_marker(w->type == WIZARD_CAR ? "The new car starts as a copy of this car: its model, specs (handling), sound, dash and masks. Change them afterwards in the car's windows."
                : whole              ? "A new track that is a copy of this one, all of it."
                                     : "A new track that follows this CD track's road.");
    if (w->type != WIZARD_TRACK) return;
    if (ImGui::RadioButton("Trace only, Studio art", !whole)) w->whole = 0;
    ui_probe("wizard_road_only");
    ImGui::SameLine();
    help_marker("The CD track's bends, hills, width and banking, to a few centimetres. Its scenery, terrain and textures are Studio's own generic ones, and the CD's light and masks stay with "
                "the original track. Tracks of more than 599 segments (the long ones) cannot be made.");
    ImGui::SameLine();
    if (ImGui::RadioButton("Whole track", whole)) w->whole = 1;
    ui_probe("wizard_whole_track");
    ImGui::SameLine();
    help_marker("Every stage of Alpine, City or Coastal, or a whole circuit: road, scenery, pictures, light and masks, as files of your own. A stage races with that track's traffic; a circuit has none.");
}

// a project of this workspace that can be copied into one of `type`
bool mine_of(const LibraryRow &r, int type)
{
    return r.kind == (type == WIZARD_CAR ? LIBRARY_KIND_CAR : LIBRARY_KIND_TRACK) && r.origin != LIBRARY_ORIGIN_RETOUCH && r.origin != LIBRARY_ORIGIN_IMPORTED;   // an import's road is sealed
}

void mine_tab(App *a)
{
    Wizard *w = &a->wizard;
    char *chosen = w->mine[w->type];
    const char *shown = "Choose...";
    for (int i = 0; i < g_mine_n; ++i)
        if (mine_of(g_mine[i], w->type) && strcmp(g_mine[i].id, chosen) == 0) shown = g_mine[i].name;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Copy  ");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::BeginCombo("##mine", shown)) {
        for (int i = 0; i < g_mine_n; ++i) {
            const LibraryRow &r = g_mine[i];
            if (!mine_of(r, w->type)) continue;
            ImGui::PushID(r.dir);
            if (ImGui::Selectable(r.name, strcmp(r.id, chosen) == 0)) snprintf(chosen, sizeof w->mine[0], "%s", r.id);
            char probe[128];
            snprintf(probe, sizeof probe, "wizard_mine_%s", r.id);
            ui_probe(probe);
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ui_probe("wizard_mine");
    ImGui::SameLine();
    help_marker(w->type == WIZARD_CAR ? "A copy of one of your cars under a new name and id; the one you copy stays as it is. Only car kits can be copied."
                                      : "A copy of one of your tracks under a new name and id; the one you copy stays as it is.");
}

void base_tabs(App *a)
{
    if (!ImGui::BeginTabBar("##bases")) return;
    const bool originals = ImGui::BeginTabItem("Originals");
    ui_probe("wizard_tab_originals");
    if (originals) {
        a->wizard.tab = WIZARD_ORIGINALS;
        originals_tab(a);
        ImGui::EndTabItem();
    }
    const bool mine = ImGui::BeginTabItem("My projects");
    ui_probe("wizard_tab_mine");
    if (mine) {
        a->wizard.tab = WIZARD_MINE;
        mine_tab(a);
        ImGui::EndTabItem();
    }
    ImGui::BeginDisabled();   // Import (M7) brings this one
    if (ImGui::BeginTabItem("Importable sources")) ImGui::EndTabItem();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Coming later: add a source in Settings");
    ImGui::EndDisabled();
    ImGui::EndTabBar();
}

void name_rows(Wizard *w)
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Name");
    ImGui::SameLine();
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    if (ImGui::InputText("##name", w->name, sizeof w->name) && !w->id_typed) workspace_id_from_name(w->name, w->id, sizeof w->id, MOD_INI_ID_MAX);
    ui_probe("wizard_name");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Id  ");
    ImGui::SameLine();
    if (ImGui::InputText("##id", w->id, sizeof w->id)) w->id_typed = 1;
    ImGui::SameLine();
    help_marker(w->type == WIZARD_CAR ? "The id is the car's folder in the workspace's cars/. It is made from the name; type over it to choose another."
                                      : "The id is the track's folder in the workspace's tracks/. It is made from the name; type over it to choose another.");
}

const char *error_of(const App *a, WizardAct act)
{
    return act == WIZARD_NEW_CAR || act == WIZARD_NEW_EMPTY_CAR ? a->new_car_error : act == WIZARD_TRACK_FROM_ORIGINAL ? a->export_track_error : act == WIZARD_TRACK_WHOLE ? a->kit_error : act == WIZARD_CLONE_MINE ? a->clone_error : a->new_track_error;
}

// runs the creator of the choices made; 1 when the window is done (the creator opens the project, which may replace all of *a)
int create_project(App *a, const WizardCreate &c)
{
    const Wizard w = a->wizard;   // a copy: opening the project made starts the App's state again
    if (c.act == WIZARD_NEW_CAR) return app_new_car_named(a, w.name, w.id, car_piece_word_of_model(c.index));
    if (c.act == WIZARD_NEW_EMPTY_CAR) return app_new_car_named(a, w.name, w.id, CAR_NEW_EMPTY);
    if (c.act == WIZARD_TRACK_WHOLE) return app_new_track_kit(a, wizard_whole_from(c.index), w.name, w.id);
    if (c.act == WIZARD_TRACK_FROM_ORIGINAL) return app_export_original_track(a, original_track_stem(c.index), w.name, w.id);
    if (c.act == WIZARD_CLONE_MINE) return app_clone_named(a, w.type, w.mine[w.type], w.name, w.id);
    if (c.act != WIZARD_NEW_TRACK) return 0;
    a->new_circuit = w.circuit;
    if (a->workspace[0] != '\0') {
        const int made = app_new_track_named(a, w.name, w.id);
        a->new_circuit = 0;   // a refusal leaves no choice behind for another New
        return made;
    }
    app_ask(a, APP_ACT_NEW, "");   // no workspace: the folder is asked for
    return 1;
}

void new_project_popup(App *a)
{
    const bool clone = a->wizard.mode == WIZARD_CLONE;
    const char *const NAME = clone ? "Clone###wizard" : "New project###wizard";
    const bool want = a->wizard.open != 0 && a->confirm == APP_ACT_NONE && a->open_error[0] == '\0';
    if (want && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (!want) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    Wizard *w = &a->wizard;
    if (ImGui::IsWindowAppearing()) {
        for (int i = 0; i < OT_STEMS; ++i)
            if (original_track_exportable(a->export_src.cd, original_track_stem(i), g_why[i], sizeof g_why[i])) g_why[i][0] = '\0';
        // the track offered is one that can be copied
        for (int i = 0; g_why[w->base[WIZARD_TRACK]][0] != '\0' && i < OT_STEMS; ++i)
            if (g_why[i][0] == '\0') w->base[WIZARD_TRACK] = i;
    }
    if (ImGui::IsWindowAppearing() || strcmp(g_mine_from, a->workspace) != 0) {
        snprintf(g_mine_from, sizeof g_mine_from, "%s", a->workspace);
        g_mine_n = a->workspace[0] != '\0' ? library_scan(a->workspace, g_mine, LIBRARY_MAX) : 0;
    }
    if (ImGui::RadioButton("Car", w->type == WIZARD_CAR)) w->type = WIZARD_CAR;
    ui_probe("wizard_car");
    ImGui::SameLine();
    if (ImGui::RadioButton("Track", w->type == WIZARD_TRACK)) w->type = WIZARD_TRACK;
    ui_probe("wizard_track");
    ImGui::SameLine();
    help_marker(clone ? "A copy of one of the game's cars or tracks, or of one of your own, which appears beside it. To change one of the game's own instead (it replaces the original), use Retouch an original."
                      : "A new car or track of your own, empty, which appears beside the game's. The empty car is a plain box on wheels to shape and paint.");
    if (clone) base_tabs(a);
    const WizardCreate c = wizard_create(w);
    const bool folder_asked = c.act == WIZARD_NEW_TRACK && a->workspace[0] == '\0';
    const bool blocked = c.act == WIZARD_NOTHING || (a->workspace[0] == '\0' && !folder_asked);
    if (c.act == WIZARD_NEW_TRACK) {
        if (ImGui::RadioButton("Stage", !w->circuit)) w->circuit = 0;
        ui_probe("wizard_stage");
        ImGui::SameLine();
        if (ImGui::RadioButton("Circuit", w->circuit != 0)) w->circuit = 1;
        ui_probe("wizard_circuit");
        ImGui::SameLine();
        help_marker("A stage runs from A to B. A circuit is a loop raced over laps: it starts as a round road to reshape.");
    }
    if (!folder_asked) name_rows(w);
    if (a->workspace[0] == '\0') {
        ImGui::TextColored(WARN_TEXT, folder_asked ? "No workspace: Create asks for the track's folder." : "Choose a workspace first.");
        if (ImGui::Button("Choose a workspace...")) app_workspace_pick(a);
        ui_probe("wizard_workspace");
    }
    if (error_of(a, c.act)[0] != '\0') ImGui::TextColored(BAD_TEXT, "%s", error_of(a, c.act));
    ImGui::Spacing();
    const bool making = a->create.busy != 0;
    if (making) ImGui::Text("Creating... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    ImGui::BeginDisabled(blocked || making);
    bool create = ImGui::Button("Create");
    ui_probe("wizard_create");
    ImGui::EndDisabled();
    if (!blocked && !making && ImGui::IsKeyPressed(ImGuiKey_Enter, false)) create = true;
    ImGui::SameLine();
    ImGui::BeginDisabled(making);
    const bool cancel = ImGui::Button("Cancel") || (!making && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
    ui_probe("wizard_cancel");
    ImGui::EndDisabled();
    if (create) {   // a creator that writes files runs in a thread: the window stays, saying so, and app_create_poll closes it
        a->create.async = a->opening.async = 1;
        const bool done = create_project(a, c) != 0;
        a->create.async = a->opening.async = 0;
        if (done && !a->create.busy) a->wizard.open = 0;
    }
    if (cancel) a->wizard.open = 0;
    if (!a->wizard.open) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

bool opening_original(const App *a)
{
    return a->create.busy != 0 && (a->create.kind == APP_CREATE_TWEAK_CAR || a->create.kind == APP_CREATE_TWEAK_TRACK);
}

void opening_line()
{
    ImGui::Text("Opening the original... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    ui_probe("tweak_opening");
}

// an original opened from a Library card: its first opening copies it from the game's files, and the middle of the window says so (the Retouch window, when up, says it itself)
void tweak_opening_popup(App *a)
{
    static const char *const NAME = "Opening the original";
    const bool want = opening_original(a) && a->tweak_list == 0;
    if (want && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (want) opening_line();
    else ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// a track's mask PNGs are being made from its PSDs: the window waits, drawing
void masks_making_popup(App *a)
{
    static const char *const NAME = "Making the masks";
    const bool want = a->tmasks_making != 0;
    if (want && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (want) {
        ImGui::Text("Making the masks from the PSDs... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
        ui_probe("masks_making");
    } else
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// Retouch: Edit tweak's list, as it is, in the wizard's window
void retouch_popup(App *a)
{
    static const char *const NAME = "Retouch an original";
    const bool want = a->tweak_list != 0 && a->kind == APP_KIND_NONE && !a->wizard.open && !a->settings_dialog && a->confirm == APP_ACT_NONE && a->open_error[0] == '\0';
    if (want && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    const ImVec2 room = ImGui::GetMainViewport()->WorkSize;
    ImGui::SetNextWindowSize(ImVec2(room.x < 880.0f ? room.x - 40.0f : 840.0f, room.y - 40.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
    if (!want) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    if (!a->data_dir_ok) first_run_row(a);   // the list needs the game's files
    if (opening_original(a)) opening_line();
    ImGui::BeginDisabled(opening_original(a));
    tweak_list_view(a, ImGui::GetContentRegionAvail().x);
    ImGui::EndDisabled();
    if (a->status[0] != '\0') {
        ImGui::Dummy(ImVec2(0, 10));
        ImGui::TextWrapped("%s", a->status);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) a->tweak_list = 0, a->tweak_pick = -1;
    if (a->tweak_list == 0) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

}   // namespace

void wizard_popup(App *a)
{
    new_project_popup(a);
    retouch_popup(a);
    tweak_opening_popup(a);
    masks_making_popup(a);
}

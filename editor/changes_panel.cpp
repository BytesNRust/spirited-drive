// The Changes view of the Masks window (dep59 car editor): the masks of the open project against the game's own copy, read only (editor/mask_changes.h), and a button that puts the
// list on the clipboard for us to paste.
#include "panels.h"

#include "car_base_diff.h"
#include "step_nav.h"

extern "C" {
#include "mask_changes.h"
}

#include "help_marker.h"
#include "ui_probe.h"

#include <stdio.h>
#include <string.h>

namespace {

struct Compared {
    MaskChanges changes;
    char why[256] = "";
    bool have = false;
    char key_dir[APP_PATH] = "";
    unsigned key_generation = 0;
    int key_refresh = -1;
};

Compared compared;

}   // namespace

void masks_changes_section(App *a)
{
    const ExportCar *oc = car_race_original_of(&a->car);
    if (oc == nullptr || !a->car.has_masks_dir) return;   // only a car of the game has a copy of the game's to be compared with
    static int refresh = 0;
    char project[APP_PATH], game[APP_PATH];
    car_project_masks_dir(&a->car, project, sizeof project);
    snprintf(game, sizeof game, "%s/car_masks/%s", a->export_src.data, oc->folder);
    if (!compared.have || strcmp(compared.key_dir, a->dir) != 0 || compared.key_generation != a->mask.generation || compared.key_refresh != refresh) {
        const ExportCar *original = car_race_original_of(&a->car);
        auto compare = original != nullptr && original->model == EXPORT_WARRIOR_MODEL ? mask_changes_compare_first : mask_changes_compare;
        compared.have = compare(project, game, &compared.changes, compared.why, sizeof compared.why) != 0;
        snprintf(compared.key_dir, sizeof compared.key_dir, "%s", a->dir);
        compared.key_generation = a->mask.generation;
        compared.key_refresh = refresh;
    }
    if (ImGui::Button("Re-scan changes vs game repo")) ++refresh;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Read the files again (after your picture editor wrote one)");
    if (!compared.have) {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "No game masks to compare with");   // the state in sight; the folder it looked in is behind the (?)
        ImGui::SameLine();
        help_marker(compared.why);
        return;
    }
    const MaskChanges &c = compared.changes;
    ImGui::SameLine();
    if (ImGui::Button("Copy list of changed files to clipboard")) {
        char text[4096];
        mask_changes_text(&c, oc->folder, text, sizeof text);
        ImGui::SetClipboardText(text);
        snprintf(a->status, sizeof a->status, "copied the list of changed masks (%d changed, %d new, %d missing)", c.changed, c.added, c.missing);
    }
    ImGui::TextWrapped("car_masks/%s against the game's: %d changed, %d new, %d missing, %d unchanged", oc->folder, c.changed, c.added, c.missing, c.unchanged);
    for (int i = 0; i < c.count; ++i) {
        const MaskChange &m = c.item[i];
        if (m.kind == MC_UNCHANGED) continue;
        char row[512];
        if (m.kind == MC_CHANGED) {
            int n = snprintf(row, sizeof row, "changed  %s  %d texels", m.file, m.texels);
            if (m.note[0] != '\0') n += snprintf(row + n, sizeof row - (size_t)n, " (%s)", m.note);
            const char *sep = "  ";
            for (int k = 0; k < ME_CLASSES && n < (int)sizeof row - 40; ++k)
                if (m.gained[k] > 0) n += snprintf(row + n, sizeof row - (size_t)n, "%s%s +%d", sep, mask_edit_class(k)->tag, m.gained[k]), sep = ", ";
            for (int k = 0; k < ME_CLASSES && n < (int)sizeof row - 40; ++k)
                if (m.lost[k] > 0) n += snprintf(row + n, sizeof row - (size_t)n, "%s%s -%d", sep, mask_edit_class(k)->tag, m.lost[k]), sep = ", ";
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.78f, 0.35f, 1.0f));   // wrapped: a long row of classes is not cut by a narrow panel
            ImGui::TextWrapped("%s", row);
            ImGui::PopStyleColor();
        } else if (m.kind == MC_NEW) {
            ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "new      %s", m.file);
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "missing  %s", m.file);
        }
    }
    if (c.changed + c.added + c.missing == 0) ImGui::TextDisabled("Every mask is the game's own.");
}

// a clone's or an import's files against the CD, as the zip's table sees them (app_zip_compare): made on the button, shown until the project is closed
static void cd_compare_section(App *a)
{
    ImGui::BeginDisabled(a->zip_ask != APP_ZIP_NONE);
    if (ImGui::Button("Compare")) app_zip_compare(a);
    ui_probe("changes_compare");
    ImGui::EndDisabled();
    ImGui::SameLine();
    help_marker("Builds the project as Deliver > Zip does and lists the files that are yours or changed against the game's CD. The CD's files you have not changed are only counted. No zip is written.");
    if (!a->compare_have) return;
    ImGui::TextWrapped("%zu files yours or changed, %d of the CD's unchanged (as of the last Compare)", a->compare_count, a->compare_unchanged);
    // the CD's files that changed (or are gone) first: they are what the author looks for, among many files of their own
    for (int own = 0; own < 2; ++own)
        for (size_t i = 0; i < a->compare_count; ++i) {
            const ProvenanceRow &r = a->compare[i];
            if ((r.kind == PROVENANCE_OWN) != (own == 1)) continue;
            if (r.kind == PROVENANCE_PATCHED) ImGui::TextColored(ImVec4(0.95f, 0.78f, 0.35f, 1.0f), "changed  %s", r.path);
            else if (r.kind == PROVENANCE_OWN) ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "yours    %s", r.path);
            else ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "missing  %s", r.cd_path);
        }
}

// a car clone against the car it was cloned from: the card and the handling that differ, a click to the step that edits one. Nothing for a project without a base
static void base_section(App *a)
{
    handling_load(a);
    if (a->handling == nullptr || car_handling_base(a->handling) == nullptr) return;
    static CarBorn born;   // read from the game's files once a project
    static char key[APP_PATH] = "", word[16] = "";
    static bool have = false;
    if (strcmp(key, a->dir) != 0 || strcmp(word, car_handling_base(a->handling)) != 0) {
        snprintf(key, sizeof key, "%s", a->dir);
        snprintf(word, sizeof word, "%s", car_handling_base(a->handling));
        char cars[APP_PATH];
        snprintf(cars, sizeof cars, "%s/cars", a->workspace);
        have = car_base_born(a->export_src.cd, cars, word, &born) != 0;
    }
    if (!have) return;
    static CarBaseRow rows[CAR_BASE_ROWS];
    const int n = car_base_diff(&a->edit.now, &born, a->handling, rows, CAR_BASE_ROWS);
    ImGui::Text("Against the base car (%s)", word);
    if (n == 0) {
        ImGui::TextDisabled("Same as the base");
        ui_probe("base_same");
    }
    for (int i = 0; i < n; ++i) {
        const CarBaseRow &r = rows[i];
        ImGui::PushID(i);
        const char *step = r.field == -1 || r.field == CE_ABS || r.field == CE_TRACTION ? "Handling" : r.field == CE_SOUND_FROM ? "Sound" : "Card";
        if (ImGui::Selectable(r.text)) step_nav_select(a, step);
        char probe[48];
        if (r.field >= 0) snprintf(probe, sizeof probe, "base_row_card_%s", car_edit_key(r.field));
        else snprintf(probe, sizeof probe, "base_row_handling_%s", handling_key(r.setting));
        ui_probe(probe);
        ImGui::PopID();
    }
    ImGui::Separator();
}

// the Changes panel, along the bottom: what the open project has changed against its base (the game's own masks, a car's or a track's), one panel for the cars and the tracks
void changes_panel(App *a)
{
    if (ImGui::Begin(PANEL_CHANGES, nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {   // docked into a saved layout, it does not take the front from Problems
        const bool car = a->kind == APP_KIND_CAR && car_race_original_of(&a->car) != nullptr && a->car.has_masks_dir;
        const bool track = a->kind != APP_KIND_CAR && a->tmask_changes_have;
        const bool kit = a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT || (a->kind == APP_KIND_CAR && app_car_is_kit(a) && !app_car_is_original(a));
        if (car) masks_changes_section(a);
        else if (kit) {
            if (a->kind == APP_KIND_CAR && !app_car_is_original(a)) base_section(a);
            cd_compare_section(a);
        }
        else if (track) track_masks_changes_section(a);
        else {
            ImGui::TextDisabled("Nothing to compare");
            ImGui::SameLine();
            help_marker("Changes shows what a project of one of the game's own cars or tracks has changed against the game's masks, and what a clone or an import has against the game's CD. This project has no base to compare with.");
        }
    }
    ImGui::End();
}

// The pictures of a whole track (kit_art.h): pick the stage and the bank, look at a picture, open it in the system's program for PNG, put
// the original's back. A bank is read when it is picked, never at each frame; "Read again" sees what another program saved.
#include "panels.h"

#include "app.h"
#include "app_kit_track_psd.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

#include <cstdio>
#include <cstring>

const char *const PANEL_KIT_ART = "Pictures";

namespace {

enum { TRACK_ART_PART = 2 };   // formats/track_kit_paths.h: art/day-english

void pickers(App *a, int *stage, int *part)
{
    if (a->kind == APP_KIND_TRACK) {   // a track made from scratch: one road, one bank of pictures, nothing to pick
        *stage = 1, *part = TRACK_ART_PART;
        return;
    }
    int parts[KIT_ART_BANKS];
    const int stages = kit_art_stages(a->dir);
    char label[32];
    kit_art_stage_name(app_kit_circuit(a), *stage, label, sizeof label);
    ImGui::SetNextItemWidth(120);
    if (ImGui::BeginCombo("##kit_art_stage", label)) {
        for (int n = 1; n <= stages; ++n) {
            kit_art_stage_name(app_kit_circuit(a), n, label, sizeof label);
            if (ImGui::Selectable(label, n == *stage)) *stage = n;
            char probe[32];
            snprintf(probe, sizeof probe, "kit_art_stage_%d", n);
            ui_probe(probe);
        }
        ImGui::EndCombo();
    }
    ui_probe("kit_art_stage");
    ImGui::SameLine();
    const int banks = kit_art_banks(a->dir, *stage, parts, KIT_ART_BANKS);
    bool has = false;
    for (int i = 0; i < banks; ++i) has = has || parts[i] == *part;
    if (!has && banks > 0) *part = parts[0];
    ImGui::SetNextItemWidth(180);
    if (ImGui::BeginCombo("##kit_art_bank", kit_art_bank_name(*part))) {
        for (int i = 0; i < banks; ++i)
            if (ImGui::Selectable(kit_art_bank_name(parts[i]), parts[i] == *part)) *part = parts[i];
        ImGui::EndCombo();
    }
    ui_probe("kit_art_bank");
}

void list(App *a)
{
    if (ImGui::BeginChild("##kit_art_list", ImVec2(260, 0), ImGuiChildFlags_Borders)) {
        ImGuiListClipper clip;
        clip.Begin(a->kart.art.count);
        while (clip.Step())
            for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
                const KitPicture &p = a->kart.art.item[i];
                char row[KIT_ART_NAME + 16], probe[32];
                snprintf(row, sizeof row, "%s%s", p.name, p.added ? "  (added)" : p.changed ? "  (changed)" : "");
                if (ImGui::Selectable(row, i == a->kart.sel)) {
                    if (i != a->kart.sel) a->tex_png[0] = '\0';   /* a PNG chosen for one picture does not go into another */
                    app_kit_art_pick(a, i);
                }
                snprintf(probe, sizeof probe, "kit_art_picture_%d", i);
                ui_probe(probe);
                if (p.changed && i == a->kart.sel) ui_probe("kit_art_changed");
            }
    }
    ImGui::EndChild();
}

/* Replace, Resize and Add: a PNG of the author's, or the picture that is there, at the size asked for */
void change(App *a)
{
    path_field(a, "PNG", "a picture to put in", a->tex_png, sizeof a->tex_png, 4, "kit_art_replace_png");
    ImGui::BeginDisabled(a->tex_png[0] == '\0');
    ImGui::BeginDisabled(a->kart.sel < 0);
    if (ImGui::Button("Replace")) app_kit_art_set(a, 1, 0, 0);
    ui_probe("kit_art_replace");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Add")) app_kit_art_add(a);
    ui_probe("kit_art_add");
    ImGui::SameLine();
    const bool road = a->kart.sel >= 0 && a->kart.sel < a->kart.art.count && strncmp(a->kart.art.item[a->kart.sel].name, "c0/", 3) == 0;
    ImGui::BeginDisabled(!road);
    if (ImGui::Button("Add road texture")) app_kit_art_add_road(a);
    ui_probe("kit_art_add_road");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(a->kart.sel < 0);
    ImGui::SetNextItemWidth(60);
    ImGui::InputInt("##kit_art_w", &a->kart.new_w, 0, 0);
    ui_probe("kit_art_size_w");
    ImGui::SameLine();
    ImGui::TextUnformatted("x");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(60);
    ImGui::InputInt("##kit_art_h", &a->kart.new_h, 0, 0);
    ui_probe("kit_art_size_h");
    ImGui::SameLine();
    if (ImGui::Button("Resize")) app_kit_art_set(a, a->tex_png[0] != '\0', a->kart.new_w, a->kart.new_h);
    ui_probe("kit_art_resize");
    ImGui::EndDisabled();
    if (a->kind != APP_KIND_TRACK) {
        ImGui::SameLine();
        bool all = a->kart.all_banks != 0;
        if (ImGui::Checkbox("In every bank", &all)) a->kart.all_banks = all ? 1 : 0;
        ui_probe("kit_art_all_banks");
    }
    ImGui::SameLine();
    help_marker("Replace puts your PNG in at the picture's size; Resize changes the size, with your PNG when the box has one. The colours are the nearest of the picture's "
                "palette, and Revert puts the original back. In every bank makes Replace and Resize take the same picture of every bank of the stage (day, dusk, mirror, rally), "
                "each in its own colours; a bank that refuses leaves all as they were. A dusk picture replaced with a day picture's PNG is a day picture at dusk: keep it off to paint each bank.  A PNG with no transparency loses the picture's see-through parts. "
                "Add puts your PNG in as a new roadside picture in every bank of the stage, at its own size, with a new object kind that shows it; Revert takes it out. "
                "Add road texture makes a new one in every bank like the road picture picked, at its sizes, for the road's texture fields to name; Revert takes out the last one added. A bank takes one only while the game's file stays under 1.4 MB: when it does not, the window says what it needs and what is left (about a third of the CD's roads, the Alpine, City and Coastal stages, have the room); a circuit keeps the CD's one road bank and takes none. "
                "The game reads about 1.4 MB of a bank: the build refuses a larger one.");
}

void picked(App *a, ImTextureID picture)
{
    ImGui::BeginGroup();
    const bool any = a->kart.sel >= 0;
    ImGui::BeginDisabled(!any);
    if (ImGui::Button("Open in external editor")) app_kit_art_open(a);
    ui_probe("kit_art_open");
    ImGui::SameLine();
    ImGui::BeginDisabled(!any || !a->kart.art.item[a->kart.sel].changed);
    if (ImGui::Button("Revert to the original")) app_kit_art_revert(a);
    ui_probe("kit_art_revert");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if (a->kind == APP_KIND_KIT) {
        ImGui::SameLine();
        ImGui::BeginDisabled(app_kit_track_psd_working() != 0);
        if (ImGui::Button("Make texture PSDs")) app_kit_track_psd_make_all(a, a->kart.stage);
        ui_probe("kit_art_psds");
        ImGui::EndDisabled();
        ImGui::SameLine();
        help_marker("A PSD for every texture of the road and the roadside of this stage that has none, in stage<n>/art-source/textures: paint its \"texture\" layer for the picture "
                    "and its \"mask\" layer for the headlight reflections. Saving it makes the stage's day pictures and masks again.");
    }
    change(a);
    if (picture != 0 && a->kart.w > 0 && a->kart.h > 0) {
        const ImVec2 room = ImGui::GetContentRegionAvail();
        float scale = room.x / static_cast<float>(a->kart.w);
        if (room.y / static_cast<float>(a->kart.h) < scale) scale = room.y / static_cast<float>(a->kart.h);
        if (scale > 4) scale = 4;
        ImGui::Text("%d x %d", a->kart.w, a->kart.h);
        ImGui::Image(picture, ImVec2(static_cast<float>(a->kart.w) * scale, static_cast<float>(a->kart.h) * scale));
        ui_probe("kit_art_preview");
    }
    ImGui::EndGroup();
}

}   // namespace

void kit_art_panel(App *a, ImTextureID picture)
{
    if (ImGui::Begin(PANEL_KIT_ART)) {
        int stage = a->kart.scanned ? a->kart.stage : 1, part = a->kart.scanned ? a->kart.part : 0;
        pickers(a, &stage, &part);
        app_kit_art_show(a, stage, part);
        ImGui::SameLine();
        if (ImGui::Button("Read again")) app_kit_art_reread(a);
        ui_probe("kit_art_reload");
        ImGui::SameLine();
        ImGui::Text("%d changed", a->kart.art.changed);
        ImGui::SameLine();
        help_marker(a->kind == APP_KIND_TRACK ? "The pictures of the track, PNG files in the project (stage1/art). Keep their colours; change a size with Resize, not by painting. Add puts your PNG in as a new roadside picture "
                    "that the Edges and scenery step's objects can show; Revert takes it out. Drive and Deliver > Zip put them in the track." : "The pictures are PNG files in the project's stage folders, one bank for each time of day and variant. Keep their colours; change a size with Resize, not by painting: "
                    "Drive and Deliver > Zip put them in the track.");
        list(a);
        ImGui::SameLine();
        picked(a, picture);
    }
    ImGui::End();
}

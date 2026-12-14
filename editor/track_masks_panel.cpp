// The Masks panel of an original track (dep103): a row for each texture that has a mask, with its state; a click shows the mask over the texture, read-only. The PSDs generate the
// PNGs the game reads (track_masks.h); a PNG edited by hand is kept as it is and says so, with Regenerate from PSD.
#include "panels.h"
#include "ui_probe.h"

#include "help_marker.h"

#include <stdio.h>

const char *const PANEL_TRACK_MASKS = "Track masks";

namespace {

// a size from the room the window leaves, kept between lo and hi; a window not laid out yet can report an infinite or no room, and ImGui's own sums would turn that into NaN
float bounded(float v, float lo, float hi)
{
    return v > lo ? (v < hi ? v : hi) : lo;
}

ImVec4 state_colour(TrackMaskState s)
{
    if (s == TM_EDITED || s == TM_BAD) return ImVec4(1.0f, 0.75f, 0.25f, 1.0f);
    if (s == TM_EMPTY || s == TM_NONE) return ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    return ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

void summary(const TrackMasks &m)
{
    int n[8] = { 0 };
    for (int i = 0; i < m.count; ++i) ++n[m.row[i].state];
    ImGui::Text("%d texture%s: %d with mask", m.count, m.count == 1 ? "" : "s", n[TM_OK]);
    if (n[TM_NONE] > 0) ImGui::SameLine(), ImGui::TextDisabled("%d without mask", n[TM_NONE]);
    if (n[TM_PNG_SOURCE] > 0) ImGui::SameLine(), ImGui::TextDisabled("%d PNG only", n[TM_PNG_SOURCE]);
    if (n[TM_EMPTY] > 0) ImGui::SameLine(), ImGui::TextDisabled("%d PSD not painted", n[TM_EMPTY]);
    if (n[TM_EDITED] > 0) ImGui::SameLine(), ImGui::TextColored(state_colour(TM_EDITED), "%d edited by hand", n[TM_EDITED]);
    if (n[TM_BAD] > 0) ImGui::SameLine(), ImGui::TextColored(state_colour(TM_BAD), "%d unreadable", n[TM_BAD]);
}

// a PSD with nothing painted in its mask and no PNG beside it
bool unpainted_row(const TrackMaskRow &r)
{
    return r.state == TM_EMPTY && !r.has_png;
}

// one table row of texture i
// the folders of the open masks as the panel names them: a whole track's stage has its own (track_masks_folders)
const char *psd_folder(const App *a) { return a->kind == APP_KIND_KIT ? "masks-psd" : "art-source/masks"; }
const char *png_folder(const App *a) { return a->kind == APP_KIND_KIT ? "masks" : "art-generated/track_masks"; }

void mask_row(App *a, int i)
{
    const TrackMaskRow &r = a->tmasks.row[i];
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::PushID(i);
    if (ImGui::Selectable(r.name, a->tmask_sel == i, ImGuiSelectableFlags_SpanAllColumns)) app_track_mask_select(a, i);
    char scope[16];
    snprintf(scope, sizeof scope, "tmask%d", i);
    ui_probe_scope(scope);
    ui_probe("row");
    ui_probe_scope("");
    ImGui::PopID();
    ImGui::TableNextColumn();
    if (r.width > 0) ImGui::Text("%dx%d", r.width, r.height);
    ImGui::TableNextColumn();
    if (r.state == TM_NONE) ImGui::TextDisabled("-");
    else ImGui::Text("%d", r.reflective);
    if (r.lamps > 0) ImGui::SameLine(0, 4), ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.0f, 1.0f), "+%d lamp", r.lamps);
    ImGui::TableNextColumn();
    ImGui::TextColored(state_colour(r.state), "%s", track_mask_state_text(r.state));
    if (r.note[0] != '\0' && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", r.note);
    else if (r.state == TM_NONE && ImGui::IsItemHovered())
        ImGui::SetTooltip("This texture has no mask. To give it one, save a PSD named %s.psd in the track's %s folder, with a layer named mask where the shiny parts are painted;\nStudio makes the PNG from it by itself.", r.name, psd_folder(a));
}

// the buttons above the table, as the car's Masks tab has them: the two folders in the Finder, the PNGs made again from the PSDs (asking before replacing what was edited by hand), and a new scan
void actions(App *a)
{
    char edited[200];
    const int n_edited = app_track_masks_edited_names(a, edited, sizeof edited);
    if (ImGui::Button("Show PSD folder")) app_track_masks_reveal(a, 1);
    ui_probe("tmask_show_psd");
    ImGui::SetItemTooltip("Shows the folder with the track's mask PSDs (%s) in the Finder. The PSDs are never written.", psd_folder(a));
    ImGui::SameLine();
    if (ImGui::Button("Show masks folder")) app_track_masks_reveal(a, 0);
    ui_probe("tmask_show_png");
    ImGui::SetItemTooltip("Shows the folder with the PNGs the game reads (%s) in the Finder.", png_folder(a));
    ImGui::SameLine();
    const bool pending = a->tmasks.to_make > 0 || n_edited > 0;
    ImGui::BeginDisabled(!pending);
    if (ImGui::Button("Update masks from PSD")) {
        if (n_edited > 0) ImGui::OpenPopup("Replace edited masks?");   // asks before replacing what was edited by hand
        else app_track_masks_update(a, 0);
    }
    ui_probe("tmask_update");
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", pending ? "Makes the PNGs again from the PSDs that are newer than them. The PSDs are never written.\nA PNG edited by hand is not replaced without asking first."
                                        : "Every PNG is up to date with its PSD.");
    ImGui::SameLine();
    if (ImGui::Button("Re-scan")) app_track_masks_rescan(a);
    ui_probe("tmask_rescan");
    ImGui::SetItemTooltip("%s", a->kind == APP_KIND_KIT ? "Reads the folders again (after your picture editor wrote a file)." : "Reads the folders again (after your picture editor wrote a file) and compares the masks with the game repo's.");
    if (ImGui::BeginPopupModal("Replace edited masks?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        if (n_edited == 0) ImGui::CloseCurrentPopup();   // nothing left to ask about
        ImGui::TextWrapped("%s edited by hand: %s.", n_edited == 1 ? "This mask is" : "These masks are", edited);
        ImGui::TextWrapped("Replace %s with what the PSD makes (the changes made by hand are lost), or keep %s as %s.", n_edited == 1 ? "it" : "them", n_edited == 1 ? "it" : "them", n_edited == 1 ? "it is" : "they are");
        if (ImGui::Button("Replace")) app_track_masks_update(a, 1), ImGui::CloseCurrentPopup();
        ui_probe("tmask_all_replace");
        ImGui::SameLine();
        if (ImGui::Button("Keep")) app_track_masks_update(a, 0), ImGui::CloseCurrentPopup();   // the other PSDs are converted, the edited PNGs stay
        ui_probe("tmask_all_keep");
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();   // nothing is converted
        ui_probe("tmask_all_cancel");
        ImGui::EndPopup();
    }
}

}   // namespace

// the PNGs against the game repo's: a line for each that changed or is new (read when the folder was scanned, not now)
void track_masks_changes_section(App *a)
{
    if (!a->tmask_changes_have) return;
    const OriginalPublish &p = a->tmask_changes;
    if (ImGui::Button("Copy list of changed files to clipboard")) {
        char text[4096];
        app_track_masks_changes_text(a, text, sizeof text);
        ImGui::SetClipboardText(text);
        snprintf(a->status, sizeof a->status, "copied the list of changed masks (%d changed, %d new)", p.changed, p.added);
    }
    ui_probe("tmask_copy_list");
    ImGui::TextWrapped("track_masks against the game's: %d changed, %d new, %d unchanged", p.changed, p.added, p.same);
    for (int i = 0; i < p.count; ++i) {
        const OriginalPublishItem &it = p.item[i];
        if (it.state == OT_SAME) continue;
        if (it.state == OT_NEW) ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "new      %s", it.file);
        else if (it.lines_added < 0) ImGui::TextColored(state_colour(TM_EDITED), "changed  %s", it.file);
        else ImGui::TextColored(state_colour(TM_EDITED), "changed  %s  +%d -%d texels", it.file, it.lines_added, it.lines_removed);
    }
    if (p.changed + p.added == 0) ImGui::TextDisabled("Every mask is the game's own.");
}


void track_masks_panel(App *a, ImTextureID picture)
{
    if (!ImGui::Begin(PANEL_TRACK_MASKS)) {
        ImGui::End();
        return;
    }
    if (a->kind == APP_KIND_KIT) {   // a whole track's masks are its stages'
        const int stages = kit_art_stages(a->dir);
        char now[16];
        kit_art_stage_name(app_kit_circuit(a), a->tmask_stage + 1, now, sizeof now);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
        if (ImGui::BeginCombo("##tmaskstage", now)) {
            for (int i = 0; i < stages; ++i) {
                char name[16];
                kit_art_stage_name(app_kit_circuit(a), i + 1, name, sizeof name);
                if (ImGui::Selectable(name, i == a->tmask_stage)) app_track_masks_stage(a, i);
            }
            ImGui::EndCombo();
        }
        ui_probe("tmask_stage");
    }
    const TrackMasks &m = a->tmasks;
    summary(m);
    ImGui::SameLine();
    char help[640];
    snprintf(help, sizeof help,
             "The PSDs (%s) make the PNGs the game reads (%s), on their own when a PSD changes. A texture with a PNG and no PSD uses the PNG. "
             "A PSD with nothing painted in its mask layer is not used. A PNG edited by hand is kept until you press Update this mask from its PSD. Click a row to see its mask over the texture.",
             psd_folder(a), png_folder(a));
    help_marker(help);
    actions(a);
    bool only = a->tmask_masked_only != 0;
    if (ImGui::Checkbox("With mask only", &only)) a->tmask_masked_only = only;
    ui_probe("tmask_only");
    ImGui::SetItemTooltip("Hides the textures that have no mask, leaving the list of those that do.");
    {   // beside the switch, above the table: always on screen, whatever the panel's height (the selected texture's detail is below the table, past the fold in a short panel)
        const bool pick = a->tmask_sel >= 0 && a->tmask_sel < m.count && !m.row[a->tmask_sel].has_psd;
        ImGui::SameLine();
        ImGui::BeginDisabled(!pick);
        if (ImGui::Button("Create PSD")) app_track_mask_create_psd(a);
        ImGui::EndDisabled();
        ui_probe("tmask_create_psd");
        ImGui::SetItemTooltip("Makes the layered PSD of the selected texture in %s: the texture on a locked layer and an empty mask layer over it, to paint what is reflective.\nOnly a texture with no PSD; a PSD that is already there is never replaced.", psd_folder(a));
    }
    if (a->tmask_note[0] != '\0') ImGui::TextWrapped("%s", a->tmask_note);
    if (m.count == 0) {
        ImGui::TextDisabled("This track has no textures or masks to list.");
        ImGui::End();
        return;
    }
    if (ImGui::BeginTable("##trackmasks", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Borders, ImVec2(0, bounded(ImGui::GetContentRegionAvail().y * 0.42f, 120.0f, 600.0f)))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        // widths from the font, not pixels, so a narrow window (the laptop's 854 px) still reads every column: Texture is as wide as a texture's name; the «Not painted
        // yet (N)» line overflows its cell (NoClip) over the empty ones of its row; Size and Mask take their numbers, and State the rest
        const float pad = 2 * ImGui::GetStyle().CellPadding.x;
        ImGui::TableSetupColumn("Texture", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoClip, ImGui::CalcTextSize("scenery_00").x + ImGui::GetFrameHeight() + pad);
        ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("256x256").x + pad);
        ImGui::TableSetupColumn("Shiny px", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Shiny px").x + pad);
        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        if (ImGui::TableGetHoveredColumn() == 2) ImGui::SetTooltip("Shiny px: how many pixels of the texture's mask shine (the reflections of the wet road, the windows and the signs).\nA lamp's pixels are counted apart, as \"+N lamp\".");
        int unpainted = 0;
        for (int i = 0; i < m.count; ++i) unpainted += unpainted_row(m.row[i]) ? 1 : 0;
        for (int i = 0; i < m.count; ++i)
            if (!unpainted_row(m.row[i]) && !(a->tmask_masked_only && m.row[i].state == TM_NONE)) mask_row(a, i);
        if (unpainted > 0) {   // PSDs with no mask painted and no PNG: one closed header line at the bottom, open on click
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            char head[48];
            snprintf(head, sizeof head, "Not painted yet (%d)", unpainted);
            const bool open_unpainted = ImGui::TreeNodeEx(head, ImGuiTreeNodeFlags_SpanAllColumns);
            ui_probe("tmask_unpainted");
            if (open_unpainted) {
                for (int i = 0; i < m.count; ++i)
                    if (unpainted_row(m.row[i])) mask_row(a, i);
                ImGui::TreePop();
            }
        }
        ImGui::EndTable();
    }
    const int sel = a->tmask_sel;
    if (sel >= 0 && sel < m.count) {
        const TrackMaskRow &r = m.row[sel];
        ImGui::Text("%s", r.name);
        if (r.has_psd && r.state != TM_EMPTY && r.state != TM_BAD) {
            ImGui::SameLine();
            if (ImGui::SmallButton("Update this mask from its PSD")) {
                if (r.state == TM_EDITED) ImGui::OpenPopup("Replace the edited mask?");   // asks before replacing what was edited by hand
                else app_track_mask_regenerate(a);
            }
            ui_probe("tmask_regen");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Makes this PNG again from its PSD. A PNG edited by hand is not replaced without asking first.");
        }
        if (ImGui::BeginPopupModal("Replace the edited mask?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
            if (r.state != TM_EDITED) ImGui::CloseCurrentPopup();   // nothing left to ask about
            ImGui::TextWrapped("The mask %s was edited by hand.", r.name);
            ImGui::TextWrapped("Replace it with what its PSD makes (the changes made by hand are lost), or keep it as it is.");
            if (ImGui::Button("Replace")) app_track_mask_regenerate(a), ImGui::CloseCurrentPopup();
            ui_probe("tmask_replace");
            ImGui::SameLine();
            if (ImGui::Button("Keep")) ImGui::CloseCurrentPopup();   // the PNG stays as it is
            ui_probe("tmask_keep");
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();   // nothing is done
            ui_probe("tmask_cancel");
            ImGui::EndPopup();
        }
        if (picture != 0 && a->tmask_w > 0) {
            // as wide as the panel, but no taller than what is left of it: the picture shrinks to fit and never runs past the panel's bottom edge (the whole mask is seen without scrolling)
            const float room_w = bounded(ImGui::GetContentRegionAvail().x, 16.0f, 4096.0f), room_h = bounded(ImGui::GetContentRegionAvail().y, 16.0f, 4096.0f);
            const float aspect = static_cast<float>(a->tmask_w) / static_cast<float>(a->tmask_h);
            float w = room_w < room_h * aspect ? room_w : room_h * aspect;
            if (w > 4.0f * static_cast<float>(a->tmask_w)) w = 4.0f * static_cast<float>(a->tmask_w);   // a small board is not blown up past 4x
            ImGui::Image(picture, ImVec2(w, w / aspect));
            ui_probe("tmask_picture");
        }
    }
    ImGui::End();
}

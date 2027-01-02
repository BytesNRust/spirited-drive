// The Studio's colour swatch (colour_edit.h).
#include "colour_edit.h"

#include "imgui_internal.h"   // the item in hand, the picker's window
#include "ui_probe.h"

namespace {

// the picker's square and hue bar, named for the input script (ImGui::ColorPicker4 lays them out so)
void probe_picker(const ImGuiWindow *w)
{
    const ImGuiStyle &style = ImGui::GetStyle();
    const ImVec2 at = w->DC.CursorStartPos;
    const float bar = ImGui::GetFrameHeight(), side = bar * 12.0f - (bar + style.ItemInnerSpacing.x);
    ui_probe_rect("picker_shades", at.x, at.y, side, side);
    ui_probe_rect("picker_hue", at.x + side + style.ItemInnerSpacing.x, at.y, bar, side);
}

// whether the swatch just drawn has its picker's hue bar held: ColorEdit3 takes its open picker's active item as its own
bool hue_held(const ImGuiContext &g)
{
    if (g.ActiveId == 0 || g.ActiveIdWindow == nullptr || g.LastItemData.ID != g.ActiveId) return false;
    return g.ActiveId == ImHashStr("hue", 0, ImHashStr("##picker", 0, g.ActiveIdWindow->ID));
}

}  // namespace

bool colour_edit(const char *label, float rgb[3], ImGuiColorEditFlags flags)
{
    bool changed = ImGui::ColorEdit3(label, rgb, flags | ImGuiColorEditFlags_PickerHueBar);
    ImGuiContext &g = *ImGui::GetCurrentContext();
    if (rgb[0] == rgb[1] && rgb[1] == rgb[2] && hue_held(g)) {   // white, a grey or black has no saturation: the hue alone would change nothing, so it comes in full
        const float hue = g.ColorEditSavedHue, bright = rgb[0] > 0.0f ? rgb[0] : 1.0f;
        ImGui::ColorConvertHSVtoRGB(hue, 1.0f, bright, rgb[0], rgb[1], rgb[2]);
        g.ColorEditSavedSat = 1.0f;
        g.ColorEditSavedColor = ImGui::ColorConvertFloat4ToU32(ImVec4(rgb[0], rgb[1], rgb[2], 0));
        ImGui::MarkItemEdited(g.LastItemData.ID);
        changed = true;
    }
    ImGui::PushID(label);
    const bool open = ImGui::IsPopupOpen("picker");
    ImGui::PopID();
    if (open && g.OpenPopupStack.back().Window != nullptr) probe_picker(g.OpenPopupStack.back().Window);
    return changed;
}

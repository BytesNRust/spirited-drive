// The masks of a car (dep59 car editor E3, read-only since dep100): a row for each texture with the state of its mask, and the picked one overlaid on its texture. Masks are painted in an external
// editor (PSD or PNG); the view reloads when the file changes (app_card_watch).
#include "help_marker.h"
#include "panels.h"
#include "ui_probe.h"

extern "C" {
#include "studio/car_kit.h"
#include "formats/car_kit_paths.h"
#include "trash.h"
}

#include <SDL3/SDL_keyboard.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace {

void muted(const char *format, ...) IM_FMTARGS(1);
void muted(const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// the masks of the car, a row for each texture of the car file with its mask's state; a click shows that mask over its texture
void mask_list(App *a)
{
    MaskUi &m = a->mask;
    if (m.tex_count == 0) {
        muted("The car file has no textures to show (%s).", a->car.cfm[0] != '\0' ? "it could not be read or has none" : "no car file");
        return;
    }
    const char *dash_state = app_mask_dash_state(a);   // the dash's mask is made from dash.psd: a row of its own, read only (no texture to show it over)
    const float rows = fminf((float)(m.tex_count + (dash_state != nullptr ? 1 : 0)), 7.0f);
    if (ImGui::BeginTable("masklist", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY, ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * (rows + 1.2f)))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Texture", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("Mask", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableHeadersRow();
        for (int i = 0; i < m.tex_count; ++i) {
            const MaskTexInfo &t = m.tex[i];
            char name[48];
            snprintf(name, sizeof name, "%s%s", t.name, t.level == 0 ? "" : " (low)");
            ImGui::PushID(i);
            ImGui::TableNextRow();
            ImGui::BeginDisabled(!m.has_mask[i]);   // a texture with no mask: its whole row greyed
            ImGui::TableNextColumn();
            if (ImGui::Selectable(name, i == m.sel, ImGuiSelectableFlags_SpanAllColumns) && i != m.sel) app_mask_open(a, i);
            ImGui::TableNextColumn();
            ImGui::Text("%dx%d", t.width, t.height);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(app_mask_state(a, i));
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        if (dash_state != nullptr) {
            ImGui::PushID("dash_row");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("dash (dash.psd)");
            ImGui::TableNextColumn();
            ImGui::TextDisabled("-");
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(dash_state);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}

void legend(App *a)
{
    MaskUi &m = a->mask;
    ImGui::Checkbox("Overlay", reinterpret_cast<bool *>(&m.show));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140);
    ImGui::SliderFloat("Opacity", &m.opacity, 0.0f, 1.0f, "%.2f");
    for (int i = 0; i < ME_CLASSES; ++i) {
        const MaskClass *c = mask_edit_class(i);
        ImGui::PushID(i);
        ImGui::Checkbox("##on", reinterpret_cast<bool *>(&m.class_on[i]));
        ImGui::SameLine();
        const ImVec4 col(c->rgb[0] / 255.0f, c->rgb[1] / 255.0f, c->rgb[2] / 255.0f, 1.0f);
        ImGui::ColorButton("##swatch", col, ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, ImVec2(16, 16));
        ImGui::SameLine();
        ImGui::Text("%s  (%d)", c->name, c->value);
        ImGui::PopID();
    }
}

// The zoom a key of the keyboard asks for, as the keyboard's layout names the key: ImGui names the punctuation keys by their place on a US keyboard (a Spanish
// keyboard's '+' arrives as RightBracket), so the place is turned back into the layout's character. ME_ZOOM_NONE for none.
MaskZoomKey zoom_key_pressed()
{
    static const struct { ImGuiKey key; SDL_Scancode place; } PLACES[] = {
        { ImGuiKey_Minus, SDL_SCANCODE_MINUS },         { ImGuiKey_Equal, SDL_SCANCODE_EQUALS },         { ImGuiKey_LeftBracket, SDL_SCANCODE_LEFTBRACKET },
        { ImGuiKey_RightBracket, SDL_SCANCODE_RIGHTBRACKET }, { ImGuiKey_Backslash, SDL_SCANCODE_BACKSLASH }, { ImGuiKey_Semicolon, SDL_SCANCODE_SEMICOLON },
        { ImGuiKey_Apostrophe, SDL_SCANCODE_APOSTROPHE }, { ImGuiKey_GraveAccent, SDL_SCANCODE_GRAVE },  { ImGuiKey_Comma, SDL_SCANCODE_COMMA },
        { ImGuiKey_Period, SDL_SCANCODE_PERIOD },        { ImGuiKey_Slash, SDL_SCANCODE_SLASH },          { ImGuiKey_Oem102, SDL_SCANCODE_NONUSBACKSLASH },
    };
    const ImGuiIO &io = ImGui::GetIO();
    if (io.KeyCtrl || io.KeySuper || io.KeyAlt || io.WantTextInput) return ME_ZOOM_NONE;   // a shortcut, or a field being typed in
    if (ImGui::IsKeyPressed(ImGuiKey_KeypadAdd)) return ME_ZOOM_IN;
    if (ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract)) return ME_ZOOM_OUT;
    if (ImGui::IsKeyPressed(ImGuiKey_0, false) || ImGui::IsKeyPressed(ImGuiKey_Keypad0, false)) return ME_ZOOM_FIT;
    for (const auto &k : PLACES) {
        if (!ImGui::IsKeyPressed(k.key)) continue;
        const MaskZoomKey z = mask_edit_zoom_key((int)SDL_GetKeyFromScancode(k.place, SDL_KMOD_NONE, false));
        if (z != ME_ZOOM_NONE) return z;
    }
    return ME_ZOOM_NONE;
}

// the view of the canvas the frame before: its scroll and the size of its content area, whether the pointer was on the picture (the wheel zooms there), the wheel's part
// of a notch, a pan by the right or middle button under way; for the mask `sel` drawn in frame `frame` (another mask, or a frame without the canvas, starts afresh)
struct CanvasView {
    ImVec2 scroll, size;
    bool hovered, panning;
    float wheel;
    int sel, frame;
};
CanvasView g_view = { ImVec2(0, 0), ImVec2(0, 0), false, false, 0.0f, -1, -1 };

// the view as it is now, once the picture and its button are drawn; the right or middle button dragged on the picture moves the view (the left one paints)
void canvas_view_update(const MaskUi &m, bool hovered)
{
    CanvasView &v = g_view;
    const ImGuiStyle &st = ImGui::GetStyle();
    const ImVec2 win = ImGui::GetWindowSize();   // less the scroll bars and the padding: the area the picture shows in, whose middle the zoom keeps
    v.size = ImVec2(win.x - (ImGui::GetScrollMaxY() > 0 ? st.ScrollbarSize : 0.0f) - 2.0f * st.WindowPadding.x,
                    win.y - (ImGui::GetScrollMaxX() > 0 ? st.ScrollbarSize : 0.0f) - 2.0f * st.WindowPadding.y);
    if (hovered && (ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle))) v.panning = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right) && !ImGui::IsMouseDown(ImGuiMouseButton_Middle)) v.panning = false;
    if (v.panning) {
        const ImVec2 d = ImGui::GetIO().MouseDelta;
        ImGui::SetScrollX(ImGui::GetScrollX() - d.x);
        ImGui::SetScrollY(ImGui::GetScrollY() - d.y);
    }
    v.scroll = ImVec2(ImGui::GetScrollX(), ImGui::GetScrollY());
    v.hovered = hovered;
    v.sel = m.sel;
    v.frame = ImGui::GetFrameCount();
}

// the picture, scaled, read-only. The slider, the keys + - 0 (the window has the keyboard) and the wheel on the
// picture zoom about the middle of the view.
void canvas(App *a, ImTextureID tex, float height)
{
    MaskUi &m = a->mask;
    MaskEdit &e = m.me;
    CanvasView &view = g_view;
    if (tex == 0) return;
    if (view.sel != m.sel || view.frame != ImGui::GetFrameCount() - 1) view = CanvasView{ ImVec2(0, 0), ImVec2(0, 0), false, false, 0.0f, m.sel, -1 };
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    float scale = m.zoom;
    if (scale <= 0) {   // fit the window, whole texels
        scale = floorf(fminf((avail.x - 8) / (float)e.width, (avail.y - 40) / (float)e.height) * 2.0f) / 2.0f;
        if (scale < (float)ME_ZOOM_MIN) scale = (float)ME_ZOOM_MIN;
        if (scale > (float)ME_ZOOM_MAX) scale = (float)ME_ZOOM_MAX;
    }
    const float before = scale;
    ImGui::SetNextItemWidth(160);
    float zoom = scale;
    if (ImGui::SliderFloat("Zoom", &zoom, (float)ME_ZOOM_MIN, (float)ME_ZOOM_MAX, "%.1fx")) scale = m.zoom = zoom;
    ImGui::SameLine();
    bool fit = ImGui::Button("Fit");
    ImGui::SameLine();
    help_marker("Zoom: + - 0 or the wheel. Move: right or middle drag.\nMasks are painted in an external editor (the PSD or the PNG); this window shows the result and reloads when the file changes.");
    const MaskZoomKey key = m.focus ? zoom_key_pressed() : ME_ZOOM_NONE;
    const int notches = view.hovered ? mask_edit_wheel_steps(&view.wheel, ImGui::GetIO().MouseWheel) : 0;
    if (key == ME_ZOOM_IN) scale = m.zoom = mask_edit_zoom_step(scale, 1);
    else if (key == ME_ZOOM_OUT) scale = m.zoom = mask_edit_zoom_step(scale, -1);
    for (int n = notches; n != 0; n += n > 0 ? -1 : 1) scale = m.zoom = mask_edit_zoom_step(scale, n > 0 ? 1 : -1);
    fit |= key == ME_ZOOM_FIT;
    if (fit) m.zoom = 0;   // the next frame fits, from the start
    const ImVec2 size(e.width * scale, e.height * scale);
    if (fit) {
        ImGui::SetNextWindowScroll(ImVec2(0, 0));
    } else if (scale != before) {   // the content's size is given so that the new scroll is not held to the old picture's
        ImGui::SetNextWindowContentSize(size);
        ImGui::SetNextWindowScroll(ImVec2(mask_edit_zoom_scroll(view.scroll.x, view.size.x, before, scale), mask_edit_zoom_scroll(view.scroll.y, view.size.y, before, scale)));
    }
    ImGui::BeginChild("canvas", ImVec2(0, height), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList *pic = ImGui::GetWindowDrawList();
    pic->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest, nullptr);   // hard texels at any zoom, not blurred
    ImGui::Image(tex, size);
    pic->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear, nullptr);
    ImGui::SetCursorScreenPos(origin);
    ImGui::InvisibleButton("view", size);
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);   // the wheel on the picture zooms, it does not scroll
    canvas_view_update(m, ImGui::IsItemHovered());
    ImGui::EndChild();
}

// «Add texture…» and «Resize…» under the list: a kit's own car only (an original's are the game's)
void texture_windows(App *a)
{
    MaskUi &m = a->mask;
    ImGui::BeginDisabled(app_car_building(a) != 0);
    bool add = ImGui::Button("Add texture...");
    ui_probe("tex_add");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Put a new texture in the car's bank, from a PNG.");
    ImGui::SameLine();
    ImGui::BeginDisabled(m.tex_count == 0);
    bool resize = ImGui::Button("Resize...");
    ui_probe("tex_resize");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Give a texture of the car another size.");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if (add || resize) {
        a->tex_name[0] = a->tex_png[0] = a->tex_size[0] = '\0';
        a->tex_far = 0;
        a->tex_pick = m.sel >= 0 ? m.sel : 0;
        ImGui::OpenPopup(add ? "Add texture" : "Resize texture");
    }
    if (ImGui::BeginPopupModal("Add texture", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Name");
        ImGui::SameLine(ImGui::CalcTextSize("Textures folder").x + ImGui::GetStyle().ItemSpacing.x * 3.0f);
        ImGui::SetNextItemWidth(120);
        ImGui::InputTextWithHint("##name", "four characters", a->tex_name, 5);
        ui_probe("tex_add_name");
        path_field(a, "PNG", "the picture", a->tex_png, sizeof a->tex_png, 4, "tex_add_png");
        bool far_bank = a->tex_far != 0;
        if (ImGui::Checkbox("Far model", &far_bank)) a->tex_far = far_bank ? 1 : 0;
        ImGui::SameLine();
        help_marker("The picture is fitted to the colours of the bank's palette. No face uses the new texture yet: it is the material t<number>_name in the 3D editor files, which are\n"
                    "written again, so open them again in your 3D editor, put it on faces and export the OBJ.");
        ImGui::Separator();
        ImGui::BeginDisabled(a->tex_name[0] == '\0' || a->tex_png[0] == '\0');
        if (ImGui::Button("Add") && app_model_texture(a, 0)) ImGui::CloseCurrentPopup();
        ui_probe("tex_add_ok");
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopupModal("Resize texture", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        const float field = ImGui::CalcTextSize("Textures folder").x + ImGui::GetStyle().ItemSpacing.x * 3.0f;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Texture");
        ImGui::SameLine(field);
        ImGui::SetNextItemWidth(220);
        char name[64] = "";
        if (a->tex_pick >= 0 && a->tex_pick < m.tex_count)
            snprintf(name, sizeof name, "%s%s  %dx%d", m.tex[a->tex_pick].name, m.tex[a->tex_pick].level == 0 ? "" : " (low)", m.tex[a->tex_pick].width, m.tex[a->tex_pick].height);
        if (ImGui::BeginCombo("##texture", name)) {
            for (int i = 0; i < m.tex_count; ++i) {
                snprintf(name, sizeof name, "%s%s  %dx%d##%d", m.tex[i].name, m.tex[i].level == 0 ? "" : " (low)", m.tex[i].width, m.tex[i].height, i);
                if (ImGui::Selectable(name, i == a->tex_pick)) a->tex_pick = i;
                if (i == a->tex_pick) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Size");
        ImGui::SameLine(field);
        ImGui::SetNextItemWidth(120);
        ImGui::InputTextWithHint("##size", "128x64", a->tex_size, sizeof a->tex_size);
        ui_probe("tex_resize_size");
        ImGui::SameLine();
        help_marker("Without a size the new picture's own is taken; without a picture the old one is scaled. The 3D editor files are written again: open them again and export the OBJ.");
        path_field(a, "New picture", "optional: a PNG", a->tex_png, sizeof a->tex_png, 4, "tex_resize_png");
        ImGui::Separator();
        ImGui::BeginDisabled(a->tex_size[0] == '\0' && a->tex_png[0] == '\0');
        if (ImGui::Button("Resize") && app_model_texture(a, 1)) ImGui::CloseCurrentPopup();
        ui_probe("tex_resize_ok");
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

}   // namespace

// «Skins»: the kit's skins (car_kit.h), each a folder of textures painted over the car's own. Listed again when the section comes back, the kit changes or a skin is made
// or deleted: not from the disk every frame.
void skins_section(App *a)
{
    static char names[CAR_PIECE_SKINS_MAX][CAR_PIECE_SKIN_NAME_MAX + 1], kit[CAR_PROJECT_PATH], doomed[CAR_PIECE_SKIN_NAME_MAX + 1], name[CAR_PIECE_SKIN_NAME_MAX + 1], why[200];
    static int count, seen = -1000;
    bool again = ImGui::GetFrameCount() - seen > 1 || strcmp(kit, a->car.root) != 0;
    seen = ImGui::GetFrameCount();
    ImGui::SeparatorText("Skins");
    ImGui::SameLine();
    help_marker("A skin is another look of this car: its own copy of the textures to paint over. The player chooses it in the game.\nBuild puts the skins in the car.");
    if (ImGui::Button("New skin...")) {
        name[0] = why[0] = '\0';
        ImGui::OpenPopup("New skin");
    }
    ui_probe("skin_new");
    char probe[64], dir[CAR_PROJECT_PATH + 64];
    for (int i = 0; i < count; ++i) {
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(names[i]);
        snprintf(probe, sizeof probe, "skin_row_%s", names[i]);
        ui_probe(probe);
        ImGui::SameLine(ImGui::GetFontSize() * 12.0f);
        if (ImGui::SmallButton("Show folder")) snprintf(a->reveal, sizeof a->reveal, "%s/%s/%s", a->car.root, car_kit_path(CAR_KIT_SKINS), names[i]);
        snprintf(probe, sizeof probe, "skin_folder_%s", names[i]);
        ui_probe(probe);
        ImGui::SameLine();
        const bool ask = ImGui::SmallButton("Delete...");
        snprintf(probe, sizeof probe, "skin_delete_%s", names[i]);
        ui_probe(probe);
        ImGui::PopID();
        if (ask) {
            snprintf(doomed, sizeof doomed, "%s", names[i]);
            why[0] = '\0';
            ImGui::OpenPopup("Delete skin");
        }
    }
    if (ImGui::BeginPopupModal("New skin", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::SetNextItemWidth(200);
        ImGui::InputTextWithHint("##skin", "a-z, 0-9 and -", name, sizeof name);
        ui_probe("skin_name");
        if (why[0] != '\0') ImGui::TextWrapped("%s", why);
        ImGui::BeginDisabled(name[0] == '\0');
        if (ImGui::Button("Make")) {
            ExchangeError err = {};
            if (car_kit_skin_new(a->car.root, name, &err)) {
                again = true;
                ImGui::CloseCurrentPopup();
            } else snprintf(why, sizeof why, "%s", err.message);
        }
        ui_probe("skin_new_ok");
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopupModal("Delete skin", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::Text("Move the skin \"%s\" to the trash?", doomed);
        if (why[0] != '\0') ImGui::TextWrapped("%s", why);
        if (ImGui::Button("Move to trash")) {
            snprintf(dir, sizeof dir, "%s/%s/%s", a->car.root, car_kit_path(CAR_KIT_SKINS), doomed);
            if (trash_move(dir, why, sizeof why)) {
                again = true;
                ImGui::CloseCurrentPopup();
            }
        }
        ui_probe("skin_delete_yes");
        ImGui::SameLine();
        if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
        ui_probe("skin_delete_no");
        ImGui::EndPopup();
    }
    if (again) {
        snprintf(kit, sizeof kit, "%s", a->car.root);
        count = car_kit_skins(kit, names, CAR_PIECE_SKINS_MAX);
    }
}

// The Masks window's list of masks and, under it, the open mask over its texture. `tex` is the mask over its texture (made by the caller from mask_edit_compose),
// 0 when no mask is open. Inside the Masks window (masks_panel), which says when it has the keyboard (MaskUi.focus).
void mask_view_section(App *a, ImTextureID tex)
{
    MaskUi &m = a->mask;
    mask_list(a);
    if (app_car_is_kit(a) && !app_car_is_original(a)) {
        texture_windows(a);
        skins_section(a);
    }
    if (m.tex_count == 0) return;
    if (m.error[0] != '\0') ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", m.error);
    if (m.sel < 0) {
        muted("Choose a texture to see its mask over it.");
        return;
    }
    static int brought = -1;   // a mask just picked (or opened by name) brings the view into sight: the list above may fill the window
    if (m.sel != brought) {
        brought = m.sel;
        ImGui::SetScrollHereY(0.0f);
    }
    ImGui::Text("%s   %dx%d", m.tex[m.sel].file, m.me.width, m.me.height);
    if (strcmp(app_mask_state(a, m.sel), "edited by hand") == 0) {   // not what the PSD makes: Convert PSD keeps it, Regenerate from PSD replaces it
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.69f, 0.13f, 1.0f), "edited by hand");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("This PNG is not what its PSD makes: it was edited after Studio made it.\nUpdate masks from PSD (in Masks) asks before replacing it.");
    }
    if (m.tex_file[0] != '\0') {   // only in a kit: the texture's PNG in its bank folder
        ImGui::SameLine();
        if (ImGui::Button("Show texture file")) snprintf(a->reveal, sizeof a->reveal, "%s", m.tex_file);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Show this texture's PNG in the Finder, to paint it in an external image editor.\n%s", m.tex_file);
    }
    if (m.note[0] != '\0') {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.78f, 0.35f, 1.0f));
        ImGui::TextWrapped("%s", m.note);
        ImGui::PopStyleColor();
    }
    const float height = fmaxf(ImGui::GetContentRegionAvail().y, 260.0f);   // the window scrolls when the view has too little room
    ImGui::BeginChild("tools", ImVec2(280, height), ImGuiChildFlags_None);
    legend(a);
    ImGui::Spacing();
    ImGui::BeginDisabled(!(car_race_original_of(&a->car) != nullptr && !app_race_busy(a)));
    if (ImGui::Button("In-game photo")) app_race(a, 1);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Runs the game on the masks on disk and shows the picture in the Race window");
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginGroup();
    canvas(a, tex, height);
    ImGui::EndGroup();
}

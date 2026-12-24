#include "panels.h"

#include "app.h"
#include "imgui.h"
#include "ui_probe.h"

// The in-game photo in a window of its own, as large as the person makes it: the same picture the Drive window shows (the project's masks, Preview's colour),
// to check a mask or a dash again and again at the size the game draws it.
void photo_view_panel(App *a, ImTextureID photo)
{
    if (!a->photo_view_open) return;
    if (a->race.photo == nullptr || photo == 0 || a->race.photo_w <= 0 || a->race.photo_h <= 0) {   // no picture (yet): nothing to show, the window stays asked for
        return;
    }
    const float pw = static_cast<float>(a->race.photo_w), ph = static_cast<float>(a->race.photo_h);
    const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;   // first size: the picture in its proportions, as big as 80% of the screen leaves room for
    float w0 = screen.x * 0.8f;
    if (w0 * ph / pw > screen.y * 0.8f - 40.0f) w0 = (screen.y * 0.8f - 40.0f) * pw / ph;
    ImGui::SetNextWindowSize(ImVec2(w0, w0 * ph / pw + 40.0f), ImGuiCond_FirstUseEver);
    bool open = true;
    if (ImGui::Begin("In-game photo###PhotoView", &open, ImGuiWindowFlags_NoDocking)) {
        const ImVec2 room = ImGui::GetContentRegionAvail();
        float w = room.x;
        if (w * ph / pw > room.y) w = room.y * pw / ph;   // the whole picture, in its own proportions
        if (w > 1.0f) ImGui::Image(photo, ImVec2(w, w * ph / pw));
    }
    ImGui::End();
    if (!open) a->photo_view_open = 0;
}

// a showcase photo, as large as the person makes the window: first at its own size, or 80% of the screen
void showcase_photo_window(App *a, const PhotoThumb &photo)
{
    if (photo.tex == 0) return;
    const float pw = static_cast<float>(photo.w), ph = static_cast<float>(photo.h);
    const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;
    float w0 = pw < screen.x * 0.8f ? pw : screen.x * 0.8f;
    if (w0 * ph / pw > screen.y * 0.8f - 40.0f) w0 = (screen.y * 0.8f - 40.0f) * pw / ph;
    ImGui::SetNextWindowSize(ImVec2(w0 + 20.0f, w0 * ph / pw + 40.0f), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    char title[96];
    snprintf(title, sizeof title, "%s###ShowcasePhoto", a->photo_shown);
    if (ImGui::Begin(title, &open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings)) {
        const ImVec2 room = ImGui::GetContentRegionAvail();
        float w = room.x;
        if (w * ph / pw > room.y) w = room.y * pw / ph;
        if (w > 1.0f) {
            ImGui::Image(photo.tex, ImVec2(w, w * ph / pw));
            ui_probe("showcase_photo");
        }
    }
    ImGui::End();
    if (!open) a->photo_shown[0] = '\0';
}

// "A/B with the original": the two photos of the pair in one window, one at a time, so that what differs jumps out
void ab_window(App *a, ImTextureID photo)
{
    static const char *const NAME = "A/B with the original###AbPair";
    if (a->ab.open && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    const AbPhoto &shown = a->ab.photo[a->ab.project];
    const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;
    const float pw = static_cast<float>(shown.w > 0 ? shown.w : 4), ph = static_cast<float>(shown.h > 0 ? shown.h : 3);
    float w = screen.x * 0.8f;
    if (w * ph / pw > screen.y * 0.8f - 60.0f) w = (screen.y * 0.8f - 60.0f) * pw / ph;
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav)) return;   // NoNav: Space is the flip only, never a focused button's press
    if (!a->ab.open) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    ImGui::TextUnformatted(a->ab.project ? "Project (yours)" : "Original (the game's)");
    if (photo != 0 && w > 1.0f) ImGui::Image(photo, ImVec2(w, w * ph / pw));
    if (ImGui::Button("Flip (Space)") || ImGui::IsKeyPressed(ImGuiKey_Space, false)) app_ab_flip(a);
    ui_probe("ab_flip");
    ImGui::SameLine();
    if (ImGui::Button("Close") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) app_ab_close(a), ImGui::CloseCurrentPopup();
    ui_probe("ab_close");
    ImGui::EndPopup();
}

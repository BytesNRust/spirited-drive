// The Track light window's Shade tab (the second light engine only): the textures it brightens in tunnels (`texture_gain SLOT G`), facts of the track's file. Called from light_track_panel.cpp.
#include "light_shade.h"
#include "light_track_ui.h"

#include "help_marker.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace lt;

constexpr float THUMB = 40.0f;
constexpr double NEW_GAIN = 2.0;

SDL_Texture *picture[LT_SNOW_SLOTS];
bool wanted[LT_SNOW_SLOTS], tried[LT_SNOW_SLOTS];
char pictures_of[16];
int pictures_opened = -1;
int new_slot;

// the slot's picture, or an empty square while there is none (no CD data, or the frame that asks first)
bool thumb(unsigned slot, bool button)
{
    char id[24];
    snprintf(id, sizeof id, "##pick%u", slot);
    if (slot < LT_SNOW_SLOTS) wanted[slot] = true;
    SDL_Texture *t = slot < LT_SNOW_SLOTS ? picture[slot] : nullptr;
    if (t != nullptr && button) return ImGui::ImageButton(id, static_cast<ImTextureID>(reinterpret_cast<intptr_t>(t)), ImVec2(THUMB, THUMB));
    if (t != nullptr) ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(t)), ImVec2(THUMB, THUMB));
    else ImGui::Dummy(ImVec2(THUMB, THUMB));
    return false;
}

void add_gain(App *a, unsigned slot)
{
    LightTrack &f = file_of(a);
    LightTrackGain g = {};
    for (int i = 0; light_track_get_gain(&f, i, &g); ++i)
        if (g.slot == slot) {
            refused(a, "that texture already has a gain");
            return;
        }
    g.slot = slot, g.gain = NEW_GAIN, g.open = 0, g.night = 0;
    char why[LT_WHY] = "";
    if (light_track_set_gain(&f, -1, &g, why, sizeof why)) edited(a);
    else refused(a, why);
}

// every road texture of the track as a button, when the game's files give them
void pick_popup(App *a)
{
    if (!ImGui::BeginPopup("##shadepick")) return;
    int column = 0;
    for (unsigned slot = 0; slot < LT_SNOW_SLOTS; ++slot) {
        wanted[slot] = true;
        if (picture[slot] == nullptr) continue;
        if (column++ % 8 != 0) ImGui::SameLine();
        if (thumb(slot, true)) {
            add_gain(a, slot);
            ImGui::CloseCurrentPopup();
        }
        char probe[24];
        snprintf(probe, sizeof probe, "shadepick%u", slot);
        ui_probe(probe);
        ImGui::SetItemTooltip("slot %u", slot);
    }
    if (column == 0) ImGui::TextDisabled("No pictures: the track's textures are read from the game's files");
    ImGui::EndPopup();
}

void gain_rows(App *a)
{
    LightTrack &f = file_of(a);
    ImGui::TextUnformatted("Textures brightened in tunnels");
    ImGui::SameLine();
    help_marker("The new light engine lights a tunnel's textures itself. One that was painted too dark can be brightened here: 1 is as painted, up to 8. It counts inside tunnels, at every time of day; a line marked night counts at night only, and one marked open on the open road too.");
    LightTrackGain g;
    for (int i = 0; light_track_get_gain(&f, i, &g); ++i) {
        ImGui::PushID(i);
        thumb(g.slot, false);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("slot %-3u  x", g.slot);
        ImGui::SameLine();
        int has = 1;
        double gain = g.gain;
        char probe[24];
        const bool typed = optional_number("##gain", &has, &gain, "%.10g", 60.0f);
        snprintf(probe, sizeof probe, "gain%d", i);
        ui_probe(probe);
        if (typed && has) {
            g.gain = gain;
            char why[LT_WHY] = "";
            if (light_track_set_gain(&f, i, &g, why, sizeof why)) edited(a);
            else refused(a, why);
        }
        if (g.night || g.open) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s%s%s", g.open ? "open" : "", g.open && g.night ? ", " : "", g.night ? "night" : "");
            snprintf(probe, sizeof probe, "gain%d_marks", i);
            ui_probe(probe);
        }
        ImGui::SameLine();
        const bool gone = ImGui::SmallButton("Remove");
        snprintf(probe, sizeof probe, "gain%d_remove", i);
        ui_probe(probe);
        ImGui::PopID();
        if (gone) {
            char why[LT_WHY] = "";
            if (light_track_remove(&f, LT_TIME_FACTS, LT_GAIN, i, why, sizeof why)) edited(a);   // a fact of the track, of no time
            else refused(a, why);
            break;
        }
    }
    ImGui::SetNextItemWidth(60.0f);
    ImGui::InputInt("##shadeslot", &new_slot, 0, 0);
    ui_probe("shade_slot");
    new_slot = new_slot < 0 ? 0 : new_slot >= LT_SNOW_SLOTS ? LT_SNOW_SLOTS - 1 : new_slot;
    ImGui::SameLine();
    if (ImGui::Button("Add texture")) add_gain(a, static_cast<unsigned>(new_slot));
    ui_probe("shade_add");
    ImGui::SameLine();
    if (ImGui::Button("Pick...")) ImGui::OpenPopup("##shadepick");
    ui_probe("shade_pick");
    pick_popup(a);
}

}   // namespace

void light_shade_textures(SDL_Renderer *ren, App *a)
{
    bool any = false;
    for (bool w : wanted) any = any || w;
    if (!any || ren == nullptr) return;
    const TrackTexSet *set = app_track_textures(a, a->light.session.track);
    if (app_track_masks_fam_opens() != pictures_opened || SDL_strcmp(pictures_of, a->light.session.track) != 0) {
        for (SDL_Texture *&t : picture) {
            if (t != nullptr) SDL_DestroyTexture(t);
            t = nullptr;
        }
        SDL_zeroa(tried);
        pictures_opened = app_track_masks_fam_opens();
        SDL_strlcpy(pictures_of, a->light.session.track, sizeof pictures_of);
    }
    for (unsigned slot = 0; slot < LT_SNOW_SLOTS; ++slot) {
        if (!wanted[slot] || tried[slot]) continue;
        wanted[slot] = false, tried[slot] = true;
        char name[TRACK_TEX_NAME];
        snprintf(name, sizeof name, "slot_%02u", slot);
        int w = 0, h = 0;
        uint8_t *rgba = nullptr;
        if (set == nullptr || !track_tex_rgba(set, name, &w, &h, &rgba)) continue;
        picture[slot] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
        if (picture[slot] != nullptr) {
            SDL_UpdateTexture(picture[slot], nullptr, rgba, w * 4);
            SDL_SetTextureScaleMode(picture[slot], SDL_SCALEMODE_NEAREST);
        }
        free(rgba);
    }
    SDL_zeroa(wanted);
}

void lt::shade_rows(App *a)
{
    gain_rows(a);
}

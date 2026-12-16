// The pictures the panels draw as textures (ui_textures.cpp): each is made again only when what it shows changed.
#ifndef TNFS_TRACK_EDITOR_UI_TEXTURES_H
#define TNFS_TRACK_EDITOR_UI_TEXTURES_H
#include "imgui.h"
#include <SDL3/SDL.h>
extern "C" {
#include "app.h"
}

// the race photo as a texture: made again when the job took another picture (a->race.photo_serial)
ImTextureID photo_texture(SDL_Renderer *ren, const App *a);
// the picture of the A/B pair that is shown: made again when the pair or the side changes
ImTextureID ab_texture(SDL_Renderer *ren, const App *a);
// the picked track mask over its texture as a texture: made again when a new picture was made (a->tmask_serial)
ImTextureID track_mask_texture(SDL_Renderer *ren, const App *a);
// a whole track's picked picture as a texture: made again when another is picked (a->kart.serial)
ImTextureID kit_art_texture(SDL_Renderer *ren, const App *a);
// the sheet as a texture: made again when a cell changed (a->sheet_serial)
ImTextureID sheet_texture(SDL_Renderer *ren, const App *a);
// the window's own photo, and the comparison's pictures (Before is the first of them)
ImTextureID light_texture(SDL_Renderer *ren, const App *a);
void light_compare_textures(SDL_Renderer *ren, const App *a, ImTextureID out[LIGHT_COMPARE_SLOTS]);
// the open mask over its texture as a texture: made again when the mask or what is shown of it changed
ImTextureID mask_texture(SDL_Renderer *ren, const App *a);

#endif

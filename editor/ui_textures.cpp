// The pictures the panels draw as textures (ui_textures.h).
#include "ui_textures.h"

#include <stdlib.h>

// the race photo as a texture: made again when the job took another picture (a->race.photo_serial)
ImTextureID photo_texture(SDL_Renderer *ren, const App *a)
{
    static SDL_Texture *tex = nullptr;
    static int serial = -1;
    if (a->race.photo == nullptr) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        serial = -1;
        return 0;
    }
    if (tex == nullptr || serial != a->race.photo_serial) {
        if (tex != nullptr) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, a->race.photo_w, a->race.photo_h);   // 640 x 480, or twice at render scale 2
        if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, a->race.photo, a->race.photo_w * 4);
        serial = a->race.photo_serial;
    }
    return reinterpret_cast<ImTextureID>(tex);
}

// the picture of the A/B pair that is shown, as a texture: made again when the pair or the side changes
ImTextureID ab_texture(SDL_Renderer *ren, const App *a)
{
    static SDL_Texture *tex = nullptr;
    static int shown = -1;
    const AbPhoto &p = a->ab.photo[a->ab.project];
    if (!a->ab.open || p.rgba == nullptr) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        shown = -1;
        return 0;
    }
    const int want = a->ab.serial * 2 + a->ab.project;
    if (tex == nullptr || shown != want) {
        if (tex != nullptr) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, p.w, p.h);
        if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, p.rgba, p.w * 4);
        shown = want;
    }
    return reinterpret_cast<ImTextureID>(tex);
}

// a Track light job's picture as a texture, in `tex`: made again when the job took another picture (its serial); none when the window is not on or the job has no picture
static ImTextureID job_texture(SDL_Renderer *ren, bool on, const LightPhotoJob &j, SDL_Texture *&tex, int &serial)
{
    if (!on || j.rgba == nullptr) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        serial = -1;
        return 0;
    }
    if (tex == nullptr || serial != j.serial) {
        if (tex != nullptr) SDL_DestroyTexture(tex);
        // the software renderer (a headless run) draws only half of a 1280 x 960 texture's quad: it gets the picture halved (2 x 2 box average); a window's renderer gets it whole
        const char *renderer = SDL_GetRendererName(ren);
        const bool halve = renderer != nullptr && strcmp(renderer, "software") == 0 && j.w >= 1280 && j.w % 2 == 0 && j.h % 2 == 0;
        const int tw = halve ? j.w / 2 : j.w, th = halve ? j.h / 2 : j.h;
        uint8_t *half = halve ? static_cast<uint8_t *>(malloc(static_cast<size_t>(tw) * th * 4)) : nullptr;
        if (half != nullptr) {
            for (int y = 0; y < th; ++y)
                for (int x = 0; x < tw; ++x)
                    for (int c = 0; c < 4; ++c) {
                        const uint8_t *p = j.rgba + (static_cast<size_t>(y) * 2 * j.w + static_cast<size_t>(x) * 2) * 4 + c;
                        half[(static_cast<size_t>(y) * tw + x) * 4 + c] = static_cast<uint8_t>((p[0] + p[4] + p[static_cast<size_t>(j.w) * 4] + p[static_cast<size_t>(j.w) * 4 + 4] + 2) / 4);
                    }
        }
        const bool use_half = half != nullptr;
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, use_half ? tw : j.w, use_half ? th : j.h);
        if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, use_half ? half : j.rgba, (use_half ? tw : j.w) * 4);
        free(half);
        serial = j.serial;
    }
    return reinterpret_cast<ImTextureID>(tex);
}

// the picked track mask over its texture as a texture: made again when a new picture was made (a->tmask_serial)
ImTextureID track_mask_texture(SDL_Renderer *ren, const App *a)
{
    static SDL_Texture *tex = nullptr;
    static unsigned serial = 0;
    if (a->tmask_rgba == nullptr) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        serial = 0;
        return 0;
    }
    if (tex == nullptr || serial != a->tmask_serial) {
        if (tex != nullptr) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, a->tmask_w, a->tmask_h);
        if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, a->tmask_rgba, a->tmask_w * 4);
        serial = a->tmask_serial;
    }
    return reinterpret_cast<ImTextureID>(tex);
}

// a whole track's picked picture as a texture: made again when another is picked (a->kart.serial)
ImTextureID kit_art_texture(SDL_Renderer *ren, const App *a)
{
    static SDL_Texture *tex = nullptr;
    static unsigned serial = 0;
    if (a->kart.rgba == nullptr) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        serial = 0;
        return 0;
    }
    if (tex == nullptr || serial != a->kart.serial) {
        if (tex != nullptr) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, a->kart.w, a->kart.h);
        if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, a->kart.rgba, a->kart.w * 4), SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
        serial = a->kart.serial;
    }
    return reinterpret_cast<ImTextureID>(tex);
}

// the sheet as a texture: made again when a cell changed (a->sheet_serial)
ImTextureID sheet_texture(SDL_Renderer *ren, const App *a)
{
    static SDL_Texture *tex = nullptr;
    static int serial = -1;
    if (a->sheet.count == 0) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        serial = -1;
        return 0;
    }
    if (tex == nullptr || serial != a->sheet_serial) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        uint8_t *rgba = nullptr;
        int w = 0, h = 0;
        char why[160];
        if (sheet_compose(&a->sheet, &rgba, &w, &h, why, sizeof why)) {
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
            if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, rgba, w * 4);
            free(rgba);
        }
        serial = a->sheet_serial;
    }
    return reinterpret_cast<ImTextureID>(tex);
}

// the window's own photo, and the comparison's pictures (Before is the first of them)
ImTextureID light_texture(SDL_Renderer *ren, const App *a)
{
    static SDL_Texture *tex = nullptr;
    static int serial = -1;
    return job_texture(ren, a->kind == APP_KIND_LIGHT, a->light.photo, tex, serial);
}

void light_compare_textures(SDL_Renderer *ren, const App *a, ImTextureID out[LIGHT_COMPARE_SLOTS])
{
    static SDL_Texture *tex[LIGHT_COMPARE_SLOTS] = {};
    static int serial[LIGHT_COMPARE_SLOTS] = { -1, -1, -1, -1 };
    for (int i = 0; i < LIGHT_COMPARE_SLOTS; ++i) out[i] = job_texture(ren, a->kind == APP_KIND_LIGHT && i < light_compare_count(a->light.compare.mode), a->light.compare.job[i], tex[i], serial[i]);
}

// the open mask over its texture as a texture: made again when the mask or what is shown of it changed
ImTextureID mask_texture(SDL_Renderer *ren, const App *a)
{
    static SDL_Texture *tex = nullptr;
    static unsigned key = 0;
    static int width = 0, height = 0;
    const MaskUi &m = a->mask;
    if (m.sel < 0) {
        if (tex != nullptr) SDL_DestroyTexture(tex), tex = nullptr;
        width = height = 0;
        return 0;
    }
    unsigned now = m.me.version * 2654435761u + (unsigned)m.show * 7u + (unsigned)(m.opacity * 1000.0f) * 31u + (unsigned)m.sel * 131u;
    for (int i = 0; i < ME_CLASSES; ++i) now = now * 3u + (unsigned)m.class_on[i];
    if (tex == nullptr || width != m.me.width || height != m.me.height || key != now) {
        if (tex == nullptr || width != m.me.width || height != m.me.height) {
            if (tex != nullptr) SDL_DestroyTexture(tex);
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, m.me.width, m.me.height);
            if (tex != nullptr) SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
            width = m.me.width;
            height = m.me.height;
        }
        if (tex != nullptr) {
            uint8_t on[ME_CLASSES];
            for (int i = 0; i < ME_CLASSES; ++i) on[i] = (uint8_t)m.class_on[i];
            uint8_t *rgba = static_cast<uint8_t *>(malloc((size_t)width * height * 4));
            if (rgba != nullptr) {
                mask_edit_compose(&m.me, on, m.show, m.opacity, rgba);
                SDL_UpdateTexture(tex, nullptr, rgba, width * 4);
                free(rgba);
            }
        }
        key = now;
    }
    return reinterpret_cast<ImTextureID>(tex);
}

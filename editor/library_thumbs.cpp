/* See library_thumbs.h. */
#include "library_thumbs.h"

#include "library.h"

extern "C" {
#include "formats/png.h"
}

#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

struct Thumb {
    bool tried;
    SDL_Texture *tex;
};
Thumb g_thumb[LIBRARY_MAX];

constexpr long CARD_FILE_MAX = 4 * 1024 * 1024;   // a card is 309 x 166: far more than any takes
constexpr uint32_t CARD_SIDE_MAX = 1024;

SDL_Texture *picture(SDL_Renderer *ren, const uint8_t *file, size_t size)
{
    PngImage img;
    if (png_read(file, size, &img) != PNG_OK) return nullptr;
    const size_t count = static_cast<size_t>(img.width) * img.height;
    uint8_t *made = nullptr;
    if (img.indexed && (made = static_cast<uint8_t *>(malloc(count * 4))) != nullptr)
        for (size_t i = 0; i < count; ++i) {
            memcpy(made + 4 * i, img.palette + 3 * static_cast<size_t>(img.pixels[i]), 3);
            made[4 * i + 3] = 255;
        }
    const uint8_t *rgba = img.indexed ? made : img.pixels;
    SDL_Texture *tex = nullptr;
    const int w = static_cast<int>(img.width), h = static_cast<int>(img.height);
    if (rgba != nullptr && img.width <= CARD_SIDE_MAX && img.height <= CARD_SIDE_MAX) tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, rgba, w * 4);
    free(made);
    png_free(img.pixels);
    return tex;
}

SDL_Texture *load(SDL_Renderer *ren, const char *dir)
{
    char path[LIBRARY_PATH + 16];
    snprintf(path, sizeof path, "%s/card.png", dir);
    FILE *f = fopen(path, "rb");
    if (f == nullptr) return nullptr;
    SDL_Texture *tex = nullptr;
    const long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (size > 0 && size <= CARD_FILE_MAX && fseek(f, 0, SEEK_SET) == 0) {
        uint8_t *file = static_cast<uint8_t *>(malloc(static_cast<size_t>(size)));
        if (file != nullptr && fread(file, 1, static_cast<size_t>(size), f) == static_cast<size_t>(size)) tex = picture(ren, file, static_cast<size_t>(size));
        free(file);
    }
    fclose(f);
    return tex;
}

}   // namespace

ImTextureID library_thumb(SDL_Renderer *ren, int row, const char *dir)
{
    if (row < 0 || row >= LIBRARY_MAX) return 0;
    Thumb &t = g_thumb[row];
    if (!t.tried) t.tried = true, t.tex = load(ren, dir);
    return reinterpret_cast<ImTextureID>(t.tex);
}

void library_thumbs_clear(void)
{
    for (Thumb &t : g_thumb) {
        if (t.tex != nullptr) SDL_DestroyTexture(t.tex);
        t = Thumb{};
    }
}

/* See library_thumbs.h. */
#include "library_thumbs.h"

#include "library.h"

#include "library_picture.h"

extern "C" {
#include "formats/png.h"
}

#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

// one card being read off the window's thread; whoever comes second (the thread done, or the row dropped) frees it
struct Read {
    SDL_AtomicInt state;   // READING, DONE or DROPPED
    LibraryRow row;
    char cd[LIBRARY_PATH];   // the game's files
    uint8_t *file;   // the picture's bytes: card.png, else what the game's files give, null when there is none to show
    size_t size;
};
enum { READING, DONE, DROPPED };
enum { READS_AT_ONCE = 8 };   // a disk that never answers holds these, not a thread for every card

struct Thumb {
    bool tried;
    Read *read;   // under way
    SDL_Texture *tex;
};
Thumb g_thumb[LIBRARY_MAX];
SDL_AtomicInt g_reading;   // the reads under way, the dropped ones too
char g_cd[LIBRARY_PATH];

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

void drop(Read *r)
{
    free(r->file);
    free(r);
}

void read_card(Read *r)
{
    char path[LIBRARY_PATH + 24];
    snprintf(path, sizeof path, "%s/card.png", r->row.dir);
    FILE *f = fopen(path, "rb");
    if (f == nullptr) {   // an imported track's: the track seen from above, where its importer left it
        snprintf(path, sizeof path, "%s/piece/card.png", r->row.dir);
        f = fopen(path, "rb");
    }
    if (f == nullptr) {   // a Retouch of one of the game's: made from the game's files, kept in memory only
        uint8_t *made = nullptr;
        size_t len = 0;
        if (library_original_picture(r->cd, &r->row, &made, &len)) r->file = made, r->size = len;
        return;
    }
    // read in one go to the end, not sized by a seek first: a pipe and some network files have no size to ask
    uint8_t *file = static_cast<uint8_t *>(malloc(CARD_FILE_MAX + 1));
    const size_t size = file != nullptr ? fread(file, 1, CARD_FILE_MAX + 1, f) : 0;
    fclose(f);
    if (size == 0 || size > CARD_FILE_MAX) {
        free(file);
        return;
    }
    uint8_t *held = static_cast<uint8_t *>(realloc(file, size));
    r->file = held != nullptr ? held : file;
    r->size = size;
}

int SDLCALL read_thread(void *arg)
{
    Read *r = static_cast<Read *>(arg);
    read_card(r);
    SDL_AddAtomicInt(&g_reading, -1);
    if (SDL_SetAtomicInt(&r->state, DONE) == DROPPED) drop(r);
    return 0;
}

void start(Thumb &t, const LibraryRow &row)
{
    if (SDL_GetAtomicInt(&g_reading) >= READS_AT_ONCE) return;   // asked again next frame
    t.tried = true;
    Read *r = static_cast<Read *>(calloc(1, sizeof *r));
    if (r == nullptr) return;
    r->row = row;
    snprintf(r->cd, sizeof r->cd, "%s", g_cd);
    SDL_AddAtomicInt(&g_reading, 1);
    SDL_Thread *thread = SDL_CreateThread(read_thread, "card", r);
    if (thread == nullptr) {
        SDL_AddAtomicInt(&g_reading, -1);
        free(r);
        return;
    }
    SDL_DetachThread(thread);
    t.read = r;
    // a local disk answers at once: the picture is there in the same frame
    for (int i = 0; i < 10 && SDL_GetAtomicInt(&r->state) == READING; ++i) SDL_Delay(1);
}

// a finished read becomes the row's picture
void collect(SDL_Renderer *ren, Thumb &t)
{
    if (t.read == nullptr || SDL_GetAtomicInt(&t.read->state) != DONE) return;
    if (t.read->file != nullptr) t.tex = picture(ren, t.read->file, t.read->size);
    drop(t.read);
    t.read = nullptr;
}

}   // namespace

ImTextureID library_thumb(SDL_Renderer *ren, int row, const LibraryRow &r)
{
    if (row < 0 || row >= LIBRARY_MAX) return 0;
    Thumb &t = g_thumb[row];
    if (!t.tried) start(t, r);
    collect(ren, t);
    return reinterpret_cast<ImTextureID>(t.tex);
}

void library_thumbs_cd(const char *cd)
{
    if (strcmp(g_cd, cd) == 0) return;
    library_thumbs_clear();   // the originals' pictures come from these files
    snprintf(g_cd, sizeof g_cd, "%s", cd);
}

void library_thumbs_collect(SDL_Renderer *ren)
{
    for (Thumb &t : g_thumb) collect(ren, t);
}

int library_thumbs_pending(void)
{
    for (const Thumb &t : g_thumb)
        if (t.read != nullptr) return 1;
    return 0;
}

void library_thumbs_clear(void)
{
    for (Thumb &t : g_thumb) {
        if (t.tex != nullptr) SDL_DestroyTexture(t.tex);
        if (t.read != nullptr && SDL_SetAtomicInt(&t.read->state, DROPPED) == DONE) drop(t.read);
        t = Thumb{};
    }
}

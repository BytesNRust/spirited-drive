/* See photo_thumbs.h. */
#include "photo_thumbs.h"

extern "C" {
#include "formats/mod_ini.h"
#include "formats/png.h"
}

#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

enum { PATH = 4200, ENTRIES = 2 * MOD_INI_PHOTOS_MAX };   // the listed ones and as many taken off the list, for Undo
enum { READING, DONE, DROPPED };

// one picture being read and decoded off the window's thread; whoever comes second (the thread done, or the entry dropped) frees it
struct Read {
    SDL_AtomicInt state;
    char path[PATH];
    uint8_t *rgba;   // null when there is no picture
    int w, h;
};

struct Entry {
    char name[MOD_INI_PHOTO_NAME_MAX + 1];
    Read *read;   // under way
    SDL_Texture *tex;
    int w, h;
};
Entry g_entry[ENTRIES];
int g_next;   // the entry the next unknown name takes
char g_dir[PATH];
unsigned g_changes;
int g_seen = -2;   // the frame that last asked

constexpr long PHOTO_FILE_MAX = 16 * 1024 * 1024;   // 1280x960 RGBA stored raw is under 5 MB

void drop(Read *r)
{
    free(r->rgba);
    free(r);
}

void read_photo(Read *r)
{
    FILE *f = fopen(r->path, "rb");
    if (f == nullptr) {   // added and not saved yet
        char staged[PATH + 8];
        snprintf(staged, sizeof staged, "%s.new", r->path);
        f = fopen(staged, "rb");
    }
    if (f == nullptr) return;
    uint8_t *file = static_cast<uint8_t *>(malloc(PHOTO_FILE_MAX + 1));
    const size_t size = file != nullptr ? fread(file, 1, PHOTO_FILE_MAX + 1, f) : 0;
    fclose(f);
    PngImage img;
    if (size > 0 && size <= PHOTO_FILE_MAX && png_read(file, size, &img) == PNG_OK) {
        const size_t count = static_cast<size_t>(img.width) * img.height;
        if (img.width <= 1280 && img.height <= 960 && (r->rgba = static_cast<uint8_t *>(malloc(count * 4))) != nullptr) {
            if (img.indexed)
                for (size_t i = 0; i < count; ++i) {
                    memcpy(r->rgba + 4 * i, img.palette + 3 * static_cast<size_t>(img.pixels[i]), 3);
                    r->rgba[4 * i + 3] = 255;
                }
            else memcpy(r->rgba, img.pixels, count * 4);
            r->w = static_cast<int>(img.width), r->h = static_cast<int>(img.height);
        }
        png_free(img.pixels);
    }
    free(file);
}

int SDLCALL read_thread(void *arg)
{
    Read *r = static_cast<Read *>(arg);
    read_photo(r);
    if (SDL_SetAtomicInt(&r->state, DONE) == DROPPED) drop(r);
    return 0;
}

void forget(Entry &e)
{
    if (e.tex != nullptr) SDL_DestroyTexture(e.tex);
    if (e.read != nullptr && SDL_SetAtomicInt(&e.read->state, DROPPED) == DONE) drop(e.read);
    e = Entry{};
}

void start(Entry &e, const char *name)
{
    snprintf(e.name, sizeof e.name, "%s", name);
    Read *r = static_cast<Read *>(calloc(1, sizeof *r));
    if (r == nullptr) return;
    snprintf(r->path, sizeof r->path, "%s/%s", g_dir, name);
    SDL_Thread *thread = SDL_CreateThread(read_thread, "photo", r);
    if (thread == nullptr) {
        free(r);
        return;
    }
    SDL_DetachThread(thread);
    e.read = r;
}

}   // namespace

void photo_thumbs_begin(const char *dir, unsigned changes)
{
    const int frame = ImGui::GetFrameCount();
    if (frame > g_seen + 1 || changes != g_changes || strcmp(dir, g_dir) != 0) {
        for (Entry &e : g_entry) forget(e);
        snprintf(g_dir, sizeof g_dir, "%s", dir);
        g_changes = changes;
    }
    g_seen = frame;
}

PhotoThumb photo_thumb(const char *name)
{
    Entry *e = nullptr;
    for (Entry &have : g_entry)
        if (strcmp(have.name, name) == 0) e = &have;
    if (e == nullptr) {
        e = &g_entry[g_next];
        g_next = (g_next + 1) % ENTRIES;
        forget(*e);
        start(*e, name);
    }
    return PhotoThumb{ reinterpret_cast<ImTextureID>(e->tex), e->w, e->h, e->read == nullptr && e->tex == nullptr };
}

void photo_thumbs_collect(SDL_Renderer *ren)
{
    for (Entry &e : g_entry) {
        if (e.read == nullptr || SDL_GetAtomicInt(&e.read->state) != DONE) continue;
        Read *r = e.read;
        if (r->rgba != nullptr) e.tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, r->w, r->h);
        if (e.tex != nullptr) SDL_UpdateTexture(e.tex, nullptr, r->rgba, r->w * 4), e.w = r->w, e.h = r->h;
        drop(r);
        e.read = nullptr;
    }
}

int photo_thumbs_pending(void)
{
    if (ImGui::GetFrameCount() - g_seen > 1) return 0;   // nobody is looking
    for (const Entry &e : g_entry)
        if (e.read != nullptr) return 1;
    return 0;
}

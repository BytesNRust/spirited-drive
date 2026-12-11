/* The SDL3 platform's player folder files and the settings' read cache (platform_sdl3.c split by responsibility; the shared names are in platform_sdl3_private.h). */
#include "formats/path_case.h"
#include "platform/platform.h"

#include "formats/modpath.h"
#include "formats/validate.h"
#include "game/sys/key_latch.h"
#include "game/sys/data_path.h"
#include "game/sys/file_url.h"
#include "game/sys/game_name.h"
#include "game/sys/port_log.h"
#include "tnfs_version.h"
#include "platform/sdl3/input_script.h"
#include "platform/sdl3/input_shared.h"
#include "platform/sdl3/pad_keys.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <unistd.h>   /* fsync */
#include <limits.h>   /* realpath: symbolic links out of the mods directory are refused */
#define TNFS_HAVE_REALPATH 1
#endif
#include "platform/sdl3/platform_sdl3_private.h"

/* The XDG spec has XDG_DATA_HOME used only when it is an absolute path; SDL takes an empty or a relative one as it is (no folder at all, or one under wherever the game was
 * started from), so such a value is dropped before SDL is asked. */
static void ignore_bad_xdg_data_home(void)
{
#ifdef SDL_PLATFORM_LINUX
    const char *const xdg = SDL_getenv("XDG_DATA_HOME");
    if (xdg != NULL && xdg[0] != '/') SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "XDG_DATA_HOME");
#endif
}

/* The player's folder: --user DIR, else $TNFS_PREF_DIR (tests, modders), else one folder named USER_FOLDER_NAME in the OS's per-user data directory
 * (SDL_GetPrefPath without an organisation, so no tnfs/tnfs). NULL when the platform has none. --mods has no say in it. */
const char *sdl3_user_dir(char *out, size_t out_size)
{
    static char *pref;
    if (sdl3_user_override[0] != '\0') {
        SDL_snprintf(out, out_size, "%s", sdl3_user_override);
        SDL_CreateDirectory(out);
        return out;
    }
    const char *const env = SDL_getenv("TNFS_PREF_DIR");
    if (env != NULL && env[0] != '\0') {
        SDL_snprintf(out, out_size, "%s/", env);
        SDL_CreateDirectory(out);
        return out;
    }
    if (pref == NULL) {
        ignore_bad_xdg_data_home();
        pref = SDL_GetPrefPath(NULL, USER_FOLDER_NAME);
    }
    if (pref == NULL) return NULL;
    SDL_snprintf(out, out_size, "%s", pref);
    return out;
}

bool platform_user_dir(char *out, size_t out_size)
{
    return sdl3_user_dir(out, out_size) != NULL;
}

int platform_open_user_dir(void)
{
    char dir[1200], url[3700];
    if (sdl3_user_dir(dir, sizeof dir) == NULL || file_url_from_path(dir, url, sizeof url) == 0) return 0;
    return SDL_OpenURL(url) ? 1 : 0;
}

int platform_open_log_dir(void)
{
    char dir[1300], url[3700];
    if (!port_log_dir(dir, sizeof dir)) {   /* no log was opened (no folder for it): where the logs go */
        if (sdl3_user_dir(dir, sizeof dir) == NULL) return 0;
        const size_t n = strlen(dir);
        snprintf(dir + n, sizeof dir - n, "%slogs", n > 0 && (dir[n - 1] == '/' || dir[n - 1] == '\\') ? "" : "/");
    }
    (void)SDL_CreateDirectory(dir);   /* a folder that is not there yet (a run whose log went beside the player's files) is made, and opens empty */
    return file_url_from_path(dir, url, sizeof url) != 0 && SDL_OpenURL(url) ? 1 : 0;
}

int platform_open_repo_page(void)
{
    return SDL_OpenURL(GAME_REPO_URL) ? 1 : 0;
}

const char *sdl3_user_path(const char *name, char *out, size_t out_size)
{
    char dir[1200];
    if (strpbrk(name, "/\\") != NULL || strcmp(name, "..") == 0 || sdl3_user_dir(dir, sizeof dir) == NULL) return NULL;
    SDL_snprintf(out, out_size, "%s%s", dir, name);
    return out;
}

/* port (perf): the settings' .cfg files are read by every port_*() accessor, many times a frame (from the band threads
 * too), each an open, read and mkdir. A copy of the bytes is kept for CFG_CACHE_MS: a write or remove through this layer
 * drops it at once, so a menu's change applies immediately, and a file edited from outside is seen within the interval. */
enum { CFG_CACHE_SLOTS = 8, CFG_CACHE_MS = 50 };   /* port.cfg, the three modes' files, controls.cfg and room */
static struct {
    char path[1024];
    uint8_t *data;
    size_t size;
    Uint64 at;
} cfg_cache[CFG_CACHE_SLOTS];
static atomic_flag cfg_lock = ATOMIC_FLAG_INIT;
static Uint64 cfg_writes;   /* with the lock: a read that spans a write does not keep what it read */

static void cfg_lock_take(void) { while (atomic_flag_test_and_set_explicit(&cfg_lock, memory_order_acquire)) {} }
static void cfg_lock_give(void) { atomic_flag_clear_explicit(&cfg_lock, memory_order_release); }

static int cfg_cacheable(const char *name)
{
    const size_t n = strlen(name);
    return n > 4 && strcmp(name + n - 4, ".cfg") == 0;
}

static void cfg_cache_drop(const char *path)   /* with the lock held */
{
    for (int i = 0; i < CFG_CACHE_SLOTS; i++)
        if (cfg_cache[i].data != NULL && strcmp(cfg_cache[i].path, path) == 0) {
            SDL_free(cfg_cache[i].data);
            cfg_cache[i].data = NULL;
        }
}

static void cfg_cache_forget(const char *path)
{
    cfg_lock_take();
    cfg_writes++;
    cfg_cache_drop(path);
    cfg_lock_give();
}

/* a text file the player edits (.cfg, .ini, .txt) without a UTF-8 byte order mark at its start (Notepad, VS Code and PowerShell put one): the first line would read as an unknown key */
static uint8_t *without_bom(const char *name, uint8_t *data, size_t *size)
{
    const size_t n = strlen(name);
    const bool text = n > 4 && (strcmp(name + n - 4, ".cfg") == 0 || strcmp(name + n - 4, ".ini") == 0 || strcmp(name + n - 4, ".txt") == 0);
    if (!text || data == NULL || *size < 3 || data[0] != 0xEF || data[1] != 0xBB || data[2] != 0xBF) return data;
    memmove(data, data + 3, *size - 3 + 1);   /* with the terminating zero SDL_LoadFile leaves past the size */
    *size -= 3;
    return data;
}

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    char path[1024];
    if (sdl3_user_path(name, path, sizeof path) == NULL) return NULL;
    if (!cfg_cacheable(name)) return without_bom(name, SDL_LoadFile(path, size), size);
    const Uint64 now = SDL_GetTicks();
    cfg_lock_take();
    for (int i = 0; i < CFG_CACHE_SLOTS; i++) {
        if (cfg_cache[i].data == NULL || strcmp(cfg_cache[i].path, path) != 0 || now - cfg_cache[i].at >= CFG_CACHE_MS) continue;
        uint8_t *copy = SDL_malloc(cfg_cache[i].size + 1);
        if (copy != NULL) {
            memcpy(copy, cfg_cache[i].data, cfg_cache[i].size + 1);
            *size = cfg_cache[i].size;
        }
        cfg_lock_give();
        return copy;
    }
    const Uint64 writes_before = cfg_writes;
    cfg_lock_give();
    uint8_t *data = without_bom(name, SDL_LoadFile(path, size), size);
    cfg_lock_take();
    if (cfg_writes != writes_before) {
        cfg_lock_give();
        return data;
    }
    cfg_cache_drop(path);
    uint8_t *keep = data != NULL ? SDL_malloc(*size + 1) : NULL;
    if (keep != NULL) {
        int slot = 0;
        for (int i = 0; i < CFG_CACHE_SLOTS; i++)
            if (cfg_cache[i].data == NULL) { slot = i; break; }
        memcpy(keep, data, *size + 1);   /* SDL_LoadFile's buffer has a terminating zero past the size */
        SDL_free(cfg_cache[slot].data);
        SDL_snprintf(cfg_cache[slot].path, sizeof cfg_cache[slot].path, "%s", path);
        cfg_cache[slot].data = keep, cfg_cache[slot].size = *size, cfg_cache[slot].at = now;
    }
    cfg_lock_give();
    return data;
}

/* the bytes in `path`, on the disk and not only in the system's buffers when it returns true */
static bool write_to_disk(const char *path, const uint8_t *data, size_t size)
{
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    if (io == NULL) return false;
    bool ok = SDL_WriteIO(io, data, size) == size && SDL_FlushIO(io);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    FILE *file = SDL_GetPointerProperty(SDL_GetIOProperties(io), SDL_PROP_IOSTREAM_STDIO_FILE_POINTER, NULL);
    if (ok && file != NULL) ok = fsync(fileno(file)) == 0;
#endif
    return SDL_CloseIO(io) && ok;
}

/* port (TNFS_FRAME_STATS=1): a user file that took over 5 ms to write (the write, the fsync and the rename), by name: the finish line's frame saves the replay on this thread */
static void log_slow_user_write(const char *name, size_t size, uint64_t began_ns, uint64_t synced_ns)
{
    static int on = -1;
    if (on < 0) {
        const char *env = SDL_getenv("TNFS_FRAME_STATS");
        on = env != NULL && env[0] == '1';
    }
    if (!on) return;
    const uint64_t done = SDL_GetTicksNS();
    if (done - began_ns < 5000000) return;
    port_log("user file: %s, %u bytes, %u ms (write and fsync %u ms)\n", name, (unsigned)size, (unsigned)((done - began_ns) / 1000000),
             (unsigned)((synced_ns - began_ns) / 1000000));
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    char path[1024], temp[1100];
    if (sdl3_user_path(name, path, sizeof path) == NULL) return false;
    const uint64_t began_ns = SDL_GetTicksNS();
    cfg_cache_forget(path);
    /* Write beside the target and rename, so a crash cannot truncate a good file. The name is this write's own: two running games do not mix their bytes. */
    SDL_snprintf(temp, sizeof temp, "%s.%llx.%llx.tmp", path, (unsigned long long)SDL_GetCurrentThreadID(), (unsigned long long)SDL_GetPerformanceCounter());
    if (!write_to_disk(temp, data, size)) {
        port_log("platform: cannot write %s: %s\n", temp, SDL_GetError());
        SDL_RemovePath(temp);
        return false;
    }
    const uint64_t synced_ns = SDL_GetTicksNS();
    bool renamed = SDL_RenamePath(temp, path);
    SDL_PathInfo target;
    const bool folder = !renamed && SDL_GetPathInfo(path, &target) && target.type == SDL_PATHTYPE_DIRECTORY;   /* it stays in the way: no use waiting */
    int retries = 0;
    for (; !renamed && !folder && retries < 250; retries++) {   /* Windows: the target is open in a reader for an instant (a scanner for longer), and the rename is refused: up to half a second */
        SDL_Delay(2);
        renamed = SDL_RenamePath(temp, path);
    }
    if (!renamed) {
        port_log("platform: cannot rename %s: %s (%d retries)\n", temp, folder ? "the target is a folder" : SDL_GetError(), retries);
        SDL_RemovePath(temp);
        return false;
    }
    cfg_cache_forget(path);   /* a read that began before the rename may have kept the old bytes */
    log_slow_user_write(name, size, began_ns, synced_ns);
    return true;
}

bool platform_remove_user_file(const char *name)
{
    char path[1024];
    if (sdl3_user_path(name, path, sizeof path) == NULL) return false;
    cfg_cache_forget(path);
    return SDL_RemovePath(path);
}

bool platform_user_file_exists(const char *name)
{
    char path[1024];
    SDL_PathInfo info;
    return sdl3_user_path(name, path, sizeof path) != NULL && SDL_GetPathInfo(path, &info)
           && info.type == SDL_PATHTYPE_FILE;
}

static int compare_names(const void *a, const void *b)
{
    return SDL_strcasecmp(*(char *const *)a, *(char *const *)b);
}

char **platform_list_user_files(const char *pattern, int *count)
{
    char dir[1200];
    *count = 0;
    if (sdl3_user_dir(dir, sizeof dir) == NULL) return NULL;
    return platform_list_files(dir, pattern, count);
}

char **platform_list_files(const char *dir, const char *pattern, int *count)
{
    *count = 0;
    char **names = SDL_GlobDirectory(dir, pattern, SDL_GLOB_CASEINSENSITIVE, count);
    char found[1600];
    if (names == NULL && path_spelled(dir, found, sizeof found)) names = SDL_GlobDirectory(found, pattern, SDL_GLOB_CASEINSENSITIVE, count);   /* the folder in another case */
    if (names == NULL || *count == 0) {
        SDL_free(names);
        *count = 0;
        return NULL;
    }
    SDL_qsort(names, (size_t)*count, sizeof *names, compare_names);
    return names;
}

void platform_free_names(char **names)
{
    SDL_free(names);
}

/* The SDL3 platform's player folder files and the settings' read cache (platform_sdl3.c split by responsibility; the shared names are in platform_sdl3_private.h). */
#include "formats/path_case.h"
#include "platform/platform.h"

#include "formats/modpath.h"
#include "formats/validate.h"
#include "game/sys/data_folder.h"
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

/* The player's folder: --user DIR, else $TNFS_PREF_DIR (tests, modders), else the data folder (game/sys/data_folder.h: where location.cfg says, else one folder named
 * USER_FOLDER_NAME in the OS's per-user data directory). NULL when the platform has none, or the one location.cfg names is not there. --mods has no say in it. */
static DataFolder found;   /* without --user and the variable: looked for once, a run keeps its folder */
static int looked;
static DataFolderLock *held;   /* this program's hold on its data folder */

const char *sdl3_user_dir(char *out, size_t out_size)
{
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
    if (!looked) {
        data_folder_find(NULL, &found);
        looked = found.state != DATA_FOLDER_NONE;
    }
    if (found.state != DATA_FOLDER_DEFAULT && found.state != DATA_FOLDER_MOVED) return NULL;
    SDL_snprintf(out, out_size, "%s", found.dir);
    return out;
}

PlatformDataFolder platform_data_folder_hold(char *where, size_t cap)
{
    char dir[DATA_FOLDER_PATH];
    if (cap > 0) where[0] = '\0';
    if (sdl3_user_dir(dir, sizeof dir) == NULL) {
        if (found.state != DATA_FOLDER_MISSING) return PLATFORM_DATA_HELD;   /* no folder at all: the run goes on as it did */
        SDL_snprintf(where, cap, "%s", found.dir[0] != '\0' ? found.dir : found.base);
        return PLATFORM_DATA_MISSING;
    }
    SDL_snprintf(where, cap, "%s", dir);
    if (held == NULL) held = data_folder_lock(dir);   /* kept until the program ends */
    return held != NULL ? PLATFORM_DATA_HELD : PLATFORM_DATA_BUSY;
}

void platform_data_folder_release(void)
{
    data_folder_unlock(held);
    held = NULL;
    looked = 0;   /* after a move the folder is another one */
}

bool platform_user_dir(char *out, size_t out_size)
{
    return sdl3_user_dir(out, out_size) != NULL;
}

void platform_data_folder_says(const char *title, PlatformDataFolder why, const char *where)
{
    char text[1500];
    SDL_snprintf(text, sizeof text,
                 why == PLATFORM_DATA_MISSING ? "The data folder was not found:\n%s\n\nIs its drive connected? Nothing was changed."
                                              : "The data folder is being moved:\n%s\n\nStart again when that has finished.",
                 where);
    fprintf(stderr, "%s\n", text);
    (void)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, NULL);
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

int platform_open_controls_dir(void)
{
    char dir[1300], url[3700];
    if (sdl3_user_dir(dir, sizeof dir) == NULL) return 0;
    const size_t n = strlen(dir);
    snprintf(dir + n, sizeof dir - n, "controls/");
    (void)SDL_CreateDirectory(dir);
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

/* Saved games, replays, ghosts and the devices' controls have their own folders in the player's folder, by the name's extension (platform.h, platform_migrate_user_subfolders). */
static const char *user_subfolder(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL) return NULL;
    if (SDL_strcasecmp(dot, ".SAV") == 0 || SDL_strcasecmp(dot, ".VAR") == 0) return "saves";
    if (SDL_strcasecmp(dot, ".RPL") == 0 || SDL_strcasecmp(dot, ".RPX") == 0) return "replays";
    if (SDL_strcasecmp(dot, ".GHO") == 0 || SDL_strcasecmp(dot, ".GHR") == 0) return "ghosts";
    if (SDL_strcasecmp(dot, ".controls") == 0) return "controls";   /* one file per device model (control_banks.h) */
    return NULL;
}

/* the path `name` is kept at: in its folder when it has one (made when `make`), else at the root */
static const char *user_kept_path(const char *name, char *out, size_t out_size, bool make)
{
    char dir[1200];
    const char *sub = user_subfolder(name);
    if (sub == NULL || strpbrk(name, "/\\") != NULL || strcmp(name, "..") == 0 || sdl3_user_dir(dir, sizeof dir) == NULL) return sdl3_user_path(name, out, out_size);
    char folder[1300];
    SDL_snprintf(folder, sizeof folder, "%s%s", dir, sub);
    if (make) SDL_CreateDirectory(folder);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(folder, &info) || info.type != SDL_PATHTYPE_DIRECTORY) return NULL;   /* in the way, or not made: the root's */
    SDL_snprintf(out, out_size, "%s/%s", folder, name);
    return out;
}

static bool is_regular(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

/* where `name` is now: in its folder, else (an older version's, or a move that failed) at the root; NULL when it has no valid path */
static const char *user_found_path(const char *name, char *out, size_t out_size)
{
    char kept[1024];
    if (user_kept_path(name, kept, sizeof kept, false) != NULL && user_subfolder(name) != NULL && is_regular(kept)) {
        SDL_snprintf(out, out_size, "%s", kept);
        return out;
    }
    return sdl3_user_path(name, out, out_size);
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
    if (user_found_path(name, path, sizeof path) == NULL) return NULL;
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
    if (sdl3_user_path(name, path, sizeof path) == NULL) return false;   /* a name that is not a plain one */
    if (user_subfolder(name) != NULL && user_kept_path(name, path, sizeof path, true) == NULL) sdl3_user_path(name, path, sizeof path);   /* its folder cannot be made: at the root */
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
    char root[1024];
    if (user_subfolder(name) != NULL && sdl3_user_path(name, root, sizeof root) != NULL && strcmp(root, path) != 0) SDL_RemovePath(root);   /* the older copy at the root */
    log_slow_user_write(name, size, began_ns, synced_ns);
    return true;
}

bool platform_remove_user_file(const char *name)
{
    char path[1024], root[1024];
    if (sdl3_user_path(name, root, sizeof root) == NULL) return false;
    cfg_cache_forget(root);
    bool ok = false;
    if (user_subfolder(name) != NULL && user_kept_path(name, path, sizeof path, false) != NULL && is_regular(path)) ok = SDL_RemovePath(path);
    if (ok && !is_regular(root)) return true;
    return SDL_RemovePath(root) || ok;   /* both places: it does not come back from the root */
}

bool platform_user_file_exists(const char *name)
{
    char path[1024];
    return user_found_path(name, path, sizeof path) != NULL && is_regular(path);
}

static int compare_names(const void *a, const void *b)
{
    return SDL_strcasecmp(*(char *const *)a, *(char *const *)b);
}

/* the names of `a` (the first `na` of it) and `b`, case-insensitively sorted, the same name once (a's); one block like SDL_GlobDirectory's, frees both lists */
static char **merge_names(char **a, int na, char **b, int nb, int *count)
{
    size_t bytes = sizeof(char *) * (size_t)(na + nb + 1);
    for (int i = 0; i < na; i++) bytes += strlen(a[i]) + 1;
    for (int i = 0; i < nb; i++) bytes += strlen(b[i]) + 1;
    char **all = SDL_malloc(bytes);
    if (all == NULL) {   /* out of memory: what the root had */
        SDL_free(a);
        *count = nb;
        return b;
    }
    char *text = (char *)(all + na + nb + 1);
    int n = 0;
    for (int i = 0; i < na; i++) {
        all[n++] = text;
        text += SDL_snprintf(text, strlen(a[i]) + 1, "%s", a[i]) + 1;
    }
    for (int i = 0; i < nb; i++) {
        bool dup = false;
        for (int j = 0; j < na && !dup; j++) dup = SDL_strcasecmp(a[j], b[i]) == 0;
        if (dup) continue;
        all[n++] = text;
        text += SDL_snprintf(text, strlen(b[i]) + 1, "%s", b[i]) + 1;
    }
    SDL_free(a), SDL_free(b);
    SDL_qsort(all, (size_t)n, sizeof *all, compare_names);
    all[n] = NULL;
    *count = n;
    return all;
}

char **platform_list_user_files(const char *pattern, int *count)
{
    char dir[1200];
    *count = 0;
    if (sdl3_user_dir(dir, sizeof dir) == NULL) return NULL;
    int n = 0;
    char **names = platform_list_files(dir, pattern, &n);
    static const char *const folders[] = { "saves", "replays", "controls" };
    for (size_t i = 0; i < SDL_arraysize(folders); i++) {   /* a name in its folder wins over the same name at the root */
        char sub[1300];
        int m = 0;
        SDL_snprintf(sub, sizeof sub, "%s%s", dir, folders[i]);
        char **more = platform_list_files(sub, pattern, &m);
        if (more == NULL) continue;
        int kept = 0;
        for (int j = 0; j < m; j++)   /* only what that folder keeps (a stray file there is not a save) */
            if (user_subfolder(more[j]) != NULL && strcmp(user_subfolder(more[j]), folders[i]) == 0) more[kept++] = more[j];
        names = merge_names(more, kept, names, n, &n);
    }
    *count = n;
    return n > 0 ? names : (platform_free_names(names), NULL);
}

int platform_migrate_user_subfolders(void)
{
    char dir[1200];
    int count = 0, moved = 0;
    if (sdl3_user_dir(dir, sizeof dir) == NULL) return 0;
    char **names = platform_list_files(dir, "*", &count);
    for (int i = 0; i < count; i++) {
        char from[1400], to[1024];
        if (user_subfolder(names[i]) == NULL || strchr(names[i], '/') != NULL) continue;
        SDL_snprintf(from, sizeof from, "%s%s", dir, names[i]);
        if (!is_regular(from)) continue;
        if (user_kept_path(names[i], to, sizeof to, true) == NULL) {
            port_log("user: %s stays where it is, its folder cannot be made\n", names[i]);
            continue;
        }
        if (SDL_GetPathInfo(to, NULL)) continue;   /* one by that name is there already: neither is overwritten */
        cfg_cache_forget(from);
        if (SDL_RenamePath(from, to)) moved++;
        else port_log("user: %s stays where it is, cannot be moved: %s\n", names[i], SDL_GetError());
    }
    platform_free_names(names);
    if (moved > 0) port_log("user: %d saved game(s) and replay(s) moved to saves/ and replays/\n", moved);
    return moved;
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

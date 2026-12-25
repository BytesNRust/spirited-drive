/* game/sys/data_folder.h: the pointer (location.cfg) and the lock. SDL for the files (UTF-8 on every system), the OS for the lock. */
#include "game/sys/data_folder.h"
#include "game/sys/game_name.h"

#include <SDL3/SDL.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#elif !defined(__EMSCRIPTEN__)
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static int is_separator(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

/* `path` as a folder, with a trailing separator: 0 when it does not fit */
static int as_folder(const char *path, char *out, size_t cap)
{
    const size_t n = strlen(path);
    const int ends = n > 0 && is_separator(path[n - 1]);
    return (size_t)SDL_snprintf(out, cap, ends ? "%s" : "%s/", path) < cap;
}

/* two spellings of one folder (both end in a separator): a link on the way or the file system's case on Unix, the two separators and case on Windows */
static int same_folder(const char *a, const char *b)
{
#ifdef _WIN32
    for (; *a != '\0' && *b != '\0'; ++a, ++b)
        if (!(is_separator(*a) && is_separator(*b)) && SDL_tolower((unsigned char)*a) != SDL_tolower((unsigned char)*b)) return 0;
    return *a == *b;
#else
    struct stat x, y;
    return strcmp(a, b) == 0 || (stat(a, &x) == 0 && stat(b, &y) == 0 && x.st_dev == y.st_dev && x.st_ino == y.st_ino);
#endif
}

static int is_absolute(const char *path)
{
#ifdef _WIN32
    if (path[0] != '\0' && path[1] == ':' && is_separator(path[2])) return 1;
    return is_separator(path[0]) && is_separator(path[1]);   /* a network share */
#else
    return path[0] == '/';
#endif
}

static int is_directory(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}

static int is_file(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

/* the first line of `text`, without a byte order mark, its line end or spaces after it */
static void first_line(const char *text, char *out, size_t cap)
{
    if (strncmp(text, "\xef\xbb\xbf", 3) == 0) text += 3;
    size_t n = strcspn(text, "\r\n");
    while (n > 0 && (text[n - 1] == ' ' || text[n - 1] == '\t')) --n;
    if (n >= cap) n = 0;
    memcpy(out, text, n);
    out[n] = '\0';
}

/* the folder holding `dir` (which ends in a separator) is there: so a `dir` that is not there was deleted, not left on a drive that is not connected */
static int parent_is_there(const char *dir)
{
    char up[DATA_FOLDER_PATH];
    size_t n = strlen(dir);
    if (n >= sizeof up) return 0;
    memcpy(up, dir, n + 1);
    while (n > 0 && is_separator(up[n - 1])) up[--n] = '\0';
    while (n > 0 && !is_separator(up[n - 1])) up[--n] = '\0';
    return n > 0 && is_directory(up);
}

void data_folder_resolve(const char *user, const char *env, const char *base, DataFolder *out)
{
    memset(out, 0, sizeof *out);
    const char *const given = user != NULL && user[0] != '\0' ? user : env != NULL && env[0] != '\0' ? env : NULL;
    out->state = DATA_FOLDER_NONE;
    if (given != NULL) {
        if (as_folder(given, out->dir, sizeof out->dir)) out->state = DATA_FOLDER_GIVEN;
        return;
    }
    if (base == NULL || base[0] == '\0' || !as_folder(base, out->base, sizeof out->base)) return;
    char pointer[DATA_FOLDER_PATH + 32], line[DATA_FOLDER_PATH];
    SDL_snprintf(pointer, sizeof pointer, "%s%s", out->base, DATA_FOLDER_POINTER);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(pointer, &info)) {
        out->state = DATA_FOLDER_DEFAULT;
        SDL_strlcpy(out->dir, out->base, sizeof out->dir);
        return;
    }
    out->state = DATA_FOLDER_MISSING;
    size_t size = 0;
    char *const text = info.type == SDL_PATHTYPE_FILE ? (char *)SDL_LoadFile(pointer, &size) : NULL;
    if (text == NULL) return;
    first_line(text, line, sizeof line);
    SDL_free(text);
    if (!is_absolute(line) || !as_folder(line, out->dir, sizeof out->dir)) {
        out->dir[0] = '\0';
        return;
    }
    if (strcmp(out->dir, out->base) == 0) {
        out->state = DATA_FOLDER_DEFAULT;
        return;
    }
    char mark[DATA_FOLDER_PATH + 32];
    SDL_snprintf(mark, sizeof mark, "%s%s", out->dir, DATA_FOLDER_MARK);
    if (is_directory(out->dir) && is_file(mark)) out->state = DATA_FOLDER_MOVED;
    else if (!is_directory(out->dir) && parent_is_there(out->dir)) {
        /* the player deleted it: the pointer is as good as none (a drive that is not connected has no parent either) */
        out->state = DATA_FOLDER_DEFAULT;
        SDL_strlcpy(out->dir, out->base, sizeof out->dir);
    }
}

void data_folder_find(const char *user, DataFolder *out)
{
    const char *const env = SDL_getenv("TNFS_PREF_DIR");
    char *base = NULL;
    if ((user == NULL || user[0] == '\0') && (env == NULL || env[0] == '\0')) {
#ifdef SDL_PLATFORM_LINUX
        /* the XDG spec has XDG_DATA_HOME used only when it is an absolute path; SDL takes an empty or a relative one as it is (no folder at all, or one under wherever the
         * program was started from), so such a value is dropped before SDL is asked */
        const char *const xdg = SDL_getenv("XDG_DATA_HOME");
        if (xdg != NULL && xdg[0] != '/') SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "XDG_DATA_HOME");
#endif
        base = SDL_GetPrefPath(NULL, GAME_NAME);
    }
    data_folder_resolve(user, env, base, out);
    SDL_free(base);
}

int data_folder_use_beside(const char *user, const char *install)
{
    const char *const env = SDL_getenv("TNFS_PREF_DIR");
    if ((user != NULL && user[0] != '\0') || (env != NULL && env[0] != '\0') || install == NULL || install[0] == '\0') return 0;
    char dir[DATA_FOLDER_PATH];
    char folder[DATA_FOLDER_PATH];
    if (!as_folder(install, dir, sizeof dir) || (size_t)SDL_snprintf(folder, sizeof folder, "%srecompdata/", dir) >= sizeof folder) return 0;
    if (!is_directory(folder)) return 0;
    return SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_PREF_DIR", folder, true) ? 1 : 0;
}

static int failed(char *why, size_t why_cap, const char *what)
{
    SDL_snprintf(why, why_cap, "%s: %s", what, SDL_GetError());
    return 0;
}

/* `text` in `path`, whole or not at all */
static int write_whole(const char *path, const char *text)
{
    char tmp[DATA_FOLDER_PATH + 40];
    SDL_snprintf(tmp, sizeof tmp, "%s.tmp", path);
    SDL_IOStream *const io = SDL_IOFromFile(tmp, "wb");
    if (io == NULL) return 0;
    const size_t n = strlen(text);
    int ok = SDL_WriteIO(io, text, n) == n && SDL_FlushIO(io);
    ok = SDL_CloseIO(io) && ok;
    ok = ok && SDL_RenamePath(tmp, path);
    if (!ok) (void)SDL_RemovePath(tmp);
    return ok;
}

int data_folder_point(const char *base, const char *dir, char *why, size_t why_cap)
{
    char from[DATA_FOLDER_PATH], to[DATA_FOLDER_PATH], pointer[DATA_FOLDER_PATH + 32], mark[DATA_FOLDER_PATH + 32], line[DATA_FOLDER_PATH + 2];
    why[0] = '\0';
    if (base == NULL || dir == NULL || !as_folder(base, from, sizeof from) || !as_folder(dir, to, sizeof to))
        return SDL_snprintf(why, why_cap, "the folder's path is too long"), 0;
    SDL_snprintf(pointer, sizeof pointer, "%s%s", from, DATA_FOLDER_POINTER);
    if (same_folder(from, to)) return !is_file(pointer) || SDL_RemovePath(pointer) ? 1 : failed(why, why_cap, "cannot remove " DATA_FOLDER_POINTER);
    if (!is_absolute(to) || strpbrk(to, "\r\n") != NULL || !is_directory(to)) return SDL_snprintf(why, why_cap, "not a folder: %s", dir), 0;
    SDL_snprintf(mark, sizeof mark, "%s%s", to, DATA_FOLDER_MARK);
    if (!is_file(mark) && !SDL_SaveFile(mark, "", 0)) return failed(why, why_cap, "cannot write in the folder");
    SDL_snprintf(line, sizeof line, "%s\n", to);
    if (!SDL_CreateDirectory(from) || !write_whole(pointer, line)) return failed(why, why_cap, "cannot write " DATA_FOLDER_POINTER);
    return 1;
}

struct DataFolderLock {
#ifdef _WIN32
    HANDLE file;
#else
    int file;
#endif
};

#ifdef _WIN32
static int take(DataFolderLock *lock, const char *path, int alone)
{
    wchar_t *const wide = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path, strlen(path) + 1);
    if (wide == NULL) return 0;
    lock->file = CreateFileW(wide, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    SDL_free(wide);
    if (lock->file == INVALID_HANDLE_VALUE) return 1;   /* no lock can be made here: nobody is kept out */
    OVERLAPPED at;
    memset(&at, 0, sizeof at);
    if (LockFileEx(lock->file, LOCKFILE_FAIL_IMMEDIATELY | (alone ? LOCKFILE_EXCLUSIVE_LOCK : 0), 0, 1, 0, &at)) return 1;
    const DWORD error = GetLastError();
    if (error != ERROR_LOCK_VIOLATION && error != ERROR_IO_PENDING) return 1;   /* this file system cannot lock */
    CloseHandle(lock->file);
    return 0;
}
#elif !defined(__EMSCRIPTEN__)
static int take(DataFolderLock *lock, const char *path, int alone)
{
    lock->file = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0644);   /* not passed on to the game the Manager starts */
    if (lock->file < 0) lock->file = open(path, O_RDONLY | O_CLOEXEC);
    if (lock->file < 0) return 1;   /* no lock can be made here (a folder that is read only, or not there): nobody is kept out */
    if (flock(lock->file, (alone ? LOCK_EX : LOCK_SH) | LOCK_NB) == 0) return 1;
    if (errno != EWOULDBLOCK) return 1;   /* this file system cannot lock */
    close(lock->file);
    return 0;
}
#else
static int take(DataFolderLock *lock, const char *path, int alone)
{
    (void)path, (void)alone;
    lock->file = -1;
    return 1;
}
#endif

static DataFolderLock *lock_of(const char *dir, int alone)
{
    char folder[DATA_FOLDER_PATH], mark[DATA_FOLDER_PATH + 32];
    if (dir == NULL || dir[0] == '\0' || !as_folder(dir, folder, sizeof folder)) return NULL;
    SDL_snprintf(mark, sizeof mark, "%s%s", folder, DATA_FOLDER_MARK);
    DataFolderLock *const lock = (DataFolderLock *)SDL_calloc(1, sizeof *lock);
    if (lock != NULL && take(lock, mark, alone)) return lock;
    SDL_free(lock);
    return NULL;
}

DataFolderLock *data_folder_lock(const char *dir) { return lock_of(dir, 0); }
DataFolderLock *data_folder_lock_alone(const char *dir) { return lock_of(dir, 1); }

DataFolderLock *data_folder_lock_alone_wait(const char *dir, int ms)
{
    const Uint64 end = SDL_GetTicks() + (Uint64)(ms > 0 ? ms : 0);
    for (;;) {
        DataFolderLock *const lock = lock_of(dir, 1);
        if (lock != NULL || SDL_GetTicks() >= end) return lock;
        SDL_Delay(20);
    }
}

void data_folder_unlock(DataFolderLock *lock)
{
    if (lock == NULL) return;
#ifdef _WIN32
    CloseHandle(lock->file);
#elif !defined(__EMSCRIPTEN__)
    close(lock->file);
#endif
    SDL_free(lock);
}

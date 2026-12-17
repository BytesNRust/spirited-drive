/* game/sys/data_folder.h, the mover: copy, verify every file, write location.cfg, then delete only what was copied and verified. Until location.cfg is written the old folder
 * is the only true one, and the half copy carries a marker. Links are never followed: they are copied as links and removed as links. SDL and the system's calls only. */
#include "game/sys/data_folder.h"
#include "game/sys/game_name.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#else
#include <limits.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#endif

#define HALF_MARK ".spirited-drive-moving"
#define TEST_FILE ".tnfs-test"
#define SLICE (4 * 1024 * 1024)   /* bytes copied or compared in one step */
#define REMOVES 400               /* old files deleted in one step */
#define CHUNK (256 * 1024)
#define PATH_CAP (DATA_FOLDER_PATH + 1024)

typedef enum { KIND_NONE, KIND_FILE, KIND_DIR, KIND_LINK } Kind;

/* ---- the system ---- */

#ifdef _WIN32
static wchar_t *wide_of(const char *path)
{
    return (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path, strlen(path) + 1);
}

static Kind kind_of(const char *path)
{
    wchar_t *const w = wide_of(path);
    if (w == NULL) return KIND_NONE;
    WIN32_FIND_DATAW found;
    const HANDLE h = FindFirstFileW(w, &found);
    SDL_free(w);
    if (h == INVALID_HANDLE_VALUE) return KIND_NONE;
    FindClose(h);
    /* other reparse points (files kept online) are files: reading them fetches them */
    if ((found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && (found.dwReserved0 == IO_REPARSE_TAG_SYMLINK || found.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT))
        return KIND_LINK;
    return (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ? KIND_DIR : KIND_FILE;
}

static HANDLE open_entry(const char *path, DWORD access, DWORD flags)
{
    wchar_t *const w = wide_of(path);
    if (w == NULL) return INVALID_HANDLE_VALUE;
    const HANDLE h = CreateFileW(w, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | flags, NULL);
    SDL_free(w);
    return h;
}

static int same_folder(const char *a, const char *b)
{
    BY_HANDLE_FILE_INFORMATION ia, ib;
    const HANDLE ha = open_entry(a, 0, 0), hb = open_entry(b, 0, 0);
    const int same = ha != INVALID_HANDLE_VALUE && hb != INVALID_HANDLE_VALUE && GetFileInformationByHandle(ha, &ia) && GetFileInformationByHandle(hb, &ib) &&
                     ia.dwVolumeSerialNumber == ib.dwVolumeSerialNumber && ia.nFileIndexHigh == ib.nFileIndexHigh && ia.nFileIndexLow == ib.nFileIndexLow;
    if (ha != INVALID_HANDLE_VALUE) CloseHandle(ha);
    if (hb != INVALID_HANDLE_VALUE) CloseHandle(hb);
    return same;
}

static void real_of(const char *path, char *out, size_t cap)
{
    SDL_strlcpy(out, path, cap);
    const HANDLE h = open_entry(path, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    wchar_t w[PATH_CAP];
    const DWORD n = GetFinalPathNameByHandleW(h, w, PATH_CAP, 0);
    CloseHandle(h);
    if (n == 0 || n >= PATH_CAP) return;
    char *const utf8 = SDL_iconv_string("UTF-8", "UTF-16LE", (const char *)w, ((size_t)n + 1) * sizeof *w);
    if (utf8 != NULL) SDL_strlcpy(out, strncmp(utf8, "\\\\?\\", 4) == 0 && utf8[5] == ':' ? utf8 + 4 : utf8, cap);
    SDL_free(utf8);
}

static uint64_t free_bytes(const char *dir)
{
    wchar_t *const w = wide_of(dir);
    ULARGE_INTEGER n;
    const int ok = w != NULL && GetDiskFreeSpaceExW(w, &n, NULL, NULL);
    SDL_free(w);
    return ok ? n.QuadPart : UINT64_MAX;
}

/* the link's own data, written on a new entry: a junction needs no right, a symbolic link may (then this fails, and the move says which) */
static int copy_link(const char *from, const char *to)
{
    static unsigned char data[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
    DWORD n = 0, ignored = 0;
    HANDLE h = open_entry(from, 0, FILE_FLAG_OPEN_REPARSE_POINT);
    if (h == INVALID_HANDLE_VALUE) return 0;
    BY_HANDLE_FILE_INFORMATION info;
    const int read = GetFileInformationByHandle(h, &info) && DeviceIoControl(h, FSCTL_GET_REPARSE_POINT, NULL, 0, data, sizeof data, &n, NULL);
    CloseHandle(h);
    wchar_t *const w = wide_of(to);
    if (!read || w == NULL) return SDL_free(w), 0;
    const int folder = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    int made;
    if (folder) made = CreateDirectoryW(w, NULL) != 0;
    else {
        h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        made = h != INVALID_HANDLE_VALUE;
        if (made) CloseHandle(h);
    }
    SDL_free(w);
    if (!made) return 0;
    h = open_entry(to, GENERIC_WRITE, FILE_FLAG_OPEN_REPARSE_POINT);
    const int set = h != INVALID_HANDLE_VALUE && DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, data, n, NULL, 0, &ignored, NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!set) (void)SDL_RemovePath(to);
    return set;
}
#else
static Kind kind_of(const char *path)
{
    struct stat st;
    if (lstat(path, &st) != 0) return KIND_NONE;
    return S_ISLNK(st.st_mode) ? KIND_LINK : S_ISDIR(st.st_mode) ? KIND_DIR : KIND_FILE;
}

static int same_folder(const char *a, const char *b)
{
    struct stat sa, sb;
    return stat(a, &sa) == 0 && stat(b, &sb) == 0 && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

static void real_of(const char *path, char *out, size_t cap)
{
    char real[PATH_MAX];
    SDL_strlcpy(out, realpath(path, real) != NULL ? real : path, cap);
}

static uint64_t free_bytes(const char *dir)
{
    struct statvfs v;
    return statvfs(dir, &v) == 0 ? (uint64_t)v.f_bavail * v.f_frsize : UINT64_MAX;
}

static int copy_link(const char *from, const char *to)
{
    char target[PATH_CAP];
    const ssize_t n = readlink(from, target, sizeof target - 1);
    if (n <= 0) return 0;
    target[n] = '\0';
    return symlink(target, to) == 0;
}
#endif

/* ---- paths ---- */

static int is_separator(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

static int is_absolute(const char *path)
{
#ifdef _WIN32
    if (path[0] != '\0' && path[1] == ':' && is_separator(path[2])) return 1;
    return is_separator(path[0]) && is_separator(path[1]);
#else
    return path[0] == '/';
#endif
}

static int as_folder(const char *path, char *out, size_t cap)
{
    const size_t n = strlen(path);
    const int ends = n > 0 && is_separator(path[n - 1]);
    return (size_t)SDL_snprintf(out, cap, ends ? "%s" : "%s/", path) < cap;
}

/* `folder` (ends in a separator) and a name under it */
static void under(char *out, const char *folder, const char *name) { SDL_snprintf(out, PATH_CAP, "%s%s", folder, name); }

/* without the separator a folder's path ends in (lstat follows a link that is named with one) */
static void trim(char *path)
{
    for (size_t n = strlen(path); n > 1 && is_separator(path[n - 1]) && path[n - 2] != ':'; --n) path[n - 1] = '\0';
}

/* whether `path` is `folder` or somewhere under it, by what the two are and not by how they are written */
static int inside(const char *path, const char *folder)
{
    char at[PATH_CAP];
    real_of(path, at, sizeof at);
    for (;;) {
        trim(at);
        if (same_folder(at, folder)) return 1;
        size_t n = strlen(at);
        while (n > 0 && !is_separator(at[n - 1])) --n;
        if (n == 0 || at[n] == '\0') return 0;
        at[n] = '\0';
    }
}

/* ---- what a folder holds ---- */

/* the names at the top of a data folder that are not the player's data: never copied, never deleted by a move */
static int not_data(const char *name)
{
    return strcmp(name, DATA_FOLDER_MARK) == 0 || strcmp(name, HALF_MARK) == 0 || strcmp(name, DATA_FOLDER_POINTER) == 0 || strcmp(name, TEST_FILE) == 0 || strcmp(name, "cache") == 0;
}

static SDL_EnumerationResult SDLCALL any_entry(void *found, const char *dir, const char *name)
{
    (void)dir;
    if (not_data(name) || strcmp(name, ".DS_Store") == 0 || SDL_strcasecmp(name, "desktop.ini") == 0 || SDL_strcasecmp(name, "Thumbs.db") == 0) return SDL_ENUM_CONTINUE;
    *(int *)found = 1;
    return SDL_ENUM_SUCCESS;
}

typedef enum { HOLDS_NOTHING, HOLDS_HALF_COPY, HOLDS_DATA, HOLDS_OTHER } Holds;

static Holds holds(const char *folder)
{
    char path[PATH_CAP];
    under(path, folder, HALF_MARK);
    if (kind_of(path) != KIND_NONE) return HOLDS_HALF_COPY;
    under(path, folder, "gamedata");
    if (kind_of(path) != KIND_NONE) return HOLDS_DATA;
    int any = 0;
    (void)SDL_EnumerateDirectory(folder, any_entry, &any);
    if (!any) return HOLDS_NOTHING;
    under(path, folder, DATA_FOLDER_MARK);
    return kind_of(path) != KIND_NONE ? HOLDS_DATA : HOLDS_OTHER;
}

typedef struct {
    char *name;   /* under the data folder */
    Kind kind;
    uint64_t size;
    SDL_Time changed;
    int copied;   /* made in the new folder and verified */
} Entry;

typedef struct {
    Entry *entry;
    int count, room;
    uint64_t bytes;
    int files;
    size_t longest;
    int failed;
} List;

static void list_free(List *list)
{
    for (int i = 0; i < list->count; ++i) SDL_free(list->entry[i].name);
    SDL_free(list->entry);
    memset(list, 0, sizeof *list);
}

static void list_folder(List *list, const char *root, const char *prefix);

typedef struct {
    List *list;
    const char *root, *prefix;   /* prefix: "" at the top, else "a/b/" */
} Visit;

static SDL_EnumerationResult SDLCALL add_entry(void *userdata, const char *dir, const char *name)
{
    const Visit *const visit = (const Visit *)userdata;
    List *const list = visit->list;
    (void)dir;
    if (visit->prefix[0] == '\0' && not_data(name)) return SDL_ENUM_CONTINUE;
    char relative[PATH_CAP], path[PATH_CAP];
    SDL_snprintf(relative, sizeof relative, "%s%s", visit->prefix, name);
    under(path, visit->root, relative);
    Entry e = { NULL, kind_of(path), 0, 0, 0 };
    if (e.kind == KIND_FILE) {
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE) return list->failed = 1, SDL_ENUM_FAILURE;   /* a socket, or a file that cannot be read */
        e.size = info.size;
        e.changed = info.modify_time;
    }
    if (list->count == list->room) {
        const int room = list->room ? list->room * 2 : 256;
        Entry *const grown = (Entry *)SDL_realloc(list->entry, (size_t)room * sizeof *grown);
        if (grown == NULL) return list->failed = 1, SDL_ENUM_FAILURE;
        list->entry = grown;
        list->room = room;
    }
    e.name = SDL_strdup(relative);
    if (e.kind == KIND_NONE || e.name == NULL) return SDL_free(e.name), list->failed = 1, SDL_ENUM_FAILURE;
    list->entry[list->count++] = e;
    list->bytes += e.size;
    list->files += e.kind == KIND_FILE;
    if (strlen(relative) > list->longest) list->longest = strlen(relative);
    if (e.kind == KIND_DIR) {
        SDL_strlcat(relative, "/", sizeof relative);
        list_folder(list, visit->root, relative);
    }
    return list->failed ? SDL_ENUM_FAILURE : SDL_ENUM_CONTINUE;
}

/* a folder's entries, each before what is under it */
static void list_folder(List *list, const char *root, const char *prefix)
{
    char path[PATH_CAP];
    under(path, root, prefix);
    const Visit visit = { list, root, prefix };
    if (!SDL_EnumerateDirectory(path, add_entry, (void *)&visit)) list->failed = 1;
}

/* ---- the check ---- */

static DataDest refused(char *why, size_t cap, const char *text)
{
    if (cap > 0) SDL_strlcpy(why, text, cap);
    return DATA_DEST_REFUSED;
}

static int can_write(const char *folder)
{
    char path[PATH_CAP];
    under(path, folder, TEST_FILE);
    if (!SDL_SaveFile(path, "test", 4)) return 0;
    size_t n = 0;
    char *const read = (char *)SDL_LoadFile(path, &n);
    const int same = read != NULL && n == 4 && memcmp(read, "test", 4) == 0;
    SDL_free(read);
    return SDL_RemovePath(path) && same;
}

DataDest data_folder_check(const char *from, const char *dest, const char *program, char *target, size_t target_cap, char *why, size_t why_cap)
{
    if (why_cap > 0) why[0] = '\0';
    if (target_cap > 0) target[0] = '\0';
    char old[DATA_FOLDER_PATH], chosen[DATA_FOLDER_PATH], holder[DATA_FOLDER_PATH];
    SDL_PathInfo info;
    if (from == NULL || dest == NULL || !is_absolute(dest) || !SDL_GetPathInfo(dest, &info) || info.type != SDL_PATHTYPE_DIRECTORY) return refused(why, why_cap, "That is not a folder.");
    if (!as_folder(from, old, sizeof old) || !as_folder(dest, chosen, sizeof chosen)) return refused(why, why_cap, "The folder's path is too long.");
    if (inside(chosen, old)) return refused(why, why_cap, "That is inside the data folder.");
    if (program != NULL && program[0] != '\0' && inside(chosen, program)) return refused(why, why_cap, "That is inside the program's folder, which an update replaces.");
    if (!can_write(chosen)) return refused(why, why_cap, "Cannot write in that folder.");
    DataDest answer = DATA_DEST_EMPTY;
    const Holds there = holds(chosen);
    SDL_strlcpy(holder, chosen, sizeof holder);
    if (there == HOLDS_DATA) answer = DATA_DEST_HAS_DATA;
    else if (there == HOLDS_OTHER) {
        if ((size_t)SDL_snprintf(holder, sizeof holder, "%s%s/", chosen, GAME_NAME) >= sizeof holder) return refused(why, why_cap, "The folder's path is too long.");
        answer = DATA_DEST_SUBFOLDER;
        if (SDL_GetPathInfo(holder, &info)) {
            if (info.type != SDL_PATHTYPE_DIRECTORY || holds(holder) == HOLDS_OTHER) return refused(why, why_cap, "The " GAME_NAME " folder there holds other files.");
            if (inside(holder, old)) return refused(why, why_cap, "The data is there already.");
            if (holds(holder) == HOLDS_DATA) answer = DATA_DEST_HAS_DATA;
        }
    }
    if (strlen(holder) >= target_cap) return refused(why, why_cap, "The folder's path is too long.");
    if (answer != DATA_DEST_HAS_DATA) {
        List list = { 0 };
        list_folder(&list, old, "");
        const int failed = list.failed;
        const uint64_t bytes = list.bytes;
        const size_t longest = list.longest;
        list_free(&list);
        if (failed) return refused(why, why_cap, "Cannot read the whole data folder.");
        if (bytes + bytes / 100 > free_bytes(chosen)) return refused(why, why_cap, "There is not enough room there.");
#ifdef _WIN32
        if (strlen(holder) + longest >= MAX_PATH) return refused(why, why_cap, "The paths would be too long for Windows. Choose a shorter folder.");
#else
        (void)longest;
#endif
    }
    SDL_strlcpy(target, holder, target_cap);
    return answer;
}

/* ---- the move ---- */

struct DataMove {
    DataFolderLock *lock;
    char base[DATA_FOLDER_PATH], from[DATA_FOLDER_PATH], to[DATA_FOLDER_PATH];
    List list;
    int at;                  /* the entry being copied; while removing, the one to delete next (backwards) */
    SDL_IOStream *in, *out;  /* copying: in and out; verifying: the old file and the new one */
    int verifying;
    uint64_t moved;          /* bytes of the entry at hand so far */
    int made_target, cancel;
    DataMoveState state;
    DataMoveProgress progress;
    unsigned char a[CHUNK], b[CHUNK];
};

static void close_files(DataMove *m)
{
    if (m->in != NULL) (void)SDL_CloseIO(m->in);
    if (m->out != NULL) (void)SDL_CloseIO(m->out);
    m->in = m->out = NULL;
}

/* the half copy goes: what this move made, nothing else */
static void undo(DataMove *m)
{
    close_files(m);
    char path[PATH_CAP];
    for (int i = SDL_min(m->at, m->list.count - 1); i >= 0; --i) {
        under(path, m->to, m->list.entry[i].name);
        (void)SDL_RemovePath(path);   /* a link goes as a link; a folder only when it is empty */
    }
    under(path, m->to, HALF_MARK);
    (void)SDL_RemovePath(path);
    if (m->made_target) {
        under(path, m->to, DATA_FOLDER_MARK);   /* written by a pointing that then failed */
        (void)SDL_RemovePath(path);
        (void)SDL_RemovePath(m->to);
    }
}

static void end(DataMove *m, DataMoveState state)
{
    m->state = state;
    data_folder_unlock(m->lock);
    m->lock = NULL;
}

static void fail(DataMove *m, const char *what, const char *name)
{
    SDL_snprintf(m->progress.why, sizeof m->progress.why, "%s: %s", what, name);
    undo(m);
    end(m, DATA_MOVE_FAILED);
}

/* What a move that was cut short left in `to` goes: listed from `to` itself (the source may have changed since), a link as a link and never entered, so
 * nothing outside `to` is reached. 0 when something stays. */
static int clear_half_copy(const char *to)
{
    List left;
    memset(&left, 0, sizeof left);
    list_folder(&left, to, "");
    int gone = !left.failed;
    char path[PATH_CAP];
    for (int i = left.count - 1; gone && i >= 0; --i) {
        under(path, to, left.entry[i].name);
        gone = SDL_RemovePath(path);
    }
    list_free(&left);
    return gone;
}

DataMove *data_folder_move_start(const char *base, const char *from, const char *target, char *why, size_t why_cap)
{
    if (why_cap > 0) why[0] = '\0';
    DataMove *const m = (DataMove *)SDL_calloc(1, sizeof *m);
    const char *wrong = NULL;
    if (m == NULL || base == NULL || from == NULL || target == NULL || !is_absolute(target) || !as_folder(base, m->base, sizeof m->base) || !as_folder(from, m->from, sizeof m->from) ||
        !as_folder(target, m->to, sizeof m->to)) {
        wrong = "The folder cannot be used.";
    } else if ((m->lock = data_folder_lock_alone(m->from)) == NULL) {
        wrong = "Close the game and Studio first.";
    } else {
        SDL_PathInfo info;
        const int exists = SDL_GetPathInfo(m->to, &info);
        if (inside(m->to, m->from)) wrong = "That is inside the data folder.";
        else if (exists && (info.type != SDL_PATHTYPE_DIRECTORY || holds(m->to) == HOLDS_DATA || holds(m->to) == HOLDS_OTHER)) wrong = "That folder holds other files.";
        else if (inside(m->from, m->to) && holds(m->to) == HOLDS_HALF_COPY) wrong = "That folder holds the data folder.";
        else {
            list_folder(&m->list, m->from, "");
            char mark[PATH_CAP];
            under(mark, m->to, HALF_MARK);
            if (m->list.failed) wrong = "Cannot read the whole data folder.";
            else if (exists && holds(m->to) == HOLDS_HALF_COPY && !clear_half_copy(m->to)) wrong = "Cannot clear what an earlier move left there.";
            else if (!exists && !SDL_CreateDirectory(m->to)) wrong = "Cannot make the folder.";
            else {
                m->made_target = !exists;
                if (!SDL_SaveFile(mark, "", 0)) wrong = "Cannot write in that folder.";
            }
        }
    }
    if (wrong != NULL) {
        if (why_cap > 0) SDL_strlcpy(why, wrong, why_cap);
        data_folder_move_free(m != NULL ? (m->state = DATA_MOVE_FAILED, m) : NULL);
        return NULL;
    }
    m->progress.bytes_total = m->list.bytes;
    m->progress.files_total = m->list.files;
    m->state = DATA_MOVE_RUNNING;
    return m;
}

/* one slice of the entry at hand; `budget` is what is left of the step's bytes */
static void copy_slice(DataMove *m, size_t *budget)
{
    Entry *const e = &m->list.entry[m->at];
    char old[PATH_CAP], new_[PATH_CAP];
    under(old, m->from, e->name);
    under(new_, m->to, e->name);
    if (e->kind != KIND_FILE) {
        if (e->kind == KIND_DIR ? !SDL_CreateDirectory(new_) : !copy_link(old, new_)) {
            fail(m, e->kind == KIND_DIR ? "Cannot make a folder" : "Cannot copy a link", e->name);
            return;
        }
        e->copied = 1;
        ++m->at;
        return;
    }
    if (m->in == NULL) {
        m->moved = 0;
        m->in = SDL_IOFromFile(old, "rb");
        m->out = SDL_IOFromFile(new_, m->verifying ? "rb" : "wb");
        if (m->in == NULL || m->out == NULL) {
            fail(m, "Cannot copy", e->name);
            return;
        }
    }
    const size_t n = SDL_ReadIO(m->in, m->a, CHUNK);
    if (n == 0 && SDL_GetIOStatus(m->in) != SDL_IO_STATUS_EOF) {
        fail(m, "Cannot read", e->name);
        return;
    }
    if (n > 0) {
        if (!m->verifying) {
            if (SDL_WriteIO(m->out, m->a, n) != n) {
                fail(m, "Cannot write (is the disk full?)", e->name);
                return;
            }
            m->progress.bytes_done += n;
        } else if (SDL_ReadIO(m->out, m->b, n) != n || memcmp(m->a, m->b, n) != 0) {
            fail(m, "The copy is not the same", e->name);
            return;
        }
        m->moved += n;
        *budget -= SDL_min(*budget, n);
        return;
    }
    /* the end of the old file */
    const int whole = m->moved == e->size && (!m->verifying || SDL_ReadIO(m->out, m->b, 1) == 0);
    const int flushed = m->verifying || SDL_FlushIO(m->out);
    const int closed = SDL_CloseIO(m->out);
    m->out = NULL;
    close_files(m);
    if (!whole || !flushed || !closed) {
        fail(m, whole ? "Cannot write (is the disk full?)" : "A file changed or was cut short", e->name);
        return;
    }
    if (!m->verifying) {
        m->verifying = 1;
        return;
    }
    m->verifying = 0;
    e->copied = 1;
    ++m->progress.files_done;
    ++m->at;
}

static void point(DataMove *m)
{
    char mark[PATH_CAP], why[DATA_FOLDER_WHY];
    under(mark, m->to, HALF_MARK);
    if (!SDL_RemovePath(mark) || !data_folder_point(m->base, m->to, why, sizeof why)) {
        fail(m, "Cannot write " DATA_FOLDER_POINTER, m->base);
        return;
    }
    m->progress.removing = 1;
    m->at = m->list.count - 1;
}

static void remove_old(DataMove *m)
{
    char path[PATH_CAP];
    for (int n = 0; n < REMOVES && m->at >= 0; ++n, --m->at) {
        const Entry *const e = &m->list.entry[m->at];
        under(path, m->from, e->name);
        if (!e->copied || kind_of(path) != e->kind) continue;
        SDL_PathInfo info;
        if (e->kind == KIND_FILE && (!SDL_GetPathInfo(path, &info) || info.size != e->size || info.modify_time != e->changed)) continue;   /* not the file that was copied */
        if (SDL_RemovePath(path) && e->kind == KIND_FILE) m->progress.freed += e->size;
    }
    if (m->at >= 0) return;
    under(path, m->from, DATA_FOLDER_MARK);
    (void)SDL_RemovePath(path);
    end(m, DATA_MOVE_DONE);
}

DataMoveState data_folder_move_step(DataMove *m, DataMoveProgress *progress)
{
    if (m->state == DATA_MOVE_RUNNING) {
        if (m->progress.removing) {
            remove_old(m);
        } else if (m->cancel) {
            undo(m);
            end(m, DATA_MOVE_CANCELLED);
        } else {
            size_t budget = SLICE;
            while (m->state == DATA_MOVE_RUNNING && m->at < m->list.count && budget > 0) copy_slice(m, &budget);
            if (m->state == DATA_MOVE_RUNNING && m->at == m->list.count) point(m);
        }
    }
    if (progress != NULL) *progress = m->progress;
    return m->state;
}

void data_folder_move_cancel(DataMove *m)
{
    if (m != NULL && !m->progress.removing) m->cancel = 1;
}

void data_folder_move_free(DataMove *m)
{
    if (m == NULL) return;
    if (m->state == DATA_MOVE_RUNNING && !m->progress.removing) undo(m);
    close_files(m);
    data_folder_unlock(m->lock);
    list_free(&m->list);
    SDL_free(m);
}

/* game/sys/data_folder's mover: what a destination would do, a move done, refused, cancelled, failed for lack of room, killed half way; links; the old files untouched until
 * location.cfg is written. Run with "die BASE FROM TO" it is a move that stops half way; with "full BASE FROM TO", a move on a disk with no room. */
#ifndef _WIN32
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include "game/sys/data_folder.h"
#include "test.h"
#include "rmtree.h"
#include "test_tmp.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#define BIG (10 * 1024 * 1024)   /* more than one step copies */

static char root[900];

static void path_of(char *out, size_t cap, const char *leaf) { SDL_snprintf(out, cap, "%s/%s", root, leaf); }

static void make(const char *leaf, char *out, size_t cap)
{
    path_of(out, cap, leaf);
    CHECK(SDL_CreateDirectory(out));
}

static void put(const char *dir, const char *name, size_t size, int seed)
{
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s/%s", dir, name);
    unsigned char *const bytes = (unsigned char *)SDL_malloc(size + 1);
    for (size_t i = 0; i < size; ++i) bytes[i] = (unsigned char)(i * 7 + (size_t)seed);
    CHECK(SDL_SaveFile(path, bytes, size));
    SDL_free(bytes);
}

/* the file is there with what put() wrote */
static int has(const char *dir, const char *name, size_t size, int seed)
{
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s/%s", dir, name);
    size_t n = 0;
    unsigned char *const bytes = (unsigned char *)SDL_LoadFile(path, &n);
    int same = bytes != NULL && n == size;
    for (size_t i = 0; same && i < size; ++i) same = bytes[i] == (unsigned char)(i * 7 + (size_t)seed);
    SDL_free(bytes);
    return same;
}

static int there(const char *dir, const char *name)
{
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s/%s", dir, name);
    return SDL_GetPathInfo(path, NULL);
}

/* a player folder: files in folders, a non-ASCII name, an empty folder, a file of several steps, and a cache that is not data */
static void fill(const char *dir)
{
    char sub[1100];
    SDL_snprintf(sub, sizeof sub, "%s/gamedata/SIMDATA", dir);
    CHECK(SDL_CreateDirectory(sub));
    SDL_snprintf(sub, sizeof sub, "%s/mods", dir);
    CHECK(SDL_CreateDirectory(sub));
    SDL_snprintf(sub, sizeof sub, "%s/cache", dir);
    CHECK(SDL_CreateDirectory(sub));
    put(dir, "gamedata/SIMDATA/BIG.BIN", BIG, 3);
    put(dir, "stats.cfg", 100, 1);
    put(dir, "J\xc3\xbcrgen.rpl", 5000, 2);
    put(dir, "empty.cfg", 0, 0);
    put(dir, "cache/thumb.bin", 10, 4);
}

static int all_there(const char *dir)
{
    return has(dir, "gamedata/SIMDATA/BIG.BIN", BIG, 3) && has(dir, "stats.cfg", 100, 1) && has(dir, "J\xc3\xbcrgen.rpl", 5000, 2) && has(dir, "empty.cfg", 0, 0) && there(dir, "mods");
}

/* steps a move to its end; `untouched`, if given, is checked at every step the pointer is not written: the old files are all there */
static DataMoveState run_move(DataMove *move, DataMoveProgress *p, const char *base, const char *untouched)
{
    DataMoveState state;
    int steps = 0;
    do {
        state = data_folder_move_step(move, p);
        if (untouched != NULL && !there(base, DATA_FOLDER_POINTER)) CHECK(all_there(untouched));
    } while (state == DATA_MOVE_RUNNING && ++steps < 100000);
    return state;
}

static void destinations(void)
{
    char from[1000], dest[1000], program[1000], target[DATA_FOLDER_PATH], why[DATA_FOLDER_WHY], want[1100];
    make("c-from", from, sizeof from);
    fill(from);
    make("c-empty", dest, sizeof dest);
    CHECK(data_folder_check(from, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);
    SDL_snprintf(want, sizeof want, "%s/", dest);
    CHECK(strcmp(target, want) == 0 && !there(dest, ".tnfs-test"));
    put(dest, ".DS_Store", 4, 0);   /* the system's own files do not count */
    CHECK(data_folder_check(from, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);
    put(dest, "letter.txt", 4, 0);
    CHECK(data_folder_check(from, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_SUBFOLDER);
    SDL_snprintf(want, sizeof want, "%s/Spirited Drive/", dest);
    CHECK(strcmp(target, want) == 0 && !there(dest, "Spirited Drive"));
    make("c-used", dest, sizeof dest);
    fill(dest);
    CHECK(data_folder_check(from, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_HAS_DATA);
    /* refused: itself, inside the data folder, inside the program's folder, not a folder, not absolute */
    make("c-from/inside", dest, sizeof dest);
    CHECK(data_folder_check(from, from, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_REFUSED && why[0] != '\0');
    CHECK(data_folder_check(from, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_REFUSED);
    make("c-program", program, sizeof program);
    make("c-program/data", dest, sizeof dest);
    CHECK(data_folder_check(from, dest, program, target, sizeof target, why, sizeof why) == DATA_DEST_REFUSED);
    path_of(dest, sizeof dest, "c-nowhere");
    CHECK(data_folder_check(from, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_REFUSED && !there(root, "c-nowhere"));
    CHECK(data_folder_check(from, "relative", NULL, target, sizeof target, why, sizeof why) == DATA_DEST_REFUSED);
#ifndef _WIN32
    make("c-readonly", dest, sizeof dest);
    CHECK(chmod(dest, 0500) == 0);
    if (geteuid() != 0) CHECK(data_folder_check(from, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_REFUSED);
    chmod(dest, 0700);
#endif
}

static void done(void)
{
    char base[1000], dest[1000], target[DATA_FOLDER_PATH], why[DATA_FOLDER_WHY];
    make("d-base", base, sizeof base);
    fill(base);
    make("d-dest", dest, sizeof dest);
    put(dest, "letter.txt", 4, 0);
    CHECK(data_folder_check(base, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_SUBFOLDER);
    DataMove *const move = data_folder_move_start(base, base, target, why, sizeof why);
    CHECK(move != NULL);
    if (move == NULL) return;
    CHECK(data_folder_lock(base) == NULL);   /* nobody starts while it runs */
    DataMoveProgress p;
    memset(&p, 0, sizeof p);
    CHECK(run_move(move, &p, base, base) == DATA_MOVE_DONE);
    data_folder_move_free(move);
    CHECK(p.files_done == p.files_total && p.files_total == 4 && p.bytes_done == p.bytes_total && p.freed == p.bytes_total && p.removing);
    DataFolder f;
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MOVED && strcmp(f.dir, target) == 0);
    CHECK(all_there(target) && !there(target, "cache/thumb.bin") && !there(target, ".spirited-drive-moving"));
    CHECK(!there(base, "stats.cfg") && !there(base, "gamedata") && !there(base, "mods") && there(base, "cache/thumb.bin") && there(base, DATA_FOLDER_POINTER));
    CHECK(has(dest, "letter.txt", 4, 0));
    /* and back to the default folder: no pointer left */
    char back[DATA_FOLDER_PATH];
    CHECK(data_folder_check(target, base, NULL, back, sizeof back, why, sizeof why) == DATA_DEST_EMPTY);
    DataMove *const again = data_folder_move_start(base, target, back, why, sizeof why);
    CHECK(again != NULL);
    if (again == NULL) return;
    CHECK(run_move(again, &p, base, NULL) == DATA_MOVE_DONE);
    data_folder_move_free(again);
    CHECK(all_there(base) && !there(base, DATA_FOLDER_POINTER) && !there(target, "stats.cfg"));
}

static void busy_and_cancel(void)
{
    char base[1000], dest[1000], target[DATA_FOLDER_PATH], why[DATA_FOLDER_WHY];
    make("x-base", base, sizeof base);
    fill(base);
    make("x-dest", dest, sizeof dest);
    CHECK(data_folder_check(base, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);
    DataFolderLock *const game = data_folder_lock(base);
    why[0] = '\0';
    CHECK(data_folder_move_start(base, base, target, why, sizeof why) == NULL && why[0] != '\0');
    data_folder_unlock(game);
    DataMove *const move = data_folder_move_start(base, base, target, why, sizeof why);
    CHECK(move != NULL);
    if (move == NULL) return;
    DataMoveProgress p;
    memset(&p, 0, sizeof p);
    CHECK(data_folder_move_step(move, &p) == DATA_MOVE_RUNNING && !p.removing);
    data_folder_move_cancel(move);
    CHECK(run_move(move, &p, base, base) == DATA_MOVE_CANCELLED);
    data_folder_move_free(move);
    CHECK(all_there(base) && !there(base, DATA_FOLDER_POINTER));
    CHECK(data_folder_check(base, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);   /* the half copy is gone */
    DataFolderLock *const after = data_folder_lock(base);
    CHECK(after != NULL);
    data_folder_unlock(after);
}

#ifndef _WIN32
static int run_self(const char *self, const char *how, const char *base, const char *from, const char *to)
{
    const char *const args[] = { self, how, base, from, to, NULL };
    SDL_Process *const p = SDL_CreateProcess(args, false);
    int code = -1;
    if (p == NULL) return code;
    SDL_WaitProcess(p, true, &code);
    SDL_DestroyProcess(p);
    return code;
}

static void killed_and_full(const char *self)
{
    char base[1000], dest[1000], target[DATA_FOLDER_PATH], why[DATA_FOLDER_WHY];
    make("k-base", base, sizeof base);
    fill(base);
    make("k-dest", dest, sizeof dest);
    CHECK(data_folder_check(base, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);
    CHECK(run_self(self, "full", base, base, target) == 0);
    CHECK(all_there(base) && !there(base, DATA_FOLDER_POINTER) && !there(dest, "stats.cfg") && !there(dest, "gamedata"));
    CHECK(run_self(self, "die", base, base, target) == 0);
    CHECK(all_there(base) && !there(base, DATA_FOLDER_POINTER) && there(dest, ".spirited-drive-moving"));
    DataFolder f;
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_DEFAULT);
    /* the half copy is never used, and the move can be made again over it */
    CHECK(data_folder_check(base, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);
    DataMove *const move = data_folder_move_start(base, base, target, why, sizeof why);
    CHECK(move != NULL);
    if (move == NULL) return;
    DataMoveProgress p;
    CHECK(run_move(move, &p, base, base) == DATA_MOVE_DONE);
    data_folder_move_free(move);
    CHECK(all_there(target));
}

/* A move cut short, then made again over what it left (written here as a kill leaves it: the mark, what had been copied). Meanwhile the player deleted a
 * replay and put a real folder, with its files, where a link to a work folder was */
static void made_again(void)
{
    char base[1000], dest[1000], work[1000], path[1100], target[DATA_FOLDER_PATH], why[DATA_FOLDER_WHY];
    make("r-base", base, sizeof base);
    fill(base);
    SDL_snprintf(path, sizeof path, "%s/mods/x", base);
    CHECK(SDL_CreateDirectory(path));
    put(path, "car.ini", 20, 5);
    make("r-work", work, sizeof work);
    put(work, "car.ini", 20, 5);
    make("r-dest", dest, sizeof dest);
    CHECK(data_folder_check(base, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);
    put(dest, ".spirited-drive-moving", 0, 0);
    SDL_snprintf(path, sizeof path, "%s/mods", dest);
    CHECK(SDL_CreateDirectory(path));
    SDL_snprintf(path, sizeof path, "%s/mods/x", dest);
    CHECK(symlink(work, path) == 0);
    SDL_snprintf(path, sizeof path, "%s/replays/gone", dest);
    CHECK(SDL_CreateDirectory(path));
    put(path, "old.rpl", 30, 9);
    DataMove *const move = data_folder_move_start(base, base, target, why, sizeof why);
    CHECK(move != NULL);
    if (move == NULL) return;
    CHECK(has(work, "car.ini", 20, 5));   /* the link in the half copy is removed, never followed */
    DataMoveProgress p;
    CHECK(run_move(move, &p, base, NULL) == DATA_MOVE_DONE);
    data_folder_move_free(move);
    CHECK(has(work, "car.ini", 20, 5));
    CHECK(!there(target, "replays/gone"));   /* deleted since: it does not come back */
    SDL_snprintf(path, sizeof path, "%smods/x", target);
    CHECK(has(path, "car.ini", 20, 5));
}

static void links(void)
{
    char base[1000], dest[1000], work[1000], link[1100], target[DATA_FOLDER_PATH], why[DATA_FOLDER_WHY];
    make("l-base", base, sizeof base);
    fill(base);
    make("l-work", work, sizeof work);
    put(work, "car.ini", 20, 5);
    SDL_snprintf(link, sizeof link, "%s/mods/mine", base);
    CHECK(symlink(work, link) == 0);
    make("l-dest", dest, sizeof dest);
    CHECK(data_folder_check(base, dest, NULL, target, sizeof target, why, sizeof why) == DATA_DEST_EMPTY);
    DataMove *const move = data_folder_move_start(base, base, target, why, sizeof why);
    CHECK(move != NULL);
    if (move == NULL) return;
    DataMoveProgress p;
    CHECK(run_move(move, &p, base, NULL) == DATA_MOVE_DONE);
    data_folder_move_free(move);
    char to[1100] = "";
    SDL_snprintf(link, sizeof link, "%smods/mine", target);
    const ssize_t n = readlink(link, to, sizeof to - 1);
    CHECK(n > 0 && strcmp(to, work) == 0);       /* a link, to the same place */
    CHECK(has(work, "car.ini", 20, 5));          /* what it points at is not the data folder's: neither moved nor deleted */
    CHECK(!there(base, "mods"));
}
#endif

/* the second program */
static int as_child(char **argv)
{
    char why[DATA_FOLDER_WHY];
#ifndef _WIN32
    if (strcmp(argv[1], "full") == 0) {   /* no file may grow past 64 KiB: the write of the big one fails as on a full disk */
        signal(SIGXFSZ, SIG_IGN);
        const struct rlimit limit = { 65536, 65536 };
        if (setrlimit(RLIMIT_FSIZE, &limit) != 0) return 2;
    }
#endif
    DataMove *const move = data_folder_move_start(argv[2], argv[3], argv[4], why, sizeof why);
    if (move == NULL) return 3;
    DataMoveProgress p;
    memset(&p, 0, sizeof p);
    if (strcmp(argv[1], "die") == 0) {
        if (data_folder_move_step(move, &p) != DATA_MOVE_RUNNING) return 4;
        _Exit(0);   /* as a power cut: nothing is tidied up */
    }
    DataMoveState state;
    while ((state = data_folder_move_step(move, &p)) == DATA_MOVE_RUNNING) {}
    data_folder_move_free(move);
    return state == DATA_MOVE_FAILED && p.why[0] != '\0' ? 0 : 5;
}

int main(int argc, char **argv)
{
    if (argc == 5) return as_child(argv);
    char leaf[64];
    SDL_snprintf(leaf, sizeof leaf, "tnfs_data_move_%llu", (unsigned long long)SDL_GetPerformanceCounter());
    test_tmp_template(root, sizeof root, leaf);
    if (!SDL_CreateDirectory(root)) return 1;
    destinations();
    done();
    busy_and_cancel();
#ifndef _WIN32
    killed_and_full(argv[0]);
    links();
    made_again();
#endif
    test_rmtree(root);
    return TEST_REPORT();
}

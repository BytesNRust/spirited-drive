/* game/sys/data_folder: where the player's data is (--user, $TNFS_PREF_DIR, location.cfg, the default), a pointed folder that is not there, and the lock its users hold.
 * Run with "hold DIR FLAG" it is the second program: it takes the shared lock of DIR, makes FLAG and waits until FLAG is gone. */
#ifndef _WIN32
#include <sys/stat.h>
#endif
#include "game/sys/data_folder.h"
#include "test.h"
#include "rmtree.h"
#include "test_tmp.h"

#include <SDL3/SDL.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

static char root[900];

static void path_of(char *out, size_t cap, const char *rel)
{
    SDL_snprintf(out, cap, "%s/%s", root, rel);
}

static int is_there(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info);
}

/* `dir` names the folder `rel` of the test's root, with a trailing separator */
static int names(const char *dir, const char *rel)
{
    char want[1100];
    SDL_snprintf(want, sizeof want, "%s/%s/", root, rel);
    return strcmp(dir, want) == 0;
}

static void write_pointer(const char *base, const char *text)
{
    char file[1100];
    SDL_snprintf(file, sizeof file, "%s/%s", base, DATA_FOLDER_POINTER);
    CHECK(SDL_SaveFile(file, text, strlen(text)));
}

static void make(const char *rel, char *out, size_t cap)
{
    path_of(out, cap, rel);
    CHECK(SDL_CreateDirectory(out));
}

static void order(void)
{
    char base[1000], moved[1000], user[1000], env[1000], why[DATA_FOLDER_WHY];
    make("base", base, sizeof base);
    make("moved", moved, sizeof moved);
    make("user", user, sizeof user);
    make("env", env, sizeof env);
    DataFolder f;
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_DEFAULT && names(f.dir, "base") && names(f.base, "base"));
    data_folder_resolve("", "", base, &f);
    CHECK(f.state == DATA_FOLDER_DEFAULT);
    CHECK(data_folder_point(base, moved, why, sizeof why));
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MOVED && names(f.dir, "moved") && names(f.base, "base"));
    data_folder_resolve(NULL, env, base, &f);
    CHECK(f.state == DATA_FOLDER_GIVEN && names(f.dir, "env") && f.base[0] == '\0');
    data_folder_resolve(user, env, base, &f);
    CHECK(f.state == DATA_FOLDER_GIVEN && names(f.dir, "user"));
    data_folder_resolve(NULL, NULL, NULL, &f);
    CHECK(f.state == DATA_FOLDER_NONE && f.dir[0] == '\0');
    /* back to the default: the pointer goes */
    CHECK(data_folder_point(base, base, why, sizeof why));
    char pointer[1100];
    SDL_snprintf(pointer, sizeof pointer, "%s/%s", base, DATA_FOLDER_POINTER);
    CHECK(!is_there(pointer));
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_DEFAULT);
#ifndef _WIN32
    /* the default folder under another spelling (a link on the way, as macOS's /var) is still the default: no pointer to itself */
    char other[1100];
    SDL_snprintf(other, sizeof other, "%s-link", base);
    CHECK(symlink(base, other) == 0);
    CHECK(data_folder_point(base, moved, why, sizeof why));
    CHECK(data_folder_point(base, other, why, sizeof why) && !is_there(pointer));
    CHECK(unlink(other) == 0);
#endif
}

/* a recompdata folder beside the program (RecompLauncher's data, the Manager opened by hand from the install folder) is the player's folder, unless --user or
 * $TNFS_PREF_DIR say another; without it the default stays */
static void beside_the_install(void)
{
    char install[1000], none[1000], given[1000];
    make("install", install, sizeof install);
    make("noinstall", none, sizeof none);
    make("given", given, sizeof given);
    char data[1100];
    SDL_snprintf(data, sizeof data, "%s/recompdata", install);
    CHECK(SDL_CreateDirectory(data));
    DataFolder f;
    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_PREF_DIR");
    CHECK(!data_folder_use_beside(NULL, none));                 /* no recompdata there: nothing changes */
    CHECK(SDL_getenv("TNFS_PREF_DIR") == NULL);
    CHECK(!data_folder_use_beside(given, install));             /* --user wins */
    CHECK(SDL_getenv("TNFS_PREF_DIR") == NULL);
    CHECK(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_PREF_DIR", given, true));
    CHECK(!data_folder_use_beside(NULL, install));              /* $TNFS_PREF_DIR wins */
    CHECK(strcmp(SDL_getenv("TNFS_PREF_DIR"), given) == 0);
    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_PREF_DIR");
    CHECK(data_folder_use_beside("", install));                 /* an empty --user is none */
    data_folder_find(NULL, &f);                                 /* the game and the Manager both look through this */
    CHECK(f.state == DATA_FOLDER_GIVEN && names(f.dir, "install/recompdata"));
    char file[1100];
    SDL_snprintf(file, sizeof file, "%s/recompdata", none);     /* a file of that name is not a folder */
    CHECK(SDL_SaveFile(file, "x", 1));
    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_PREF_DIR");
    CHECK(!data_folder_use_beside(NULL, none));
    CHECK(SDL_getenv("TNFS_PREF_DIR") == NULL);
}

static void missing(void)
{
    char base[1000], gone[1000], why[DATA_FOLDER_WHY];
    make("base2", base, sizeof base);
    path_of(gone, sizeof gone, "unplugged/data");
    CHECK(!data_folder_point(base, gone, why, sizeof why) && why[0] != '\0');   /* not to a folder that is not there */
    DataFolder f;
    char line[1100];
    SDL_snprintf(line, sizeof line, "%s\n", gone);
    write_pointer(base, line);
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MISSING && names(f.dir, "unplugged/data"));
    CHECK(!is_there(gone));   /* nothing was made */
    data_folder_unlock(data_folder_lock(f.dir));
    CHECK(!is_there(gone));   /* nor by a lock */
    /* a folder that is there but never was a data folder (a mount point left empty) */
    make("unplugged", gone, sizeof gone);
    make("unplugged/data", gone, sizeof gone);
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MISSING);
    /* chosen again, it is the data folder */
    CHECK(data_folder_point(base, gone, why, sizeof why));
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MOVED);
    /* a location.cfg that says nothing usable: never the default in its place */
    const char *const bad[] = { "", "\n", "relative/folder\n" };
    for (int i = 0; i < 3; ++i) {
        write_pointer(base, bad[i]);
        data_folder_resolve(NULL, NULL, base, &f);
        CHECK(f.state == DATA_FOLDER_MISSING && f.dir[0] == '\0');
    }
}

/* a moved folder the player deleted (its drive is there) is "not set": the default folder, never an error that blocks the game or the Manager */
static void deleted(void)
{
    char base[1000], drive[1000], gone[1000], why[DATA_FOLDER_WHY];
    DataFolder f;
    make("base4", base, sizeof base);
    make("drive4", drive, sizeof drive);
    make("drive4/data", gone, sizeof gone);
    CHECK(data_folder_point(base, gone, why, sizeof why));
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MOVED);
    char mark[1100];
    SDL_snprintf(mark, sizeof mark, "%s/%s", gone, DATA_FOLDER_MARK);
    CHECK(SDL_RemovePath(mark));
    CHECK(SDL_RemovePath(gone));
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_DEFAULT && names(f.dir, "base4"));
    CHECK(!is_there(gone));   /* nothing was made there */
}

static void non_ascii(void)
{
    char base[1000], moved[1000], why[DATA_FOLDER_WHY];
    make("base3", base, sizeof base);
    make("J\xc3\xbcrgen \xe2\x80\x93 \xe3\x83\x87\xe3\x83\xbc\xe3\x82\xbf", moved, sizeof moved);
    CHECK(data_folder_point(base, moved, why, sizeof why));
    DataFolder f;
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MOVED && names(f.dir, "J\xc3\xbcrgen \xe2\x80\x93 \xe3\x83\x87\xe3\x83\xbc\xe3\x82\xbf"));
    DataFolderLock *lock = data_folder_lock(f.dir);
    CHECK(lock != NULL);
    data_folder_unlock(lock);
    /* written by hand with a BOM and Windows line ends */
    char line[1100];
    SDL_snprintf(line, sizeof line, "\xef\xbb\xbf%s\r\n", moved);
    write_pointer(base, line);
    data_folder_resolve(NULL, NULL, base, &f);
    CHECK(f.state == DATA_FOLDER_MOVED);
}

/* NULL says that another program holds the folder, and nothing else: a folder no lock can be made in is used all the same */
static void unlockable(void)
{
#ifndef _WIN32
    char dir[1000];
    make("read-only", dir, sizeof dir);
    CHECK(chmod(dir, 0500) == 0);
    DataFolderLock *const lock = data_folder_lock(dir);
    CHECK(lock != NULL);
    data_folder_unlock(lock);
    chmod(dir, 0700);
#endif
}

static void locks(const char *self)
{
    char dir[1000], flag[1000];
    make("locked", dir, sizeof dir);
    DataFolderLock *a = data_folder_lock(dir), *b = data_folder_lock(dir);
    CHECK(a != NULL && b != NULL);   /* the game and the Manager at once */
    CHECK(data_folder_lock_alone(dir) == NULL);
    data_folder_unlock(a);
    data_folder_unlock(b);
    DataFolderLock *alone = data_folder_lock_alone(dir);
    CHECK(alone != NULL && data_folder_lock(dir) == NULL && data_folder_lock_alone(dir) == NULL);
    data_folder_unlock(alone);
    data_folder_unlock(NULL);
    /* another program holds it */
    path_of(flag, sizeof flag, "held");
    const char *const args[] = { self, "hold", dir, flag, NULL };
    SDL_Process *other = SDL_CreateProcess(args, false);
    CHECK(other != NULL);
    if (other == NULL) return;
    for (int i = 0; i < 1000 && !is_there(flag); ++i) SDL_Delay(10);
    CHECK(is_there(flag));
    CHECK(data_folder_lock_alone(dir) == NULL);
    CHECK(SDL_KillProcess(other, true));   /* killed: its lock goes with it */
    int code = 0;
    SDL_WaitProcess(other, true, &code);
    SDL_DestroyProcess(other);
    alone = data_folder_lock_alone(dir);
    CHECK(alone != NULL);
    data_folder_unlock(alone);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "alone") == 0) {   /* for tests/manager_start.sh: 0 when no program holds the folder */
        DataFolderLock *const alone = data_folder_lock_alone(argv[2]);
        data_folder_unlock(alone);
        return alone == NULL;
    }
    if (argc == 4 && strcmp(argv[1], "hold") == 0) {
        DataFolderLock *lock = data_folder_lock(argv[2]);
        if (lock == NULL || !SDL_SaveFile(argv[3], "held", 4)) return 1;
        for (int i = 0; i < 3000; ++i) SDL_Delay(10);
        return 0;
    }
    char leaf[64];
    SDL_snprintf(leaf, sizeof leaf, "tnfs_data_folder_%llu", (unsigned long long)SDL_GetPerformanceCounter());
    test_tmp_template(root, sizeof root, leaf);
    if (!SDL_CreateDirectory(root)) return 1;
    order();
    beside_the_install();
    missing();
    deleted();
    non_ascii();
    unlockable();
    locks(argv[0]);
    test_rmtree(root);
    return TEST_REPORT();
}

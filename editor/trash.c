/* See trash.h. */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "trash.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

enum { TRASH_PATH = 2048, TRIES = 100 };

#ifndef _WIN32   /* no trash there yet: nothing to name */
/* "coastal", then "coastal 2", "coastal 3"... */
static void numbered(const char *name, int i, char *out, size_t cap)
{
    if (i == 1) snprintf(out, cap, "%s", name);
    else snprintf(out, cap, "%s %d", name, i);
}
#endif

static int failed(char *why, size_t why_cap, int error)
{
    snprintf(why, why_cap, "%s", error == EXDEV ? "it is on another disk than your trash; delete it in the file manager" : strerror(error));
    return 0;
}

#if defined(__APPLE__)

static int move_in(const char *dir, const char *name, const char *home, char *why, size_t why_cap)
{
    for (int i = 1; i <= TRIES; ++i) {
        char leaf[512], to[TRASH_PATH];
        numbered(name, i, leaf, sizeof leaf);
        if (snprintf(to, sizeof to, "%s/.Trash/%s", home, leaf) >= (int)sizeof to) return failed(why, why_cap, ENAMETOOLONG);
        if (renamex_np(dir, to, RENAME_EXCL) == 0) return 1;   /* never over what is there: the trash need not be listed to find a free name */
        if (errno != EEXIST) return failed(why, why_cap, errno);
    }
    return failed(why, why_cap, EEXIST);
}

#elif !defined(_WIN32)

/* the path as the .trashinfo file wants it: everything but the plain characters as %XX */
static void encode(const char *path, FILE *f)
{
    for (const unsigned char *c = (const unsigned char *)path; *c != '\0'; ++c) {
        if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr("/-_.~", *c) != NULL) fputc(*c, f);
        else fprintf(f, "%%%02X", *c);
    }
}

static void make_dirs(char *path)
{
    for (char *c = path + 1; *c != '\0'; ++c)
        if (*c == '/') *c = '\0', mkdir(path, 0700), *c = '/';
    mkdir(path, 0700);
}

static int move_in(const char *dir, const char *name, const char *home, char *why, size_t why_cap)
{
    char base[TRASH_PATH], sub[TRASH_PATH], full[TRASH_PATH];
    const char *data = getenv("XDG_DATA_HOME");
    if (data != NULL && data[0] == '/') snprintf(base, sizeof base, "%s/Trash", data);
    else snprintf(base, sizeof base, "%s/.local/share/Trash", home);
    snprintf(sub, sizeof sub, "%s/files", base);
    make_dirs(sub);
    snprintf(sub, sizeof sub, "%s/info", base);
    make_dirs(sub);
    if (dir[0] == '/') snprintf(full, sizeof full, "%s", dir);
    else {
        char here[TRASH_PATH / 2];
        if (getcwd(here, sizeof here) == NULL) return failed(why, why_cap, errno);
        snprintf(full, sizeof full, "%s/%s", here, dir);
    }
    for (int i = 1; i <= TRIES; ++i) {
        char leaf[512], info[TRASH_PATH], to[TRASH_PATH];
        struct stat st;
        numbered(name, i, leaf, sizeof leaf);
        if (snprintf(info, sizeof info, "%s/info/%s.trashinfo", base, leaf) >= (int)sizeof info || snprintf(to, sizeof to, "%s/files/%s", base, leaf) >= (int)sizeof to)
            return failed(why, why_cap, ENAMETOOLONG);
        if (lstat(to, &st) == 0) continue;
        const int fd = open(info, O_WRONLY | O_CREAT | O_EXCL, 0600);   /* the info file takes the name, as the trash's rules say */
        if (fd < 0) {
            if (errno == EEXIST) continue;
            return failed(why, why_cap, errno);
        }
        FILE *f = fdopen(fd, "w");
        if (f == NULL) {
            close(fd), unlink(info);
            return failed(why, why_cap, errno);
        }
        char when[32];
        const time_t now = time(NULL);
        strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%S", localtime(&now));
        fputs("[Trash Info]\nPath=", f);
        encode(full, f);
        fprintf(f, "\nDeletionDate=%s\n", when);
        if (fclose(f) == 0 && rename(dir, to) == 0) return 1;
        const int error = errno;
        unlink(info);
        return failed(why, why_cap, error);
    }
    return failed(why, why_cap, EEXIST);
}

#else

/* the Recycle Bin; where Windows has none for the disk, it asks before destroying anything */
static int move_in(const char *dir, const char *name, const char *home, char *why, size_t why_cap)
{
    (void)name, (void)home;
    char from[TRASH_PATH + 1] = "";   /* a list of full paths, one more NUL at its end */
    if (_fullpath(from, dir, TRASH_PATH - 1) == NULL) return failed(why, why_cap, ENAMETOOLONG);
    from[strlen(from) + 1] = '\0';
    SHFILEOPSTRUCTA op = { 0 };
    op.wFunc = FO_DELETE;
    op.pFrom = from;
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOF_WANTNUKEWARNING;
    const int code = SHFileOperationA(&op);
    if (code == 0 && !op.fAnyOperationsAborted) return 1;
    snprintf(why, why_cap, "Windows did not move it to the Recycle Bin (code %d)", code);
    return 0;
}

#endif

int trash_move(const char *dir, char *why, size_t why_cap)
{
    const char *home = getenv("HOME");
    struct stat st;
#ifdef _WIN32
    if (home == NULL) home = "";   /* the Recycle Bin is not found from it */
#else
    if (home == NULL || home[0] == '\0') {
        snprintf(why, why_cap, "there is no trash to move it to (no home folder)");
        return 0;
    }
#endif
    if (stat(dir, &st) != 0 || !(S_ISDIR(st.st_mode) || S_ISREG(st.st_mode))) {
        snprintf(why, why_cap, "the folder is not there");
        return 0;
    }
    char path[TRASH_PATH];
    if (snprintf(path, sizeof path, "%s", dir) >= (int)sizeof path) return failed(why, why_cap, ENAMETOOLONG);
    size_t n = strlen(path);
    while (n > 1 && path[n - 1] == '/') path[--n] = '\0';
    const char *slash = strrchr(path, '/');
    return move_in(path, slash != NULL ? slash + 1 : path, home, why, why_cap);
}

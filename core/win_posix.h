/* Windows (MinGW, -std=c99): the few POSIX calls the sources use, as a header the build puts in front of every C file on
 * Windows (CMakeLists.txt, -include). The calls keep their POSIX spelling in the code; nothing here is used on macOS or Linux. */
#ifndef TNFS_WIN_POSIX_H
#define TNFS_WIN_POSIX_H
#ifdef _WIN32

#define _CRT_RAND_S   /* rand_s (game/net/net_udp.c): asked before the first <stdlib.h>, which is the one below */
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* <io.h> and <sys/stat.h> (which includes it) are left out: <io.h> declares read, write, dup and tell, which the sources use as names of their own.
 * The macros below only need `stat` where they are used. */
int _mkdir(const char *path);
#define mkdir(path, ...) _mkdir(path)         /* the mode has no meaning here; variadic so that <direct.h>'s own one-argument declaration still reads */
#define lstat(path, st) stat(path, st)        /* no links to tell from their targets. NOT for sizes: stat is the 32-bit pair here (EOVERFLOW from 2 GiB); use tnfs_stat in core/file_stat64.h */
#ifndef S_ISLNK
#define S_ISLNK(m) 0
#endif

static inline int setenv(const char *name, const char *value, int overwrite)
{
    if (!overwrite && getenv(name) != NULL) return 0;
    return _putenv_s(name, value);
}

static inline int unsetenv(const char *name) { return _putenv_s(name, ""); }   /* an empty value removes the variable */

/* the XXXXXX become random characters and the folder is made; NULL when it cannot be */
static inline char *mkdtemp(char *path)
{
    static const char SET[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    const size_t n = strlen(path);
    if (n < 6 || strcmp(path + n - 6, "XXXXXX") != 0) return errno = EINVAL, (char *)NULL;
    for (int tries = 0; tries < 100; tries++) {
        for (int i = 0; i < 6; i++) {
            unsigned int r;
            if (rand_s(&r) != 0) return NULL;
            path[n - 6 + i] = SET[r % (sizeof SET - 1)];
        }
        if (_mkdir(path) == 0) return path;
        if (errno != EEXIST) return NULL;
    }
    return NULL;
}

static inline int symlink(const char *target, const char *link) { (void)target; (void)link; errno = ENOSYS; return -1; }   /* no links */
static inline int geteuid(void) { return 1000; }   /* never root */

static inline char *realpath(const char *path, char *resolved) { return _fullpath(resolved, path, resolved != NULL ? PATH_MAX : 0); }

static inline char *strndup(const char *s, size_t n)
{
    size_t len = 0;
    while (len < n && s[len] != '\0') len++;
    char *copy = (char *)malloc(len + 1);
    if (copy != NULL) memcpy(copy, s, len), copy[len] = '\0';
    return copy;
}

static inline void *memmem(const void *hay, size_t hn, const void *needle, size_t nn)
{
    if (nn == 0) return (void *)hay;
    for (size_t i = 0; hn >= nn && i + nn <= hn; i++)
        if (memcmp((const char *)hay + i, needle, nn) == 0) return (char *)hay + i;
    return NULL;
}

#endif
#endif

/* port: the builds of NFS_WIN.EXE the port reads besides the manifest's (the PC SE of 1996-06-17, data_manifest.c, code delta 0). Each is known by size and SHA-256 and by
 * how far the constants that live in the exe's code are from the manifest's build: the tables in the data sections are at the same addresses. The files are never in the
 * repository: only their digests. */
#ifndef TNFS_EXE_BUILDS_H
#define TNFS_EXE_BUILDS_H

typedef struct {
    const char *name;
    long size;
    const char *sha256;   /* 64 lower-case hex digits */
    int code_delta;       /* added to the addresses of the menu's seven constants (exe_tables_menu.c) */
} ExeBuild;

extern const ExeBuild EXE_BUILDS[];
extern const int EXE_BUILD_COUNT;

/* The build of that size and digest, or NULL. */
const ExeBuild *exe_build_find(long size, const char *sha256);

#endif

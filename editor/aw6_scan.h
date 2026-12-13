/* port: the player's Action Ware 6 folder, its tracks1/ and tracks2/: one folder an entry, with its TRI files, the CD track each is made over and its README.
 * Nothing of the disc is kept: aw6_manifest.c only names the TRI files by their SHA-256. */
#ifndef TNFS_EDITOR_AW6_SCAN_H
#define TNFS_EDITOR_AW6_SCAN_H

#include <stddef.h>

enum { AW6_TRIS_MAX = 8, AW6_NAME_MAX = 64, AW6_TITLE_MAX = 96, AW6_AUTHOR_MAX = 64, AW6_README_MAX = 64 * 1024 };

/* a row of the manifest: a TRI of the disc; "" for what is not known */
typedef struct {
    const char *sha256;                  /* 64 lower-case hex digits */
    const char *title, *author, *base;   /* base: the CD track it is made over, "AL1" .. "TR7" */
} Aw6Known;

extern const Aw6Known AW6_MANIFEST[];    /* sorted by sha256 */
extern const int AW6_MANIFEST_COUNT;

typedef struct {
    char file[AW6_NAME_MAX];   /* as on disk */
    char base[4];              /* the manifest's, else from the file's name ("tr3.tri"), else "" */
    char sha256[65];           /* "" when the scan was asked not to hash */
    const Aw6Known *known;     /* NULL: not in the manifest */
} Aw6Tri;

typedef struct {
    char folder[AW6_NAME_MAX * 2];   /* "tracks1/t03", as on disk */
    Aw6Tri tri[AW6_TRIS_MAX];        /* by name */
    int tri_count;
    char readme[AW6_NAME_MAX];       /* the file of the entry that is its README, "" for none */
    char title[AW6_TITLE_MAX];       /* the manifest's, else the README's first line, else the folder's name */
    char author[AW6_AUTHOR_MAX];     /* the manifest's, else "Unknown author, Action Ware 6 (1996)" */
} Aw6Entry;

typedef struct {
    Aw6Entry *entry;   /* by folder */
    int count;
} Aw6Scan;

/* The entries of `root` (a folder with no TRI is none). `hash`: read every TRI for its SHA-256 and look it up (not for every frame). 1 with `out` (aw6_scan_free),
 * 0 with `why`: no tracks1 nor tracks2 folder, or out of memory. */
int aw6_scan(const char *root, const Aw6Known *manifest, int manifest_count, int hash, Aw6Scan *out, char *why, size_t why_cap);
void aw6_scan_free(Aw6Scan *scan);

/* The README of an entry as UTF-8 (the disc's are code page 437), malloc'd; NULL when it has none or it cannot be read. */
char *aw6_readme(const char *root, const Aw6Entry *entry);

#endif

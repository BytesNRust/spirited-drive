/* The catalogue's index.txt (docs/modding/catalogue.md): the mods the Manager offers to download. Lines `key=value` (spaces round both
 * trimmed, CR LF or LF), blank lines and lines starting with '#'. A header (format=, serial=, date=), then one `[entry]` section per mod
 * and one `[withdrawn]` section per piece taken down. A key the reader does not know is left for a later version; a key it knows twice, an unknown
 * section and any bad value refuse the whole file. The file is checked against its signature (catalogue_sig.h) before it is read, but the
 * reader still trusts nothing in it. */
#ifndef TNFS_CATALOGUE_INDEX_H
#define TNFS_CATALOGUE_INDEX_H

#include "formats/mod_ini.h"

#include <stddef.h>
#include <stdint.h>

enum {
    CATALOGUE_FORMAT = 1,                   /* format= of the index this build reads */
    CATALOGUE_MAX_SIZE = 1 << 20,           /* index.txt */
    CATALOGUE_ENTRIES_MAX = 2000,
    CATALOGUE_WITHDRAWN_MAX = 500,
    CATALOGUE_THUMB_MAX = 256 << 10,        /* a thumbnail's bytes */
    CATALOGUE_THUMB_SIDE_MAX = 512,         /* and its pixels, each way: a PNG */
    CATALOGUE_LICENCE_MAX = 32,
    CATALOGUE_URL_MAX = 200,
    CATALOGUE_ADDRESS_MAX = 160,            /* the releases address, which leaves room for <tag>/<file> */
    CATALOGUE_REASON_MAX = 200,
    CATALOGUE_DATE_LEN = 10                 /* YYYY-MM-DD */
};

typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    char name[MOD_INI_NAME_MAX + 1];
    int type;                               /* MOD_TYPE_* */
    char version[MOD_INI_VERSION_MAX + 1];
    int format;                             /* the zip's format=; above MOD_FORMAT_MAX it needs a newer game */
    char author[MOD_INI_AUTHOR_MAX + 1];
    char licence[CATALOGUE_LICENCE_MAX + 1];
    char description[MOD_INI_DESCRIPTION_MAX + 1];   /* "" when not given */
    int requires_cd;
    char url[CATALOGUE_URL_MAX + 1];
    uint32_t size;                          /* the zip's bytes */
    uint8_t sha256[32];
    char thumb_url[CATALOGUE_URL_MAX + 1];  /* "" when there is no thumbnail */
    uint32_t thumb_size;
    uint8_t thumb_sha256[32];
} CatalogueEntry;

typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    uint8_t sha256[32];                     /* the zip taken down */
    char reason[CATALOGUE_REASON_MAX + 1];
} CatalogueWithdrawn;

typedef struct {
    uint64_t serial;                        /* grows by one at each publish */
    char date[CATALOGUE_DATE_LEN + 1];
    CatalogueEntry *entry;
    size_t entries;
    CatalogueWithdrawn *withdrawn;
    size_t withdrawals;
} Catalogue;

/* The catalogue's address is not built in (our API gives it, launcher/catalogue_get.h): 1 when `address` is exactly
 * https://github.com/<owner>/<repository>/releases/download/, the two names of A-Z a-z 0-9 '.' '_' '-'. */
int catalogue_address_ok(const char *address);
/* the "url" of the API's answer {"url":"..."}: 1 and `out` filled when it is such an address and fits, else 0 and `out` empty */
int catalogue_address_parse(const char *json, char *out, size_t cap);

/* 1 and `out` filled (catalogue_free it); 0 with the reason in `why` and nothing to free. Every URL starts with `address` and then holds exactly
 * <release tag>/<file name>; with a NULL address, any repository's releases (to read the serial of an index cached before a move). */
int catalogue_parse(const uint8_t *data, size_t size, const char *address, Catalogue *out, char *why, size_t why_cap);
void catalogue_free(Catalogue *c);

#endif

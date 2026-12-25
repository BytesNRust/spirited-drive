/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's downloads from the catalogue (core/catalogue): the system's curl run with an argument vector (no shell), https only, its output
 * written by us up to a cap, into <player>/mods/.downloads/. Where the catalogue is, our API says (GET <UPDATE_API_BASE>/catalogue: a GitHub
 * releases address, nothing else; the request carries nothing about the player). The signed index last read is kept as <player>/catalogue.cache
 * and its address as <player>/catalogue.address, so the page works with no network and with the API down; the cached serial refuses an older
 * index. Every call blocks (the page runs them on a thread). */
#ifndef TNFS_MANAGER_CATALOGUE_GET_H
#define TNFS_MANAGER_CATALOGUE_GET_H

#include <stddef.h>
#include <stdint.h>

#include <SDL3/SDL_atomic.h>

#include "catalogue/catalogue_index.h"
#include "catalogue/catalogue_sig.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *player;                          /* the player folder */
    const uint8_t (*keys)[CATALOGUE_KEY_SIZE];   /* catalogue_public_keys */
    int key_count;
    const char *base;                            /* TNFS_CATALOGUE_TEST builds only: the API's and the download URLs' own server, over http; else ignored */
    int seconds;                                 /* a transfer's time cap; 0: 30 for the index, 900 for a file */
    SDL_AtomicInt *stop;                         /* once it is not 0, what downloads gives up at once (the window closes); NULL: nothing stops it */
} CatalogueSource;

enum { CATALOGUE_CURL_ARGS = 24 };

typedef struct {
    const char *argv[CATALOGUE_CURL_ARGS];   /* NULL at the end */
    char curl[300], url[CATALOGUE_URL_MAX + 256], size[16], time[16];
} CatalogueCurl;

/* the command that downloads `url` (to stdout), at most `max` bytes and `seconds`; 1, or 0 when there is no curl or `url` is not of the catalogue
 * at `address` (catalogue_address_ok) */
int catalogue_get_args(const CatalogueSource *s, const char *address, const char *url, uint32_t max, int seconds, CatalogueCurl *out);
/* the command that asks our API for the address */
int catalogue_get_address_args(const CatalogueSource *s, int seconds, CatalogueCurl *out);

/* the address our API gives now, asked for at most a few seconds: 1 and `out`, or 0 and "". Nothing is kept. */
int catalogue_get_address(const CatalogueSource *s, char out[CATALOGUE_ADDRESS_MAX + 1]);

/* The address asked of the API (else the one kept), then index.txt and index.sig downloaded, checked (signature, format, serial not below the cached one) and cached: 1 and `out` (catalogue_free it);
 * 0 with the reason in `why`, the cache untouched. */
int catalogue_get_fetch(const CatalogueSource *s, Catalogue *out, char *why, size_t why_cap);
/* the cached index, checked again: 1 and `out`, or 0 with the reason */
int catalogue_get_cached(const CatalogueSource *s, Catalogue *out, char *why, size_t why_cap);

/* The name `path` is written under before it takes its own, into `out`: one for this process and call, so two Managers on the same
 * player folder write no file of each other's. 1 when it fits. */
int catalogue_get_part(const char *path, char *out, size_t cap);

/* The file at `url` (an entry's zip or thumbnail, under the address kept) of exactly `size` bytes and `sha256`, in mods/.downloads/: 1 and its path in `path` (the caller
 * deletes it), or 0 with the reason and nothing left. */
int catalogue_get_file(const CatalogueSource *s, const char *url, uint32_t size, const uint8_t sha256[32], char *path, size_t path_cap,
                       char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif

#endif

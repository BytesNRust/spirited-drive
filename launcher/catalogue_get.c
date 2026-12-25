/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See catalogue_get.h. */
#include "catalogue_get.h"

#include "formats/sha256.h"
#include "update/update_check.h"

#include <SDL3/SDL.h>

#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#ifdef TNFS_CATALOGUE_TEST
#define PROTOCOL "=http"   /* the tests' own server on 127.0.0.1 */
#else
#define PROTOCOL "=https"
#endif

enum { PATH_CAP = 1100, ADDRESS_SECONDS = 5, INDEX_SECONDS = 30, FILE_SECONDS = 900, GRACE_SECONDS = 5, PART_SECONDS = 24 * 3600, ANSWER_MAX = 4096,
       CURL_TOO_LARGE = 63 /* --max-filesize */ };

static void say(char *why, size_t cap, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(3);
static void say(char *why, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    (void)SDL_vsnprintf(why, cap, fmt, ap);
    va_end(ap);
}

/* the curl that downloads out->url */
static int command(uint32_t max, int seconds, CatalogueCurl *out)
{
#ifdef _WIN32
    char dir[MAX_PATH];
    const UINT n = GetSystemDirectoryA(dir, sizeof dir);   /* the system's curl, never one beside the program */
    if (n == 0 || n >= sizeof dir) return 0;
    if ((size_t)SDL_snprintf(out->curl, sizeof out->curl, "%s\\%s", dir, UPDATE_CURL) >= sizeof out->curl) return 0;
#else
    SDL_strlcpy(out->curl, UPDATE_CURL, sizeof out->curl);
#endif
    SDL_snprintf(out->size, sizeof out->size, "%u", (unsigned)max);
    SDL_snprintf(out->time, sizeof out->time, "%d", seconds);
    /* HTTP/1.1: over HTTP/2 macOS's curl 8.7.1 ends a 404 under -f with 56 (a receive error), not 22 (an HTTP error), and the reason shown is wrong. */
    /* -q first: no .curlrc of the player's. A release asset answers with a redirect, followed over the same protocol only. */
    const char *const argv[] = { out->curl, "-q", "-s", "-f", "--http1.1", "-L", "--max-redirs", "5", "--proto", PROTOCOL, "--proto-redir", PROTOCOL,
#ifdef TNFS_CATALOGUE_TEST
                                 "--noproxy", "*",
#endif
                                 "--max-filesize", out->size, "--max-time", out->time, "-A", UPDATE_API_NAME, out->url, NULL };
    if (SDL_arraysize(argv) > SDL_arraysize(out->argv)) return 0;
    memcpy(out->argv, argv, sizeof argv);
    return 1;
}

int catalogue_get_args(const CatalogueSource *s, const char *address, const char *url, uint32_t max, int seconds, CatalogueCurl *out)
{
    out->argv[0] = NULL;
    const size_t prefix = strlen(address);
    if (!catalogue_address_ok(address) || strncmp(url, address, prefix) != 0) return 0;
    const char *server = address;
#ifdef TNFS_CATALOGUE_TEST
    if (s->base != NULL) server = s->base;
#else
    (void)s;
#endif
    if ((size_t)SDL_snprintf(out->url, sizeof out->url, "%s%s", server, url + prefix) >= sizeof out->url) return 0;
    return command(max, seconds, out);
}

int catalogue_get_address_args(const CatalogueSource *s, int seconds, CatalogueCurl *out)
{
    out->argv[0] = NULL;
    const char *url = UPDATE_API_BASE "/catalogue";
#ifdef TNFS_CATALOGUE_TEST
    char test[sizeof out->url];
    if (s->base != NULL && (size_t)SDL_snprintf(test, sizeof test, "%sapi/catalogue", s->base) < sizeof test) url = test;
#else
    (void)s;
#endif
    if (SDL_strlcpy(out->url, url, sizeof out->url) >= sizeof out->url) return 0;
    return command(ANSWER_MAX, seconds, out);
}

static int asked_to_stop(const CatalogueSource *s) { return s->stop != NULL && SDL_GetAtomicInt(s->stop) != 0; }

/* curl's output into `part`: 1 when curl ended well and said no more than `max` bytes; `got` and `digest` of what it said */
static int run_curl(const CatalogueSource *s, const CatalogueCurl *c, uint32_t max, int seconds, const char *part, size_t *got, uint8_t digest[32],
                    char *why, size_t why_cap)
{
    if (asked_to_stop(s)) return say(why, why_cap, "the download was stopped"), 0;
    SDL_IOStream *const file = SDL_IOFromFile(part, "wb");
    if (file == NULL) return say(why, why_cap, "cannot write the download: %s", SDL_GetError()), 0;
    SDL_Process *const process = SDL_CreateProcess(c->argv, true);
    if (process == NULL) {
        SDL_CloseIO(file);
        return say(why, why_cap, "could not start curl: %s", SDL_GetError()), 0;
    }
    SDL_CloseIO(SDL_GetProcessInput(process));
    SDL_IOStream *const out = SDL_GetProcessOutput(process);
    const Uint64 deadline = SDL_GetTicks() + (Uint64)(seconds + GRACE_SECONDS) * 1000;
    Sha256 hash;
    sha256_init(&hash);
    uint8_t buf[16384];
    size_t total = 0;
    int stopped = 0, unwritten = 0;
    while (out != NULL && !stopped) {
        if (asked_to_stop(s)) {
            stopped = 1;
            break;
        }
        const size_t n = SDL_ReadIO(out, buf, sizeof buf);
        if (n > 0) {
            total += n;
            if (total > max) stopped = 1;
            else if (SDL_WriteIO(file, buf, n) != n) stopped = unwritten = 1;
            else sha256_update(&hash, buf, n);
        } else if (SDL_GetIOStatus(out) != SDL_IO_STATUS_NOT_READY) {
            break;
        } else if (SDL_GetTicks() > deadline) {
            stopped = 1;
        } else {
            SDL_Delay(5);
        }
    }
    if (stopped) SDL_KillProcess(process, true);
    int code = -1;
    SDL_WaitProcess(process, true, &code);
    SDL_DestroyProcess(process);
    const int closed = SDL_CloseIO(file);
    *got = total;
    sha256_digest(&hash, digest);
    if (unwritten || !closed) return say(why, why_cap, "cannot write the download"), 0;
    if (total > max || (!stopped && code == CURL_TOO_LARGE)) return say(why, why_cap, "the download is larger than it should be"), 0;
    if (stopped && asked_to_stop(s)) return say(why, why_cap, "the download was stopped"), 0;
    if (stopped) return say(why, why_cap, "the download took too long"), 0;
    if (code != 0) {
        char reason[112];
        update_curl_reason(code, reason, sizeof reason);
        return say(why, why_cap, "%s", reason), 0;
    }
    return 1;
}

int catalogue_get_part(const char *path, char *out, size_t cap)
{
    static SDL_AtomicInt next;
#ifdef _WIN32
    const unsigned long process = GetCurrentProcessId();
#else
    const unsigned long process = (unsigned long)getpid();
#endif
    return (size_t)SDL_snprintf(out, cap, "%s.%lu-%d.part", path, process, SDL_AddAtomicInt(&next, 1)) < cap;
}

/* the part files of `dir` a day old: no download lasts that long, a Manager that was closed left them */
static void drop_old_parts(const char *dir)
{
    int count = 0;
    char **const names = SDL_GlobDirectory(dir, "*.part", 0, &count);
    SDL_Time now = 0;
    if (names != NULL && SDL_GetCurrentTime(&now))
        for (int i = 0; i < count; i++) {
            char path[PATH_CAP];
            SDL_PathInfo info;
            if ((size_t)SDL_snprintf(path, sizeof path, "%s/%s", dir, names[i]) < sizeof path && SDL_GetPathInfo(path, &info)
                && now - info.modify_time > (SDL_Time)PART_SECONDS * SDL_NS_PER_SECOND)
                SDL_RemovePath(path);
        }
    SDL_free(names);
}

/* <player>/mods/.downloads, made; the path of `name` in it */
static int download_path(const CatalogueSource *s, const char *name, char *path, size_t cap, char *why, size_t why_cap)
{
    char dir[PATH_CAP];
    if ((size_t)SDL_snprintf(dir, sizeof dir, "%s/mods/.downloads", s->player) >= sizeof dir
        || (size_t)SDL_snprintf(path, cap, "%s/%s", dir, name) >= cap)
        return say(why, why_cap, "the player folder's path is too long"), 0;
    if (!SDL_CreateDirectory(dir)) return say(why, why_cap, "cannot make the downloads folder: %s", SDL_GetError()), 0;
    drop_old_parts(dir);
    return 1;
}

/* a part file of this download's own for `name` in mods/.downloads */
static int download_part(const CatalogueSource *s, const char *name, char *part, size_t cap, char *why, size_t why_cap)
{
    char path[PATH_CAP];
    if (!download_path(s, name, path, sizeof path, why, why_cap)) return 0;
    if (!catalogue_get_part(path, part, cap)) return say(why, why_cap, "the player folder's path is too long"), 0;
    return 1;
}

static int download(const CatalogueSource *s, const char *address, const char *url, uint32_t max, int seconds, const char *part, size_t *got,
                    uint8_t digest[32], char *why, size_t why_cap)
{
    CatalogueCurl curl;   /* two threads download at once (the page's) */
    if (!catalogue_get_args(s, address, url, max, seconds, &curl)) return say(why, why_cap, "not an address of the catalogue"), 0;
    return run_curl(s, &curl, max, seconds, part, got, digest, why, why_cap);
}

/* ---- the address ---- */

static int address_path(const CatalogueSource *s, char *path, size_t cap)
{
    return (size_t)SDL_snprintf(path, cap, "%s/catalogue.address", s->player) < cap;
}

/* the address the kept index came from; 0 and "" when there is none */
static int address_kept(const CatalogueSource *s, char out[CATALOGUE_ADDRESS_MAX + 1])
{
    char path[PATH_CAP];
    size_t size = 0;
    char *const data = address_path(s, path, sizeof path) ? SDL_LoadFile(path, &size) : NULL;
    out[0] = '\0';
    if (data != NULL && size <= CATALOGUE_ADDRESS_MAX && catalogue_address_ok(data)) SDL_strlcpy(out, data, CATALOGUE_ADDRESS_MAX + 1);
    SDL_free(data);
    return out[0] != '\0';
}

static int address_keep(const CatalogueSource *s, const char *address)
{
    char path[PATH_CAP], part[PATH_CAP];
    if (!address_path(s, path, sizeof path) || !catalogue_get_part(path, part, sizeof part)) return 0;
    const int ok = SDL_SaveFile(part, address, strlen(address)) && SDL_RenamePath(part, path);
    if (!ok) SDL_RemovePath(part);
    return ok;
}

int catalogue_get_address(const CatalogueSource *s, char out[CATALOGUE_ADDRESS_MAX + 1])
{
    char path[PATH_CAP], ignored[200];
    CatalogueCurl curl;
    const int seconds = s->seconds > 0 ? s->seconds : ADDRESS_SECONDS;
    size_t got = 0, size = 0;
    uint8_t digest[32];
    out[0] = '\0';
    if (!download_part(s, "address", path, sizeof path, ignored, sizeof ignored) || !catalogue_get_address_args(s, seconds, &curl)) return 0;
    if (run_curl(s, &curl, ANSWER_MAX, seconds, path, &got, digest, ignored, sizeof ignored)) {
        char *const answer = SDL_LoadFile(path, &size);
        if (answer != NULL) (void)catalogue_address_parse(answer, out, CATALOGUE_ADDRESS_MAX + 1);
        SDL_free(answer);
    }
    SDL_RemovePath(path);
    return out[0] != '\0';
}

int catalogue_get_file(const CatalogueSource *s, const char *url, uint32_t size, const uint8_t sha256[32], char *path, size_t path_cap,
                       char *why, size_t why_cap)
{
    char name[65], part[PATH_CAP];
    if (path_cap > 0) path[0] = '\0';
    for (int i = 0; i < 32; i++) SDL_snprintf(name + 2 * i, 3, "%02x", sha256[i]);
    if (!download_part(s, name, part, sizeof part, why, why_cap)) return 0;
    size_t got = 0;
    uint8_t digest[32];
    char address[CATALOGUE_ADDRESS_MAX + 1];
    (void)address_kept(s, address);   /* none: download() refuses the url */
    int ok = download(s, address, url, size, s->seconds > 0 ? s->seconds : FILE_SECONDS, part, &got, digest, why, why_cap);
    if (ok && (got != size || memcmp(digest, sha256, sizeof digest) != 0)) ok = 0, say(why, why_cap, "the download is not the file the catalogue lists");
    if (ok && (size_t)SDL_snprintf(path, path_cap, "%s", part) >= path_cap) ok = 0, say(why, why_cap, "cannot keep the download");
    if (!ok) {
        if (path_cap > 0) path[0] = '\0';
        SDL_RemovePath(part);
    }
    return ok;
}

/* ---- the index ---- */

/* sig then index, checked: the catalogue they give */
static int read_signed(const CatalogueSource *s, const char *address, const uint8_t *sig, const uint8_t *text, size_t size, Catalogue *out,
                       char *why, size_t why_cap)
{
    if (!catalogue_verify(text, size, sig, CATALOGUE_SIG_SIZE, s->keys, s->key_count)) return say(why, why_cap, "the catalogue could not be checked"), 0;
    return catalogue_parse(text, size, address, out, why, why_cap);
}

static int cache_path(const CatalogueSource *s, char *path, size_t cap)
{
    return (size_t)SDL_snprintf(path, cap, "%s/catalogue.cache", s->player) < cap;
}

/* the cached index, read against `address` (NULL: whatever repository it came from, for its serial) */
static int cached_read(const CatalogueSource *s, const char *address, Catalogue *out, char *why, size_t why_cap)
{
    char path[PATH_CAP];
    size_t size = 0;
    uint8_t *const data = cache_path(s, path, sizeof path) ? SDL_LoadFile(path, &size) : NULL;
    int ok = 0;
    if (data == NULL || size <= CATALOGUE_SIG_SIZE || size > CATALOGUE_SIG_SIZE + CATALOGUE_MAX_SIZE)
        say(why, why_cap, "no catalogue has been read yet");
    else
        ok = read_signed(s, address, data, data + CATALOGUE_SIG_SIZE, size - CATALOGUE_SIG_SIZE, out, why, why_cap);
    SDL_free(data);
    return ok;
}

int catalogue_get_cached(const CatalogueSource *s, Catalogue *out, char *why, size_t why_cap)
{
    char address[CATALOGUE_ADDRESS_MAX + 1];
    if (!address_kept(s, address)) return say(why, why_cap, "no catalogue has been read yet"), 0;
    return cached_read(s, address, out, why, why_cap);
}

/* one file (sig + index), replaced whole: the pair never gets out of step */
static int cache_keep(const CatalogueSource *s, const uint8_t *sig, const uint8_t *text, size_t size)
{
    char path[PATH_CAP], part[PATH_CAP];
    if (!cache_path(s, path, sizeof path) || !catalogue_get_part(path, part, sizeof part)) return 0;
    SDL_IOStream *const file = SDL_IOFromFile(part, "wb");
    if (file == NULL) return 0;
    int ok = SDL_WriteIO(file, sig, CATALOGUE_SIG_SIZE) == CATALOGUE_SIG_SIZE && SDL_WriteIO(file, text, size) == size;
    ok = SDL_CloseIO(file) && ok;
    ok = ok && SDL_RenamePath(part, path);
    if (!ok) SDL_RemovePath(part);
    return ok;
}

int catalogue_get_fetch(const CatalogueSource *s, Catalogue *out, char *why, size_t why_cap)
{
    char text_path[PATH_CAP], sig_path[PATH_CAP];
    if (!download_part(s, "index.txt", text_path, sizeof text_path, why, why_cap)
        || !download_part(s, "index.sig", sig_path, sizeof sig_path, why, why_cap))
        return 0;
    char address[CATALOGUE_ADDRESS_MAX + 1], text_url[CATALOGUE_URL_MAX + 1], sig_url[CATALOGUE_URL_MAX + 1];
    if (!catalogue_get_address(s, address) && !address_kept(s, address)) return say(why, why_cap, "the catalogue's address is not known yet"), 0;
    SDL_snprintf(text_url, sizeof text_url, "%sindex/index.txt", address);
    SDL_snprintf(sig_url, sizeof sig_url, "%sindex/index.sig", address);
    const int seconds = s->seconds > 0 ? s->seconds : INDEX_SECONDS;
    size_t got = 0, size = 0, sig_size = 0;
    uint8_t digest[32];
    uint8_t *text = NULL, *sig = NULL;
    int ok = download(s, address, text_url, CATALOGUE_MAX_SIZE, seconds, text_path, &got, digest, why, why_cap)
             && download(s, address, sig_url, CATALOGUE_SIG_SIZE, seconds, sig_path, &got, digest, why, why_cap);
    if (ok) {
        text = SDL_LoadFile(text_path, &size);
        sig = SDL_LoadFile(sig_path, &sig_size);
        if (text == NULL || sig == NULL || sig_size != CATALOGUE_SIG_SIZE) ok = 0, say(why, why_cap, "the catalogue could not be checked");
    }
    ok = ok && read_signed(s, address, sig, text, size, out, why, why_cap);
    if (ok) {
        Catalogue seen;
        char ignored[200];
        if (cached_read(s, NULL, &seen, ignored, sizeof ignored)) {
            if (out->serial < seen.serial) ok = 0, say(why, why_cap, "the catalogue offered is older than the one seen before");
            catalogue_free(&seen);
        }
        if (ok && (!cache_keep(s, sig, text, size) || !address_keep(s, address))) ok = 0, say(why, why_cap, "cannot keep the catalogue");
        if (!ok) catalogue_free(out);
    }
    SDL_free(text);
    SDL_free(sig);
    SDL_RemovePath(text_path);
    SDL_RemovePath(sig_path);
    return ok;
}

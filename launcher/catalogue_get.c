/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See catalogue_get.h. */
#include "catalogue_get.h"

#include "formats/sha256.h"
#include "update/update_check.h"

#include <SDL3/SDL.h>

#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#ifdef TNFS_CATALOGUE_TEST
#define PROTOCOL "=http"   /* the tests' own server on 127.0.0.1 */
#else
#define PROTOCOL "=https"
#endif

enum { PATH_CAP = 1100, INDEX_SECONDS = 30, FILE_SECONDS = 900, GRACE_SECONDS = 5 };

static void say(char *why, size_t cap, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(3);
static void say(char *why, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    (void)SDL_vsnprintf(why, cap, fmt, ap);
    va_end(ap);
}

int catalogue_get_args(const CatalogueSource *s, const char *url, uint32_t max, int seconds, CatalogueCurl *out)
{
    const size_t prefix = strlen(CATALOGUE_URL_PREFIX);
    out->argv[0] = NULL;
    if (strncmp(url, CATALOGUE_URL_PREFIX, prefix) != 0) return 0;
#ifdef TNFS_CATALOGUE_TEST
    const char *const server = s->base != NULL ? s->base : CATALOGUE_URL_PREFIX;
#else
    (void)s;
    const char *const server = CATALOGUE_URL_PREFIX;
#endif
    if ((size_t)SDL_snprintf(out->url, sizeof out->url, "%s%s", server, url + prefix) >= sizeof out->url) return 0;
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
    /* -q first: no .curlrc of the player's. A release asset answers with a redirect, followed over the same protocol only. */
    const char *const argv[] = { out->curl, "-q", "-s", "-f", "-L", "--max-redirs", "5", "--proto", PROTOCOL, "--proto-redir", PROTOCOL,
#ifdef TNFS_CATALOGUE_TEST
                                 "--noproxy", "*",
#endif
                                 "--max-filesize", out->size, "--max-time", out->time, "-A", UPDATE_API_NAME, out->url, NULL };
    if (SDL_arraysize(argv) > SDL_arraysize(out->argv)) return 0;
    memcpy(out->argv, argv, sizeof argv);
    return 1;
}

/* curl's output into `part`: 1 when curl ended well and said no more than `max` bytes; `got` and `digest` of what it said */
static int run_curl(const CatalogueCurl *c, uint32_t max, int seconds, const char *part, size_t *got, uint8_t digest[32], char *why, size_t why_cap)
{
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
    if (total > max) return say(why, why_cap, "the download is larger than it should be"), 0;
    if (stopped) return say(why, why_cap, "the download took too long"), 0;
    if (code != 0) {
        char reason[112];
        update_curl_reason(code, reason, sizeof reason);
        return say(why, why_cap, "%s", reason), 0;
    }
    return 1;
}

/* <player>/mods/.downloads, made; the path of `name` in it */
static int download_path(const CatalogueSource *s, const char *name, char *path, size_t cap, char *why, size_t why_cap)
{
    char dir[PATH_CAP];
    if ((size_t)SDL_snprintf(dir, sizeof dir, "%s/mods/.downloads", s->player) >= sizeof dir
        || (size_t)SDL_snprintf(path, cap, "%s/%s", dir, name) >= cap)
        return say(why, why_cap, "the player folder's path is too long"), 0;
    if (!SDL_CreateDirectory(dir)) return say(why, why_cap, "cannot make the downloads folder: %s", SDL_GetError()), 0;
    return 1;
}

static int download(const CatalogueSource *s, const char *url, uint32_t max, int seconds, const char *part, size_t *got, uint8_t digest[32],
                    char *why, size_t why_cap)
{
    CatalogueCurl curl;   /* two threads download at once (the page's) */
    if (!catalogue_get_args(s, url, max, seconds, &curl)) return say(why, why_cap, "not an address of the catalogue"), 0;
    return run_curl(&curl, max, seconds, part, got, digest, why, why_cap);
}

int catalogue_get_file(const CatalogueSource *s, const char *url, uint32_t size, const uint8_t sha256[32], char *path, size_t path_cap,
                       char *why, size_t why_cap)
{
    char name[65], part[PATH_CAP], done[PATH_CAP];
    if (path_cap > 0) path[0] = '\0';
    for (int i = 0; i < 32; i++) SDL_snprintf(name + 2 * i, 3, "%02x", sha256[i]);
    if (!download_path(s, name, done, sizeof done, why, why_cap)) return 0;
    if ((size_t)SDL_snprintf(part, sizeof part, "%s.part", done) >= sizeof part) return say(why, why_cap, "the player folder's path is too long"), 0;
    size_t got = 0;
    uint8_t digest[32];
    int ok = download(s, url, size, s->seconds > 0 ? s->seconds : FILE_SECONDS, part, &got, digest, why, why_cap);
    if (ok && (got != size || memcmp(digest, sha256, sizeof digest) != 0)) ok = 0, say(why, why_cap, "the download is not the file the catalogue lists");
    if (ok && ((size_t)SDL_snprintf(path, path_cap, "%s", done) >= path_cap || !SDL_RenamePath(part, done)))
        ok = 0, say(why, why_cap, "cannot keep the download");
    if (!ok) {
        if (path_cap > 0) path[0] = '\0';
        SDL_RemovePath(part);
    }
    return ok;
}

/* ---- the index ---- */

/* sig then index, checked: the catalogue they give */
static int read_signed(const CatalogueSource *s, const uint8_t *sig, const uint8_t *text, size_t size, Catalogue *out, char *why, size_t why_cap)
{
    if (!catalogue_verify(text, size, sig, CATALOGUE_SIG_SIZE, s->keys, s->key_count)) return say(why, why_cap, "the catalogue could not be checked"), 0;
    return catalogue_parse(text, size, out, why, why_cap);
}

static int cache_path(const CatalogueSource *s, const char *suffix, char *path, size_t cap)
{
    return (size_t)SDL_snprintf(path, cap, "%s/catalogue.cache%s", s->player, suffix) < cap;
}

int catalogue_get_cached(const CatalogueSource *s, Catalogue *out, char *why, size_t why_cap)
{
    char path[PATH_CAP];
    size_t size = 0;
    uint8_t *const data = cache_path(s, "", path, sizeof path) ? SDL_LoadFile(path, &size) : NULL;
    int ok = 0;
    if (data == NULL || size <= CATALOGUE_SIG_SIZE || size > CATALOGUE_SIG_SIZE + CATALOGUE_MAX_SIZE)
        say(why, why_cap, "no catalogue has been read yet");
    else
        ok = read_signed(s, data, data + CATALOGUE_SIG_SIZE, size - CATALOGUE_SIG_SIZE, out, why, why_cap);
    SDL_free(data);
    return ok;
}

/* one file (sig + index), replaced whole: the pair never gets out of step */
static int cache_keep(const CatalogueSource *s, const uint8_t *sig, const uint8_t *text, size_t size)
{
    char path[PATH_CAP], part[PATH_CAP];
    if (!cache_path(s, "", path, sizeof path) || !cache_path(s, ".part", part, sizeof part)) return 0;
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
    if (!download_path(s, "index.txt", text_path, sizeof text_path, why, why_cap)
        || !download_path(s, "index.sig", sig_path, sizeof sig_path, why, why_cap))
        return 0;
    const int seconds = s->seconds > 0 ? s->seconds : INDEX_SECONDS;
    size_t got = 0, size = 0, sig_size = 0;
    uint8_t digest[32];
    uint8_t *text = NULL, *sig = NULL;
    int ok = download(s, CATALOGUE_URL_PREFIX "index/index.txt", CATALOGUE_MAX_SIZE, seconds, text_path, &got, digest, why, why_cap)
             && download(s, CATALOGUE_URL_PREFIX "index/index.sig", CATALOGUE_SIG_SIZE, seconds, sig_path, &got, digest, why, why_cap);
    if (ok) {
        text = SDL_LoadFile(text_path, &size);
        sig = SDL_LoadFile(sig_path, &sig_size);
        if (text == NULL || sig == NULL || sig_size != CATALOGUE_SIG_SIZE) ok = 0, say(why, why_cap, "the catalogue could not be checked");
    }
    ok = ok && read_signed(s, sig, text, size, out, why, why_cap);
    if (ok) {
        Catalogue seen;
        char ignored[200];
        if (catalogue_get_cached(s, &seen, ignored, sizeof ignored)) {
            if (out->serial < seen.serial) ok = 0, say(why, why_cap, "the catalogue offered is older than the one seen before");
            catalogue_free(&seen);
        }
        if (ok && !cache_keep(s, sig, text, size)) ok = 0, say(why, why_cap, "cannot keep the catalogue");
        if (!ok) catalogue_free(out);
    }
    SDL_free(text);
    SDL_free(sig);
    SDL_RemovePath(text_path);
    SDL_RemovePath(sig_path);
    return ok;
}

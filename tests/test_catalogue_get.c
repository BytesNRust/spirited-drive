/* launcher/catalogue_get.h against a server of tests/catalogue_get.py's own on 127.0.0.1, serving <serve>: this program writes the signed
 * index and the files there with a key of its own.
 *
 *   test_catalogue_get BASE SERVE PLAYER      (built with TNFS_CATALOGUE_TEST)
 *   test_catalogue_get                        (built without: the release's command line is https to the catalogue and nothing else) */
#include "catalogue_get.h"
#include "formats/sha256.h"
#include "monocypher-ed25519.h"
#include "test.h"

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <time.h>
#ifdef _WIN32
#include <sys/utime.h>
#else
#include <utime.h>
#endif

#define ADDRESS "https://github.com/SomeOrg/some-catalogue/releases/download/"
#define MOVED "https://github.com/OtherOrg/moved-catalogue/releases/download/"

static uint8_t secret[64], pub[2][CATALOGUE_KEY_SIZE];

static void arg_checks(void)
{
    CatalogueSource s = { "p", (const uint8_t (*)[CATALOGUE_KEY_SIZE])pub, 1, "http://127.0.0.1:1/", 0, NULL };
    static CatalogueCurl c;
    CHECK(catalogue_get_args(&s, ADDRESS, ADDRESS "t/f.zip", 100, 7, &c));
    int proto = 0, redir = 0, q_first = 0, size = 0, time = 0, http1 = 0, last = 0;
    for (int i = 0; c.argv[i] != NULL; i++) {
        if (strcmp(c.argv[i], "--proto") == 0) proto = strcmp(c.argv[i + 1], "=https") == 0;
        if (strcmp(c.argv[i], "--proto-redir") == 0) redir = strcmp(c.argv[i + 1], "=https") == 0;
        if (i == 1) q_first = strcmp(c.argv[i], "-q") == 0;
        if (strcmp(c.argv[i], "--max-filesize") == 0) size = strcmp(c.argv[i + 1], "100") == 0;
        if (strcmp(c.argv[i], "--max-time") == 0) time = strcmp(c.argv[i + 1], "7") == 0;
        if (strcmp(c.argv[i], "--http1.1") == 0) http1 = 1;
        last = i;
    }
#ifdef TNFS_CATALOGUE_TEST
    (void)proto, (void)redir;
    CHECK(strcmp(c.argv[last], "http://127.0.0.1:1/t/f.zip") == 0);
#else
    CHECK(proto && redir);   /* a release build knows no other server and no http, whatever the source says */
    CHECK(strcmp(c.argv[last], ADDRESS "t/f.zip") == 0);
#endif
    CHECK(q_first && size && time);
    CHECK(http1);   /* over HTTP/2 macOS's curl ends a 404 with 56, not 22, and the page would not say it is the server's answer */
    CHECK(!catalogue_get_args(&s, ADDRESS, "https://example.com/f.zip", 100, 7, &c));   /* not the catalogue's */
    CHECK(!catalogue_get_args(&s, ADDRESS, "file:///etc/passwd", 100, 7, &c));
    CHECK(!catalogue_get_args(&s, ADDRESS, MOVED "t/f.zip", 100, 7, &c));
    CHECK(!catalogue_get_args(&s, "https://example.com/", "https://example.com/f.zip", 100, 7, &c));   /* no address of ours */
    CHECK(!catalogue_get_args(&s, "", ADDRESS "t/f.zip", 100, 7, &c));

    /* the request for the address: our API, https, nothing about the player in it */
    CHECK(catalogue_get_address_args(&s, 7, &c));
    int end = 0;
    while (c.argv[end + 1] != NULL) end++;
#ifdef TNFS_CATALOGUE_TEST
    CHECK(strcmp(c.argv[end], "http://127.0.0.1:1/api/catalogue") == 0);
#else
    CHECK(strcmp(c.argv[end], "https://api.bytesnrust.com/spirited-drive/v1/catalogue") == 0);
#endif
}

#ifdef TNFS_CATALOGUE_TEST
static const char *base, *serve, *player;

static CatalogueSource source(void)
{
    const CatalogueSource s = { player, (const uint8_t (*)[CATALOGUE_KEY_SIZE])pub, 1, base, 2, NULL };
    return s;
}

static void put(const char *name, const void *data, size_t size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", serve, name);
    CHECK(SDL_SaveFile(path, data, size));
}

/* index.txt with `serial` and one entry whose zip is `zip` (size and sha256 of it), and its signature; `spoil` 1 flips a byte of the signature */
static const char *at = ADDRESS;   /* the address the index published is under */

static void publish(int serial, const char *zip, int spoil)
{
    uint8_t sig[CATALOGUE_SIG_SIZE], keyid[32];
    char hex[65], text[1024];
    Sha256 h;
    sha256_init(&h);
    sha256_update(&h, zip, strlen(zip));
    sha256_hex(&h, hex);
    const int n = snprintf(text, sizeof text,
                           "format=1\nserial=%d\ndate=2026-12-13\n[entry]\nid=alpha\nname=Alpha\ntype=car\nversion=1.0\nformat=1\n"
                           "author=Someone\nlicence=CC0-1.0\nrequires_cd=no\nsize=%u\nsha256=%s\nurl=%salpha-1.0/alpha.zip\n",
                           serial, (unsigned)strlen(zip), hex, at);
    sha256_init(&h);
    sha256_update(&h, pub[0], CATALOGUE_KEY_SIZE);
    sha256_digest(&h, keyid);
    memcpy(sig, "SDS1", 4);
    memcpy(sig + 4, keyid, CATALOGUE_KEY_ID_SIZE);
    crypto_ed25519_sign(sig + 4 + CATALOGUE_KEY_ID_SIZE, secret, (const uint8_t *)text, (size_t)n);
    if (spoil) sig[CATALOGUE_SIG_SIZE - 1] ^= 1;
    put("index/index.txt", text, (size_t)n);
    put("index/index.sig", sig, sizeof sig);
}

/* what our API answers from now on; NULL: nothing (the API is down) */
static void api(const char *address)
{
    char path[1024], json[256];
    snprintf(path, sizeof path, "%s/api/catalogue", serve);
    if (address == NULL) {
        SDL_RemovePath(path);
        return;
    }
    snprintf(json, sizeof json, "{\"url\":\"%s\"}", address);
    CHECK(SDL_SaveFile(path, json, strlen(json)));
}

/* how many files (and folders) mods/.downloads holds */
static int leftovers(void)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/mods/.downloads", player);
    int count = 0;
    char **const names = SDL_GlobDirectory(path, NULL, 0, &count);
    SDL_free(names);
    return names != NULL ? count : 0;
}

static int fetch(int *serial)
{
    const CatalogueSource s = source();
    Catalogue c;
    char why[200] = "";
    const int ok = catalogue_get_fetch(&s, &c, why, sizeof why);
    if (ok) *serial = (int)c.serial, catalogue_free(&c);
    else CHECK(why[0] != '\0');
    CHECK_EQ_INT(leftovers(), 0);
    return ok;
}

static int cached(void)
{
    const CatalogueSource s = source();
    Catalogue c;
    char why[200] = "";
    if (!catalogue_get_cached(&s, &c, why, sizeof why)) return -1;
    const int serial = (int)c.serial;
    CHECK_EQ_INT(c.entries, 1);
    catalogue_free(&c);
    return serial;
}

/* what Studio asks before it opens the catalogue's form */
static void address_checks(void)
{
    const CatalogueSource s = source();
    char got[CATALOGUE_ADDRESS_MAX + 1] = "x";
    api(NULL);
    CHECK(!catalogue_get_address(&s, got) && got[0] == '\0');
    api("https://evil.example/releases/download/");
    CHECK(!catalogue_get_address(&s, got) && got[0] == '\0');
    api(ADDRESS);
    CHECK(catalogue_get_address(&s, got) && strcmp(got, ADDRESS) == 0);
    CHECK_EQ_INT(leftovers(), 0);
    api(NULL);
}

static void index_checks(void)
{
    int serial = 0;
    CHECK_EQ_INT(cached(), -1);                      /* nothing yet */
    publish(1, "zip one", 0);
    CHECK(!fetch(&serial));                          /* the API gives no address yet: nothing to ask */
    api("https://evil.example/releases/download/");
    CHECK(!fetch(&serial));                          /* nor one that is not a GitHub releases address */
    api(ADDRESS);
    char index[1024];
    snprintf(index, sizeof index, "%s/index/index.txt", serve);
    CHECK(SDL_RemovePath(index));
    CHECK(!fetch(&serial));                          /* nothing published: 404 */
    publish(5, "zip five", 0);
    CHECK(fetch(&serial));                           /* the first fetch takes any serial */
    CHECK_EQ_INT(serial, 5);
    CHECK_EQ_INT(cached(), 5);
    publish(9, "zip nine", 1);
    CHECK(!fetch(&serial));                          /* a bad signature */
    CHECK_EQ_INT(cached(), 5);
    publish(4, "zip four", 0);
    CHECK(!fetch(&serial));                          /* older than the one seen */
    CHECK_EQ_INT(cached(), 5);
    publish(5, "zip five again", 0);
    CHECK(fetch(&serial));                           /* the same serial is the same publication */
    publish(6, "zip six", 0);
    CHECK(fetch(&serial));
    CHECK_EQ_INT(cached(), 6);

    char path[1024];
    snprintf(path, sizeof path, "%s/index/index.txt", serve);
    static uint8_t big[CATALOGUE_MAX_SIZE + 10];
    memset(big, '#', sizeof big);
    CHECK(SDL_SaveFile(path, big, sizeof big));
    CHECK(!fetch(&serial));                          /* over the index's cap */
    CHECK_EQ_INT(cached(), 6);

    const char *const real = base;
    base = "http://127.0.0.1:9/";                    /* nothing listens: offline */
    CHECK(!fetch(&serial));
    CHECK_EQ_INT(cached(), 6);
    base = real;

    publish(6, "zip six", 0);
    api(NULL);
    CHECK(fetch(&serial));                           /* the API is down: the address it gave last serves */
    api("garbage");
    CHECK(fetch(&serial));

    /* the catalogue moves: the new address is taken with its first good index, and an older serial is still refused there */
    api(MOVED);
    at = MOVED;
    publish(5, "zip five", 0);
    CHECK(!fetch(&serial));
    CHECK_EQ_INT(cached(), 6);                       /* the one kept is still under the old address */
    publish(7, "zip seven", 0);
    CHECK(fetch(&serial));
    CHECK_EQ_INT(cached(), 7);
    api(ADDRESS);
    at = ADDRESS;
    publish(8, "zip eight", 0);
    CHECK(fetch(&serial));

    snprintf(path, sizeof path, "%s/catalogue.cache", player);
    CHECK(SDL_SaveFile(path, "garbage", 7));
    CHECK_EQ_INT(cached(), -1);                      /* a damaged cache is no catalogue */
    publish(8, "zip eight", 0);
    CHECK(fetch(&serial));                           /* and is replaced */
}

/* 1 when `name` downloads as `size` bytes of `content` */
static int get(const char *name, const char *content, uint32_t size)
{
    uint8_t digest[32];
    Sha256 h;
    sha256_init(&h);
    sha256_update(&h, content, strlen(content));
    sha256_digest(&h, digest);
    char url[512], path[1024] = "", why[200] = "";
    snprintf(url, sizeof url, ADDRESS "%s", name);
    const CatalogueSource s = source();
    const int ok = catalogue_get_file(&s, url, size, digest, path, sizeof path, why, sizeof why);
    if (ok) {
        size_t n = 0;
        char *const data = SDL_LoadFile(path, &n);
        CHECK(data != NULL && n == size && memcmp(data, content, n) == 0);
        SDL_free(data);
        CHECK(SDL_RemovePath(path));
    } else {
        CHECK(why[0] != '\0' && path[0] == '\0');
    }
    CHECK_EQ_INT(leftovers(), 0);
    return ok;
}

static void file_checks(void)
{
    put("tag/a.zip", "twelve bytes", 12);
    CHECK(get("tag/a.zip", "twelve bytes", 12));
    CHECK(get("redirect/a.zip", "twelve bytes", 12));    /* a release asset answers with a redirect */
    CHECK(!get("tag/a.zip", "Twelve bytes", 12));        /* another file under that name */
    CHECK(!get("tag/a.zip", "twelve bytes", 11));        /* longer than said */
    CHECK(!get("tag/a.zip", "twelve bytes", 13));        /* shorter */
    CHECK(!get("tag/missing.zip", "twelve bytes", 12));
    CHECK(!get("endless/a.zip", "twelve bytes", 12));    /* no length given and no end: stopped at the cap */
    CHECK(!get("silent/a.zip", "twelve bytes", 12));     /* a server that never answers: the time cap */
}

static int SDLCALL stop_soon(void *stop)
{
    SDL_Delay(300);
    SDL_SetAtomicInt(stop, 1);
    return 0;
}

/* the window was closed: a download that does not end is given up at once, and no other is begun */
static void stop_checks(void)
{
    const uint8_t digest[32] = { 0 };
    char path[1024] = "", why[200] = "";
    SDL_AtomicInt stop = { 0 };
    CatalogueSource s = source();
    s.seconds = 60, s.stop = &stop;
    SDL_Thread *const thread = SDL_CreateThread(stop_soon, "stop", &stop);
    const Uint64 began = SDL_GetTicks();
    CHECK(!catalogue_get_file(&s, ADDRESS "silent/a.zip", 12, digest, path, sizeof path, why, sizeof why));   /* silent for 20 s */
    CHECK(SDL_GetTicks() - began < 10000);
    CHECK(strcmp(why, "the download was stopped") == 0);
    SDL_WaitThread(thread, NULL);
    Catalogue c;
    CHECK(!catalogue_get_fetch(&s, &c, why, sizeof why));
    CHECK(strcmp(why, "the download was stopped") == 0);
    CHECK_EQ_INT(leftovers(), 0);
}

/* 1 when the file `rel` of the player's folder still holds "theirs" */
static int theirs(const char *rel)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", player, rel);
    size_t n = 0;
    char *const data = SDL_LoadFile(path, &n);
    const int same = data != NULL && n == 6 && memcmp(data, "theirs", 6) == 0;
    SDL_free(data);
    return same;
}

static void write_theirs(const char *rel, time_t age)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", player, rel);
    CHECK(SDL_SaveFile(path, "theirs", 6));
    struct utimbuf when = { time(NULL) - age, time(NULL) - age };
    CHECK_EQ_INT(utime(path, &when), 0);
}

/* another Manager on the same player folder is in the middle of its own downloads: ours write none of its files */
static void two_managers(void)
{
    uint8_t digest[32];
    Sha256 h;
    sha256_init(&h);
    sha256_update(&h, "twelve bytes", 12);
    sha256_digest(&h, digest);
    char zip_part[128] = "mods/.downloads/";
    for (int i = 0; i < 32; i++) snprintf(zip_part + strlen(zip_part), 3, "%02x", digest[i]);
    SDL_strlcat(zip_part, ".part", sizeof zip_part);
    const char *const held[] = { zip_part, "mods/.downloads/index.txt", "mods/.downloads/index.sig", "mods/.downloads/address",
                                 "catalogue.cache.part", "catalogue.address.part" };
    for (size_t i = 0; i < SDL_arraysize(held); i++) write_theirs(held[i], 0);

    put("tag/a.zip", "twelve bytes", 12);
    char path[1024] = "", why[200] = "";
    const CatalogueSource s = source();
    CHECK(catalogue_get_file(&s, ADDRESS "tag/a.zip", 12, digest, path, sizeof path, why, sizeof why));
    CHECK(SDL_RemovePath(path));
    publish(10, "zip ten", 0);
    Catalogue c;
    CHECK(catalogue_get_fetch(&s, &c, why, sizeof why));
    if (c.entries > 0) catalogue_free(&c);
    for (size_t i = 0; i < SDL_arraysize(held); i++) CHECK(theirs(held[i]));
    CHECK_EQ_INT(leftovers(), 4);   /* theirs and nothing of ours */

    /* the same file asked for by both: each gets its own, and deleting one leaves the other's */
    char other[1024] = "";
    CHECK(catalogue_get_file(&s, ADDRESS "tag/a.zip", 12, digest, path, sizeof path, why, sizeof why));
    CHECK(catalogue_get_file(&s, ADDRESS "tag/a.zip", 12, digest, other, sizeof other, why, sizeof why));
    CHECK(strcmp(path, other) != 0);
    CHECK(SDL_RemovePath(path));
    CHECK(SDL_GetPathInfo(other, NULL));
    CHECK(SDL_RemovePath(other));

    /* a part file a day old is nobody's: a Manager that was closed left it */
    write_theirs("mods/.downloads/old.part", 2 * 24 * 3600);
    CHECK(catalogue_get_file(&s, ADDRESS "tag/a.zip", 12, digest, path, sizeof path, why, sizeof why));
    CHECK(SDL_RemovePath(path));
    CHECK(!theirs("mods/.downloads/old.part"));
    CHECK(theirs(zip_part));
}
#endif

int main(int argc, char **argv)
{
    uint8_t seed[32];
    memset(seed, 7, sizeof seed);
    crypto_ed25519_key_pair(secret, pub[0], seed);
    arg_checks();
#ifdef TNFS_CATALOGUE_TEST
    CHECK_EQ_INT(argc, 4);
    if (argc != 4) return TEST_REPORT();
    base = argv[1], serve = argv[2], player = argv[3];
    address_checks();
    index_checks();
    file_checks();
    stop_checks();
    two_managers();
#else
    (void)argc, (void)argv;
#endif
    return TEST_REPORT();
}

/* core/catalogue/catalogue_index.h: the reader of the catalogue's index.txt */
#include "catalogue/catalogue_index.h"
#include "test.h"

#include <stdlib.h>

#define BASE "https://github.com/SomeOrg/some-catalogue/releases/download/"
#define SHA "0101010101010101010101010101010101010101010101010101010101010101"

#define HEADER "format=1\nserial=3\ndate=2027-01-05\n"
#define ENTRY_HEAD "[entry]\nid=coastal\nname=Coastal\ntype=track\nversion=1.0\nauthor=me\nlicence=CC0-1.0\n"
#define ENTRY_FILE "url=" BASE "v1/coastal.zip\nsize=100\nsha256=" SHA "\n"
#define ENTRY ENTRY_HEAD ENTRY_FILE

static char why[200];

static int parse(const char *text, Catalogue *c) { return catalogue_parse((const uint8_t *)text, strlen(text), BASE, c, why, sizeof why); }

/* refused, and nothing left to free */
static int refused(const char *text)
{
    Catalogue c;
    why[0] = '\0';
    const int ok = parse(text, &c);
    if (ok) catalogue_free(&c);
    return !ok && why[0] != '\0';
}

static int accepted(const char *text)
{
    Catalogue c;
    const int ok = parse(text, &c);
    if (ok) catalogue_free(&c);
    else fprintf(stderr, "refused: %s\n", why);
    return ok;
}

static void test_fields(void)
{
    Catalogue c;
    CHECK(parse(HEADER ENTRY "description=Long road\nformat=2\nrequires_cd=yes\nthumb_url=" BASE "v1/coastal.png\nthumb_size=20\nthumb_sha256=" SHA "\n"
                "[withdrawn]\nid=old\nsha256=" SHA "\nreason=taken down\n", &c));
    if (test_failures) return;
    CHECK_EQ_INT(c.serial, 3);
    CHECK(strcmp(c.date, "2027-01-05") == 0);
    CHECK_EQ_INT(c.entries, 1);
    const CatalogueEntry *e = &c.entry[0];
    CHECK(strcmp(e->id, "coastal") == 0 && strcmp(e->name, "Coastal") == 0 && strcmp(e->version, "1.0") == 0);
    CHECK(strcmp(e->author, "me") == 0 && strcmp(e->licence, "CC0-1.0") == 0 && strcmp(e->description, "Long road") == 0);
    CHECK_EQ_INT(e->type, MOD_TYPE_TRACK);
    CHECK_EQ_INT(e->format, 2);
    CHECK_EQ_INT(e->requires_cd, 1);
    CHECK(strcmp(e->url, BASE "v1/coastal.zip") == 0);
    CHECK_EQ_INT(e->size, 100);
    CHECK_EQ_INT(e->sha256[0], 1);
    CHECK_EQ_INT(e->sha256[31], 1);
    CHECK(strcmp(e->thumb_url, BASE "v1/coastal.png") == 0);
    CHECK_EQ_INT(e->thumb_size, 20);
    CHECK_EQ_INT(c.withdrawals, 1);
    CHECK(strcmp(c.withdrawn[0].id, "old") == 0 && strcmp(c.withdrawn[0].reason, "taken down") == 0);
    catalogue_free(&c);
}

static void test_defaults_and_forms(void)
{
    Catalogue c;
    CHECK(parse("# comment\r\nformat=1\r\nserial=1\r\ndate=2027-01-05\r\n\r\n  [entry]  \r\n id = coastal \r\nname=Coastal\r\ntype=car\r\nversion=1\r\nauthor=me\r\n"
                "licence=CC0-1.0\r\nurl=" BASE "v1/a.zip\r\nsize=1\r\nsha256=" SHA "\r\nnew_key_of_later=x\r\n", &c));
    if (test_failures) return;
    CHECK(strcmp(c.entry[0].id, "coastal") == 0);
    CHECK_EQ_INT(c.entry[0].format, 1);
    CHECK_EQ_INT(c.entry[0].requires_cd, 0);
    CHECK(c.entry[0].description[0] == '\0' && c.entry[0].thumb_url[0] == '\0');
    CHECK_EQ_INT(c.withdrawals, 0);
    catalogue_free(&c);
    CHECK(accepted(HEADER));   /* an empty catalogue */
}

static void test_header(void)
{
    CHECK(refused(""));
    CHECK(refused("serial=3\ndate=2027-01-05\n"));                       /* no format */
    CHECK(refused("format=2\nserial=3\ndate=2027-01-05\n"));             /* a newer format */
    CHECK(refused("format=1\ndate=2027-01-05\n"));                       /* no serial */
    CHECK(refused("format=1\nserial=0\ndate=2027-01-05\n"));
    CHECK(refused("format=1\nserial=-1\ndate=2027-01-05\n"));
    CHECK(refused("format=1\nserial=3x\ndate=2027-01-05\n"));
    CHECK(refused("format=1\nserial=99999999999999999999\ndate=2027-01-05\n"));
    CHECK(refused("format=1\nserial=3\n"));                              /* no date */
    CHECK(refused("format=1\nserial=3\ndate=5 January\n"));
    CHECK(refused("format=1\nserial=3\nserial=4\ndate=2027-01-05\n"));   /* a key twice */
    CHECK(refused(HEADER "[other]\n"));
    CHECK(refused(HEADER "no equals sign\n"));
}

static void test_missing_and_repeated(void)
{
    static const char *const NEEDED[] = { "id=", "name=", "type=", "version=", "author=", "licence=", "url=", "size=", "sha256=" };
    for (size_t k = 0; k < sizeof NEEDED / sizeof NEEDED[0]; k++) {   /* every required key, left out */
        char text[2000] = HEADER;
        size_t n = strlen(text);
        for (const char *line = ENTRY; *line != '\0';) {
            const char *nl = strchr(line, '\n') + 1;
            if (strncmp(line, NEEDED[k], strlen(NEEDED[k])) != 0) n += (size_t)snprintf(text + n, sizeof text - n, "%.*s", (int)(nl - line), line);
            line = nl;
        }
        CHECK(refused(text));
    }
    CHECK(accepted(HEADER ENTRY));
    CHECK(refused(HEADER ENTRY "name=Again\n"));
    CHECK(refused(HEADER ENTRY ENTRY));   /* the same id twice */
    CHECK(refused(HEADER ENTRY "thumb_url=" BASE "v1/a.png\n"));                       /* half a thumbnail */
    CHECK(refused(HEADER ENTRY "thumb_size=2\nthumb_sha256=" SHA "\n"));
    CHECK(refused(HEADER "[withdrawn]\nid=old\nreason=x\n"));
    CHECK(refused(HEADER "[withdrawn]\nsha256=" SHA "\nreason=x\n"));
    CHECK(refused(HEADER "[withdrawn]\nid=old\nsha256=" SHA "\n"));
}

/* the header and the entry with `key`'s line replaced by `key=value`, or added at its end */
static const char *with(const char *key, const char *value)
{
    static char text[4000];
    size_t n = (size_t)snprintf(text, sizeof text, HEADER);
    int seen = 0;
    for (const char *line = ENTRY; *line != '\0';) {
        const char *nl = strchr(line, '\n') + 1;
        if (strncmp(line, key, strlen(key)) == 0 && line[strlen(key)] == '=') n += (size_t)snprintf(text + n, sizeof text - n, "%s=%s\n", key, value), seen = 1;
        else n += (size_t)snprintf(text + n, sizeof text - n, "%.*s", (int)(nl - line), line);
        line = nl;
    }
    if (!seen) snprintf(text + n, sizeof text - n, "%s=%s\n", key, value);
    return text;
}

static int entry_with(const char *key, const char *value) { return accepted(with(key, value)); }
static int entry_refuses(const char *key, const char *value) { return refused(with(key, value)); }

static void test_values(void)
{
    CHECK(entry_refuses("id", "Coastal"));
    CHECK(entry_refuses("id", "../x"));
    CHECK(entry_refuses("id", "con"));
    CHECK(entry_refuses("name", ""));
    CHECK(entry_refuses("name", "a\tb"));
    CHECK(entry_refuses("name", "a\xc2\x85" "b"));         /* C1 */
    CHECK(entry_refuses("name", "a\xe2\x80\xae" "b"));     /* right-to-left override */
    CHECK(entry_refuses("name", "a\xff" "b"));             /* not UTF-8 */
    CHECK(entry_refuses("author", "\x1b[31m"));
    char long_text[1000];
    memset(long_text, 'a', sizeof long_text - 1), long_text[sizeof long_text - 1] = '\0';
    CHECK(entry_refuses("name", long_text));
    CHECK(entry_refuses("description", long_text));
    CHECK(entry_refuses("new_key", "a\x07" "b"));          /* even a value nobody reads */
    CHECK(entry_refuses("type", "boat"));
    CHECK(entry_with("type", "edition"));                  /* port (BYTES-685): a recipe of other mods is listed like any mod */
    CHECK(entry_with("type", "tournament"));
    CHECK(entry_refuses("format", "0"));
    CHECK(entry_refuses("format", "100"));
    CHECK(entry_with("format", "9"));                      /* a newer mod: the Manager says it needs a newer game */
    CHECK(entry_refuses("licence", "Do what you want"));
    CHECK(entry_refuses("requires_cd", "maybe"));
    CHECK(entry_refuses("size", "0"));
    CHECK(entry_refuses("size", "-5"));
    CHECK(entry_refuses("size", "268435457"));             /* over the zip cap */
    CHECK(entry_with("size", "268435456"));
    CHECK(entry_refuses("sha256", "0101"));
    CHECK(entry_refuses("sha256", "zz01010101010101010101010101010101010101010101010101010101010101"));
}

static void test_urls(void)
{
    CHECK(entry_with("url", BASE "coastal-1.0/coastal_1.0.zip"));
    static const char *const BAD[] = {
        "https://evil.example/v1/a.zip",
        "https://github.com/BytesNRust/spirited-drive-catalogue/releases/download/v1/a.zip",   /* another repository than the one asked for */
        "http://github.com/BytesNRust/spirited-drive-catalogue/releases/download/v1/a.zip",
        "https://github.com/BytesNRust/spirited-drive-catalogue.evil/releases/download/v1/a.zip",
        BASE "a.zip",                       /* no tag */
        BASE "v1/sub/a.zip",                /* more than tag/file */
        BASE "../../../evil/x/a.zip",
        BASE "../a.zip",
        BASE "v1/..",
        BASE "v1/.",
        BASE "v1/",
        BASE "/a.zip",
        BASE "v1/a.zip?x=1",
        BASE "v1/a b.zip",
        BASE "v1/a%2e.zip",
        BASE "v1/a;reboot.zip",
        BASE "v1/$(x).zip",
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        const int ok = entry_refuses("url", BAD[i]);
        if (!ok) fprintf(stderr, "accepted: %s\n", BAD[i]);
        CHECK(ok);
    }
    char long_url[400];
    snprintf(long_url, sizeof long_url, "%sv1/%0200d.zip", BASE, 1);
    CHECK(entry_refuses("url", long_url));
    CHECK(refused(HEADER ENTRY "thumb_url=https://evil.example/a.png\nthumb_size=1\nthumb_sha256=" SHA "\n"));
    CHECK(refused(HEADER ENTRY "thumb_url=" BASE "v1/a.png\nthumb_size=262145\nthumb_sha256=" SHA "\n"));
}

static void test_limits(void)
{
    uint8_t *big = malloc(CATALOGUE_MAX_SIZE + 1);
    CHECK(big != NULL);
    if (big == NULL) return;
    memset(big, '#', CATALOGUE_MAX_SIZE + 1);
    memcpy(big, HEADER, strlen(HEADER));
    Catalogue c;
    CHECK(!catalogue_parse(big, CATALOGUE_MAX_SIZE + 1, BASE, &c, why, sizeof why));
    CHECK(catalogue_parse(big, CATALOGUE_MAX_SIZE, BASE, &c, why, sizeof why));
    catalogue_free(&c);
    memset(big, '\n', 100);
    CHECK(!catalogue_parse((const uint8_t *)HEADER "\0x", sizeof HEADER + 2, BASE, &c, why, sizeof why));   /* a NUL */

    /* more entries than the cap, and more withdrawals */
    size_t n = (size_t)snprintf((char *)big, CATALOGUE_MAX_SIZE, HEADER);
    for (int i = 0; i <= CATALOGUE_ENTRIES_MAX && n < CATALOGUE_MAX_SIZE - 400; i++)
        n += (size_t)snprintf((char *)big + n, CATALOGUE_MAX_SIZE - n, "[entry]\nid=m%d\nname=M\ntype=car\nversion=1\nauthor=a\nlicence=CC0-1.0\n" ENTRY_FILE, i);
    CHECK(!catalogue_parse(big, n, BASE, &c, why, sizeof why) && strstr(why, "more than") != NULL);
    n = (size_t)snprintf((char *)big, CATALOGUE_MAX_SIZE, HEADER);
    for (int i = 0; i <= CATALOGUE_WITHDRAWN_MAX; i++)
        n += (size_t)snprintf((char *)big + n, CATALOGUE_MAX_SIZE - n, "[withdrawn]\nid=old\nsha256=" SHA "\nreason=x\n");
    CHECK(!catalogue_parse(big, n, BASE, &c, why, sizeof why) && strstr(why, "more than") != NULL);
    free(big);
}

/* the address our API gives: a GitHub repository's releases and nothing else */
static void test_address(void)
{
    static const char *const BAD[] = {
        "", "https://github.com/", "http://github.com/a/b/releases/download/", "https://evil.example/a/b/releases/download/",
        "https://github.com.evil.example/a/b/releases/download/", "https://github.com@evil.example/a/b/releases/download/",
        "https://github.com/a/releases/download/", "https://github.com/a/b/c/releases/download/", "https://github.com//b/releases/download/",
        "https://github.com/../b/releases/download/", "https://github.com/a/./releases/download/", "https://github.com/a/b/releases/download",
        "https://github.com/a/b/releases/download/x", "https://github.com/a/b%2f/releases/download/", "https://github.com/a/b/releases/download/?x",
    };
    CHECK(catalogue_address_ok(BASE));
    CHECK(catalogue_address_ok("https://github.com/Bytes-n.Rust/spirited_drive-catalogue/releases/download/"));
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        const int ok = !catalogue_address_ok(BAD[i]);
        if (!ok) fprintf(stderr, "accepted: %s\n", BAD[i]);
        CHECK(ok);
    }
    char longer[400];
    snprintf(longer, sizeof longer, "https://github.com/a/%0200d/releases/download/", 1);
    CHECK(!catalogue_address_ok(longer));

    /* out of the API's answer */
    char got[CATALOGUE_ADDRESS_MAX + 1];
    CHECK(catalogue_address_parse("{\"url\":\"" BASE "\"}", got, sizeof got) && strcmp(got, BASE) == 0);
    CHECK(catalogue_address_parse(" {\n \"x\": 1, \"url\" : \"" BASE "\" }\n", got, sizeof got) && strcmp(got, BASE) == 0);
    static const char *const NONE[] = { "", "{}", "{\"url\":null}", "{\"url\":\"https://evil.example/\"}", ("{\"url\":\"" BASE), "<html>", "{\"url\":5}" };
    for (size_t i = 0; i < sizeof NONE / sizeof NONE[0]; i++) CHECK(!catalogue_address_parse(NONE[i], got, sizeof got) && got[0] == '\0');
    CHECK(!catalogue_address_parse("{\"url\":\"" BASE "\"}", got, 10) && got[0] == '\0');

    /* with no address (the serial of a catalogue cached under an earlier one): any repository's releases */
    Catalogue c;
    static const char OTHER[] = HEADER ENTRY_HEAD "url=https://github.com/x/y/releases/download/v1/a.zip\nsize=1\nsha256=" SHA "\n";
    CHECK(catalogue_parse((const uint8_t *)OTHER, sizeof OTHER - 1, NULL, &c, why, sizeof why));
    catalogue_free(&c);
    static const char EVIL[] = HEADER ENTRY_HEAD "url=https://evil.example/v1/a.zip\nsize=1\nsha256=" SHA "\n";
    CHECK(!catalogue_parse((const uint8_t *)EVIL, sizeof EVIL - 1, NULL, &c, why, sizeof why));
}

int main(void)
{
    test_address();
    test_fields();
    test_defaults_and_forms();
    test_header();
    test_missing_and_repeated();
    test_values();
    test_urls();
    test_limits();
    return TEST_REPORT();
}

#include "catalogue_submit.h"

#include "formats/mod_ini.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int say(char *why, size_t why_cap, const char *fmt, const char *arg)
{
    if (why != NULL && why_cap > 0) snprintf(why, why_cap, fmt, arg);
    return 0;
}

/* `text` at out + *n, percent-encoded but for RFC 3986's unreserved characters when `encode`; 0 when `cap` cannot hold it */
static int add(char *out, size_t cap, size_t *n, const char *text, int encode)
{
    static const char HEX[] = "0123456789ABCDEF";
    for (const unsigned char *c = (const unsigned char *)text; *c != '\0'; c++) {
        const int plain = !encode || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr("-._~", *c) != NULL;
        if (*n + (plain ? 1 : 3) >= cap) return 0;
        if (plain) out[(*n)++] = (char)*c;
        else out[(*n)++] = '%', out[(*n)++] = HEX[*c >> 4], out[(*n)++] = HEX[*c & 15];
    }
    out[*n] = '\0';
    return 1;
}

int catalogue_submit_url(const CatalogueSubmit *s, char *out, size_t cap)
{
    const struct { const char *key, *value; } field[] = { { "mod-id", s->id },           { "name", s->name },       { "type", s->type },
                                                          { "version", s->version },     { "licence", s->licence }, { "description", s->description } };
    size_t n = 0;
    int ok = add(out, cap, &n, CATALOGUE_REPO "/issues/new?template=submit.yml&title=%5B", 0) && add(out, cap, &n, s->type, 1) && add(out, cap, &n, "%5D%20", 0) &&
             add(out, cap, &n, s->name, 1) && add(out, cap, &n, "%20", 0) && add(out, cap, &n, s->version, 1);
    for (size_t i = 0; ok && i < sizeof field / sizeof field[0]; i++)
        ok = add(out, cap, &n, "&", 0) && add(out, cap, &n, field[i].key, 0) && add(out, cap, &n, "=", 0) && add(out, cap, &n, field[i].value, 1);
    return ok;
}

/* `bytes` as `path`, through a file beside it: a failure leaves what was there */
static int put_file(const char *path, const void *bytes, size_t size)
{
    char tmp[2100];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return 0;
    FILE *f = fopen(tmp, "wb");
    int ok = f != NULL && fwrite(bytes, 1, size, f) == size;
    if (f != NULL) ok &= fclose(f) == 0;
    if (ok) ok = rename(tmp, path) == 0;
    if (!ok) remove(tmp);
    return ok;
}

/* `description` ("" removes it) and `licence` set in the flat key=value file at `path`; `card`: what is written must be a mod.ini the game takes */
static int set_texts(const char *path, int card, const char *licence, const char *description, char *why, size_t why_cap)
{
    if (!mod_ini_licence_listed(licence)) return say(why, why_cap, "%s is not a licence the catalogue takes", licence);
    char text[MOD_INI_MAX_SIZE + 2], a[MOD_INI_MAX_SIZE + 1], b[MOD_INI_MAX_SIZE + 1];
    FILE *f = fopen(path, "rb");
    if (f == NULL) return say(why, why_cap, "cannot read %s", path);
    const size_t size = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    size_t n = 0, m = 0;
    if (!mod_ini_set(text, size, "description", description, a, sizeof a, &n, NULL, why, why_cap) ||
        !mod_ini_set(a, n, "licence", licence, b, sizeof b, &m, NULL, why, why_cap))
        return 0;
    ModInfo info;
    char reason[200];
    if (card && !mod_ini_parse((const uint8_t *)b, m, &info, reason, sizeof reason)) return say(why, why_cap, "the game would not take the card: %s", reason);
    return put_file(path, b, m) || say(why, why_cap, "cannot write %s", path);
}

int catalogue_project_set(const char *dir, const char *licence, const char *description, char *why, size_t why_cap)
{
    char path[2048];
    if (snprintf(path, sizeof path, "%s/project.ini", dir) >= (int)sizeof path) return say(why, why_cap, "the path of %s is too long", dir);
    if (strlen(description) > MOD_INI_DESCRIPTION_MAX) return say(why, why_cap, "the description is longer than %s characters", "400");
    return set_texts(path, 0, licence, description, why, why_cap);
}

int catalogue_card_set(const char *path, const char *licence, const char *description, char *why, size_t why_cap)
{
    return set_texts(path, 1, licence, description, why, why_cap);
}

/* the whole of the PNG at `path` (malloc'd), or NULL */
static unsigned char *read_png(const char *path, size_t *size)
{
    enum { MOST = 10 * 1024 * 1024 };   /* GitHub's limit for a picture in an issue */
    static const unsigned char SIGN[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
    FILE *f = fopen(path, "rb");
    unsigned char *bytes = f != NULL ? malloc(MOST + 1) : NULL;
    *size = bytes != NULL ? fread(bytes, 1, MOST + 1, f) : 0;
    if (f != NULL) fclose(f);
    if (bytes != NULL && (*size < sizeof SIGN || *size > MOST || memcmp(bytes, SIGN, sizeof SIGN) != 0)) free(bytes), bytes = NULL;
    return bytes;
}

int catalogue_shots(const char *dir, const char *const shot[CATALOGUE_SHOTS], char *why, size_t why_cap)
{
    unsigned char *bytes[CATALOGUE_SHOTS] = { 0 };   /* all read before anything changes: one may be an earlier shot-N.png */
    size_t size[CATALOGUE_SHOTS] = { 0 };
    char path[2048];
    int ok = 1;
    for (int i = 0; ok && i < CATALOGUE_SHOTS; i++)
        if (shot[i][0] != '\0' && (bytes[i] = read_png(shot[i], &size[i])) == NULL) ok = say(why, why_cap, "%s is not a PNG of 10 MB or less", shot[i]);
    if (ok && (snprintf(path, sizeof path, "%s/catalogue", dir) >= (int)sizeof path || (mkdir(path, 0777) != 0 && errno != EEXIST)))
        ok = say(why, why_cap, "cannot make %s", path);
    for (int i = 1; ok && i <= CATALOGUE_SHOTS; i++) {
        snprintf(path, sizeof path, "%s/catalogue/shot-%d.png", dir, i);
        remove(path);
    }
    for (int i = 0, made = 0; ok && i < CATALOGUE_SHOTS; i++) {   /* numbered without gaps */
        if (bytes[i] == NULL) continue;
        snprintf(path, sizeof path, "%s/catalogue/shot-%d.png", dir, ++made);
        if (!put_file(path, bytes[i], size[i])) ok = say(why, why_cap, "cannot write %s", path);
    }
    for (int i = 0; i < CATALOGUE_SHOTS; i++) free(bytes[i]);
    return ok;
}

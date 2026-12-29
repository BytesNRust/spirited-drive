/* launcher/catalogue_model.h. Built with TNFS_CATALOGUE_TEST and run by tests/catalogue_get.py, which serves <serve> with the zips
 * tag/tweak.zip (id my-tweak 1.0), tag/newer.zip (my-tweak 2.0) and tag/junk.zip.
 *
 *   test_catalogue_model BASE SERVE PLAYER */
#include "catalogue_model.h"
#include "edition_file.h"
#include "formats/sha256.h"
#include "mod_store.h"
#include "platform/platform.h"
#include "test.h"

#include <SDL3/SDL.h>

#define ADDRESS "https://github.com/SomeOrg/some-catalogue/releases/download/"

static const char *base, *serve, *player;

static CatalogueEntry entry(const char *id, const char *name, int type, const char *licence, int cd)
{
    CatalogueEntry e = { .type = type, .format = 1, .requires_cd = cd };
    SDL_strlcpy(e.id, id, sizeof e.id);
    SDL_strlcpy(e.name, name, sizeof e.name);
    SDL_strlcpy(e.licence, licence, sizeof e.licence);
    SDL_strlcpy(e.version, "1.0", sizeof e.version);
    SDL_strlcpy(e.author, "Someone", sizeof e.author);
    return e;
}

static void list_checks(void)
{
    static CatalogueEntry e[3];
    e[0] = entry("zeta", "Zeta car", MOD_TYPE_CAR, "CC0-1.0", 1);
    e[1] = entry("alpha", "Alpha track", MOD_TYPE_TRACK, "CC-BY-4.0", 0);
    e[2] = entry("mid", "Middle", MOD_TYPE_CAR, "CC0-1.0", 0);
    SDL_strlcpy(e[2].description, "Snow tyres", sizeof e[2].description);
    const Catalogue c = { .entry = e, .entries = 3 };
    int at[4];
    CatalogueFilter f = { -1, -1, "", "" };
    CHECK_EQ_INT(catalogue_model_list(&c, &f, at, 4), 3);
    CHECK(at[0] == 1 && at[1] == 2 && at[2] == 0);   /* by name */
    CHECK_EQ_INT(catalogue_model_list(&c, &f, at, 2), 2);
    f.type = MOD_TYPE_CAR;
    CHECK_EQ_INT(catalogue_model_list(&c, &f, at, 4), 2);
    f.requires_cd = 0;
    CHECK(catalogue_model_list(&c, &f, at, 4) == 1 && at[0] == 2);
    f = (CatalogueFilter){ -1, -1, "CC0-1.0", "" };
    CHECK_EQ_INT(catalogue_model_list(&c, &f, at, 4), 2);
    f = (CatalogueFilter){ -1, -1, "", "sNoW" };
    CHECK(catalogue_model_list(&c, &f, at, 4) == 1 && at[0] == 2);
    SDL_strlcpy(f.search, "someone", sizeof f.search);
    CHECK_EQ_INT(catalogue_model_list(&c, &f, at, 4), 3);
    SDL_strlcpy(f.search, "alpha", sizeof f.search);   /* the id too */
    CHECK_EQ_INT(catalogue_model_list(&c, &f, at, 4), 1);

    const char *licences[4];
    CHECK_EQ_INT(catalogue_model_licences(&c, licences, 4), 2);
    CHECK(strcmp(licences[0], "CC-BY-4.0") == 0 && strcmp(licences[1], "CC0-1.0") == 0);

    CHECK_EQ_INT(catalogue_model_block(&e[0], 1), CATALOGUE_CAN_INSTALL);
    CHECK_EQ_INT(catalogue_model_block(&e[0], 0), CATALOGUE_NEEDS_CD);
    CHECK_EQ_INT(catalogue_model_block(&e[1], 0), CATALOGUE_CAN_INSTALL);
    e[0].format = MOD_FORMAT_MAX + 1;
    CHECK_EQ_INT(catalogue_model_block(&e[0], 0), CATALOGUE_NEEDS_NEWER_GAME);   /* said first: a CD would not help */
}

static void old_checks(void)
{
    const long long new_year_2027 = 1798761600, march_2028 = 1835481600;
    CHECK(!catalogue_model_old("2026-12-31", new_year_2027));
    CHECK(!catalogue_model_old("2026-11-02", new_year_2027 + 86399));   /* 60 days */
    CHECK(catalogue_model_old("2026-11-01", new_year_2027));            /* 61 */
    CHECK(!catalogue_model_old("2028-01-01", march_2028));              /* 60, with the leap day */
    CHECK(catalogue_model_old("2028-01-01", march_2028 + 86400));
    CHECK(!catalogue_model_old("", new_year_2027));                     /* no catalogue read */
}

static void status_checks(void)
{
    static CatalogueEntry e[1];
    static CatalogueWithdrawn w[1];
    e[0] = entry("mid", "Middle", MOD_TYPE_CAR, "CC0-1.0", 0);
    memset(e[0].sha256, 2, 32);
    w[0] = (CatalogueWithdrawn){ "mid", { 0 }, "breaks saves" };
    memset(w[0].sha256, 1, 32);
    const Catalogue c = { .entry = e, .entries = 1, .withdrawn = w, .withdrawals = 1 };
    CatalogueRecord r = { "1.0", { 0 } };
    const char *reason = NULL;
    memset(r.sha256, 2, 32);
    CHECK_EQ_INT(catalogue_model_status(&c, "mid", "1.0", &r, &reason), 0);   /* the listed zip */
    CHECK(reason == NULL);
    memset(r.sha256, 3, 32);
    CHECK_EQ_INT(catalogue_model_status(&c, "mid", "1.0", &r, &reason), CATALOGUE_HAS_UPDATE);
    CHECK_EQ_INT(catalogue_model_status(&c, "mid", "0.9", &r, &reason), 0);   /* installed since by other means */
    CHECK_EQ_INT(catalogue_model_status(&c, "other", "1.0", &r, &reason), 0);
    memset(r.sha256, 1, 32);
    CHECK_EQ_INT(catalogue_model_status(&c, "mid", "1.0", &r, &reason), CATALOGUE_HAS_UPDATE | CATALOGUE_IS_WITHDRAWN);
    CHECK(reason != NULL && strcmp(reason, "breaks saves") == 0);
}

/* an entry for serve/tag/<file>, as the index would list it */
static CatalogueEntry offered(const char *file, const char *version)
{
    CatalogueEntry e = entry("my-tweak", "My tweak", MOD_TYPE_TWEAK, "CC0-1.0", 0);
    SDL_strlcpy(e.version, version, sizeof e.version);
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s/tag/%s", serve, file);
    size_t size = 0;
    void *const data = SDL_LoadFile(path, &size);
    CHECK(data != NULL);
    Sha256 h;
    sha256_init(&h);
    sha256_update(&h, data, data != NULL ? size : 0);
    sha256_digest(&h, e.sha256);
    SDL_free(data);
    e.size = (uint32_t)size;
    SDL_snprintf(e.url, sizeof e.url, ADDRESS "tag/%s", file);
    return e;
}

static const char *installed_version(void)
{
    static ModStoreEntry list[8];
    const int n = mod_store_list(list, 8);
    return n == 1 ? list[0].info.version : "";
}

static CatalogueInstall install(const CatalogueEntry *e, int replace)
{
    const CatalogueSource s = { player, NULL, 0, base, 5, NULL };
    char why[300] = "";
    const CatalogueInstall r = catalogue_model_install(&s, NULL, e, 0, replace, why, sizeof why);
    CHECK(r != CATALOGUE_REFUSED || why[0] != '\0');
    int left = 0;
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s/mods/.downloads", player);
    SDL_free(SDL_GlobDirectory(path, NULL, 0, &left));
    CHECK_EQ_INT(left, 0);
    return r;
}

static void install_checks(void)
{
    CatalogueRecord r;
    CatalogueEntry one = offered("tweak.zip", "1.0"), two = offered("newer.zip", "2.0");
    CHECK(!catalogue_model_record(player, "my-tweak", &r));

    CatalogueEntry wrong = one;
    wrong.format = MOD_FORMAT_MAX + 1;
    CHECK_EQ_INT(install(&wrong, 0), CATALOGUE_REFUSED);
    wrong = one;
    SDL_strlcpy(wrong.id, "other-mod", sizeof wrong.id);
    CHECK_EQ_INT(install(&wrong, 0), CATALOGUE_REFUSED);   /* the zip is another mod */
    wrong = one;
    SDL_strlcpy(wrong.version, "9.9", sizeof wrong.version);
    CHECK_EQ_INT(install(&wrong, 0), CATALOGUE_REFUSED);
    const CatalogueEntry junk = offered("junk.zip", "1.0");
    CHECK_EQ_INT(install(&junk, 0), CATALOGUE_REFUSED);
    CHECK_EQ_INT(strlen(installed_version()), 0);
    CHECK(!catalogue_model_record(player, "my-tweak", &r));

    char held[1024];   /* another Manager's records, half written */
    SDL_snprintf(held, sizeof held, "%s/catalogue.installed.part", player);
    CHECK(SDL_SaveFile(held, "theirs", 6));
    CHECK_EQ_INT(install(&one, 0), CATALOGUE_INSTALLED);
    CHECK(strcmp(installed_version(), "1.0") == 0);
    size_t held_size = 0;
    char *const kept = SDL_LoadFile(held, &held_size);
    CHECK(kept != NULL && held_size == 6 && memcmp(kept, "theirs", 6) == 0);
    SDL_free(kept);
    CHECK(catalogue_model_record(player, "my-tweak", &r) && strcmp(r.version, "1.0") == 0 && memcmp(r.sha256, one.sha256, 32) == 0);
    CHECK_EQ_INT(install(&two, 0), CATALOGUE_INSTALLED);   /* over what the catalogue installed: no question */
    CHECK(catalogue_model_record(player, "my-tweak", &r) && strcmp(r.version, "2.0") == 0 && memcmp(r.sha256, two.sha256, 32) == 0);

    /* one installed by hand asks first */
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s/tag/tweak.zip", serve);
    char why[300] = "";
    CHECK(mod_store_install(path, NULL, NULL, 0, why, sizeof why));   /* by hand, back to 1.0 */
    CHECK_EQ_INT(install(&two, 0), CATALOGUE_ASKS);
    CHECK(strcmp(installed_version(), "1.0") == 0);
    CHECK_EQ_INT(install(&two, 1), CATALOGUE_INSTALLED);
    CHECK(strcmp(installed_version(), "2.0") == 0);
}

/* port (BYTES-685): an edition mod from the catalogue brings the mods it needs that the player lacks, and nothing when one cannot be had */
static CatalogueEntry recipe(const char *file, const char *id)
{
    CatalogueEntry e = offered(file, "1.0");
    SDL_strlcpy(e.id, id, sizeof e.id);
    e.type = MOD_TYPE_EDITION;
    return e;
}

static int installed_count(void)
{
    static ModStoreEntry list[8];
    return mod_store_list(list, 8);
}

static CatalogueInstall install_from(const Catalogue *c, const CatalogueEntry *e, char *why, size_t cap)
{
    const CatalogueSource s = { player, NULL, 0, base, 5, NULL };
    why[0] = '\0';
    return catalogue_model_install(&s, c, e, 0, 0, why, cap);
}

static void recipe_checks(void)
{
    char why[300];
    edition_mods_set(1);
    CHECK(mod_store_uninstall("my-tweak", why, sizeof why));
    CHECK_EQ_INT(installed_count(), 0);

    CatalogueEntry listed[2] = { offered("tweak.zip", "1.0"), recipe("edition.zip", "my-edition") };
    CatalogueWithdrawn down = { "my-tweak", { 0 }, "breaks saves" };
    memcpy(down.sha256, listed[0].sha256, sizeof down.sha256);
    Catalogue c = { 0 };
    c.entry = listed;

    c.entries = 0;   /* the needed mod is not in the catalogue */
    CHECK_EQ_INT(install_from(&c, &listed[1], why, sizeof why), CATALOGUE_REFUSED);
    CHECK(strstr(why, "my-tweak") != NULL);
    c.entries = 2, c.withdrawn = &down, c.withdrawals = 1;   /* or it was taken down */
    CHECK_EQ_INT(install_from(&c, &listed[1], why, sizeof why), CATALOGUE_REFUSED);
    CHECK_EQ_INT(installed_count(), 0);
    const CatalogueEntry lonely = recipe("lonely.zip", "lonely");
    CHECK_EQ_INT(install_from(&c, &lonely, why, sizeof why), CATALOGUE_REFUSED);
    CHECK(strstr(why, "nowhere") != NULL);

    c.withdrawals = 0;
    CHECK_EQ_INT(install_from(&c, &listed[1], why, sizeof why), CATALOGUE_INSTALLED);
    CHECK_EQ_INT(installed_count(), 2);
    CatalogueRecord r;
    CHECK(catalogue_model_record(player, "my-tweak", &r) && catalogue_model_record(player, "my-edition", &r));

    /* a needed mod that is there, however it came, is not fetched again */
    CHECK(mod_store_uninstall("my-edition", why, sizeof why));
    c.entries = 0;
    CHECK_EQ_INT(install_from(&c, &listed[1], why, sizeof why), CATALOGUE_INSTALLED);

    /* with editions off they are not listed */
    CatalogueFilter f = { -1, -1, "", "" };
    int out[4];
    c.entries = 2;
    CHECK_EQ_INT(catalogue_model_list(&c, &f, out, 4), 2);
    edition_mods_set(0);
    CHECK_EQ_INT(catalogue_model_list(&c, &f, out, 4), 1);
}

int main(int argc, char **argv)
{
    CHECK_EQ_INT(argc, 4);
    if (argc != 4) return TEST_REPORT();
    base = argv[1], serve = argv[2], player = argv[3];
    platform_set_user_dir(player);
    char address[1024];
    SDL_snprintf(address, sizeof address, "%s/catalogue.address", player);   /* as the fetch of an index keeps it */
    CHECK(SDL_SaveFile(address, ADDRESS, strlen(ADDRESS)));
    list_checks();
    old_checks();
    status_checks();
    install_checks();
    recipe_checks();
    return TEST_REPORT();
}

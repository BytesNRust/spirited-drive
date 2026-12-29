/* dep59 step 2: the installed mods (game/sys/mod_store.h), each case on a scratch player folder: an install lands in mods/<id>/ with the
 * zip's bytes and nothing in mods/.staging, and only made available (dep59 step 4: no edition changes); an update keeps the old one as a backup, three at most; a staging folder
 * left by a stopped run is cleaned; a folder put there by hand, a zip the check refuses, mods/ as a file or as a link: nothing written;
 * uninstall moves to a backup (the editions that name it left as they are), restore brings it back; --mods-list's "on" is a mod the
 * edition in use names; dropping the backups drops only that id's;
 * a folder whose card names another id is left alone; a card spelt MOD.INI lands as mod.ini; the tree changes nothing outside mods/
 * and mods_backup/. */
#include "formats/sha256.h"
#include "game/sys/edition_file.h"
#include "game/sys/edition_store.h"
#include "game/sys/mod_export.h"
#include "game/sys/tournament_file.h"
#include "game/sys/tournament_store.h"
#include "game/sys/data_folder.h"
#include "game/sys/mod_set.h"
#include "game/sys/mod_store.h"
#include "game/sys/port_extras.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "platform/platform.h"
#include "test.h"
#include "rmtree.h"
#include "zip_build.h"

#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <sys/wait.h>
#endif
#include <unistd.h>

static char base[256], pref[300], cd[300], zips[300];
static char why[256], old[32];
static ModInfo got;   /* the card mod_store_install hands back */
static uint8_t buf[1 << 16];
static const char *game;   /* the tnfs binary, to run --install as a player does (argv[1]) */

static void make_dirs(const char *path)
{
    char b[1024];
    snprintf(b, sizeof b, "%s", path);
    for (char *p = b + 1; *p; ++p)
        if (*p == '/') { *p = '\0'; mkdir(b, 0777); *p = '/'; }
    mkdir(b, 0777);
}

static int exists(const char *rel)
{
    char path[700];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", pref, rel);
    return lstat(path, &st) == 0;
}

static int file_is(const char *rel, const char *text)
{
    char path[700], got[256] = "";
    snprintf(path, sizeof path, "%s/%s", pref, rel);
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(got, 1, sizeof got - 1, f);
    fclose(f);
    got[n] = '\0';
    return strcmp(got, text) == 0;
}

static void write_at(const char *rel, const char *text)
{
    char path[700], dir[700];
    snprintf(path, sizeof path, "%s/%s", pref, rel);
    snprintf(dir, sizeof dir, "%s", path);
    *strrchr(dir, '/') = '\0';
    make_dirs(dir);
    FILE *f = fopen(path, "wb");
    if (f != NULL) fputs(text, f), fclose(f);
}

/* a tweak's zip, `id` at `version`, with a track light saying `light`; its path */
static const char *tweak_zip(const char *name, const char *mod_id, const char *version, const char *light)
{
    static char path[400], card[200];
    snprintf(card, sizeof card, "id=%s\nname=Test Tweak\nversion=%s\n", mod_id, version);
    const ZbEntry e[] = { zb_text("mod.ini", card), zb_text("track_light/TR1B.txt", light), zb_text("README.md", "# test\n") };
    const size_t size = zb_build(e, 3, buf, sizeof buf);
    snprintf(path, sizeof path, "%s/%s", zips, name);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && size > 0);
    if (f != NULL) fwrite(buf, 1, size, f), fclose(f);
    return path;
}

/* Restomod's edition= */
static const char *edition_text(void)
{
    static char text[EDITION_ID_MAX + 1];
    snprintf(text, sizeof text, "%s", port_settings_of_profile(PROFILE_RESTOMOD).edition);
    return text;
}

/* editions/<id>.ini naming these tweaks, in use */
static void use_edition(const char *id, const char *tweaks)
{
    char text[200], rel[80];
    snprintf(text, sizeof text, "name=Test\ncars=rx7\ntracks=city\ntweaks=%s\n", tweaks);
    snprintf(rel, sizeof rel, "editions/%s.ini", id);
    char path[700];   /* (the tree writes only below mods/ and mods_backup/: written as the player would) */
    snprintf(path, sizeof path, "%s/editions", pref);
    make_dirs(path);
    snprintf(path, sizeof path, "%s/%s", pref, rel);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
    PortSettings s = port_settings_of_profile(PROFILE_RESTOMOD);
    const PortExtras e = port_extras_of_profile(PROFILE_RESTOMOD);
    snprintf(s.edition, sizeof s.edition, "%s", id);
    CHECK(port_mode_save(&s, &e));
}

static int backups_of(const char *mod_id)
{
    int count = 0, n = 0;
    char **names = platform_user_list_dirs("mods_backup", &count);
    for (int i = 0; i < count; i++)
        if (strncmp(names[i], mod_id, strlen(mod_id)) == 0 && names[i][strlen(mod_id)] == '-') n++;
    platform_free_names(names);
    return n;
}

static void fresh(void)
{
    test_rmtree(pref);
    make_dirs(pref);
    port_settings_forget();
    CHECK(port_profile_select(PROFILE_RESTOMOD));
}

static void test_install_and_update(void)
{
    fresh();
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(strcmp(got.id, "twk") == 0 && strcmp(got.version, "0.1") == 0 && old[0] == '\0');
    CHECK(file_is("mods/twk/track_light/TR1B.txt", "track TR1 B one\n") && file_is("mods/twk/README.md", "# test\n"));
    CHECK(!exists("mods/.staging/twk"));
    CHECK(strcmp(edition_text(), "") == 0);   /* available, in no edition */
    ModStoreEntry e[4];
    CHECK_EQ_INT(mod_store_list(e, 4), 1);
    CHECK(strcmp(e[0].info.id, "twk") == 0 && !e[0].active && e[0].backups == 0);
    use_edition("mine", "twk");   /* on: the edition in use names it */
    CHECK_EQ_INT(mod_store_list(e, 4), 1);
    CHECK(e[0].active);
    CHECK(mod_store_install(tweak_zip("b.zip", "twk", "0.2", "track TR1 B two\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(strcmp(old, "0.1") == 0);
    CHECK(file_is("mods/twk/track_light/TR1B.txt", "track TR1 B two\n"));
    CHECK_EQ_INT(backups_of("twk"), 1);
    int count = 0;
    char **names = platform_user_list_dirs("mods_backup", &count);
    CHECK(count == 1 && strncmp(names[0], "twk-0.1-", 8) == 0);
    char rel[400];
    snprintf(rel, sizeof rel, "mods_backup/%s/track_light/TR1B.txt", count == 1 ? names[0] : "x");
    CHECK(file_is(rel, "track TR1 B one\n"));   /* the old files, in the backup */
    platform_free_names(names);
    CHECK(strcmp(edition_text(), "mine") == 0);   /* an update changes no edition */
    for (int i = 3; i <= 6; i++) {   /* four more updates, in the same second: three backups stay */
        char version[8];
        snprintf(version, sizeof version, "0.%d", i);
        CHECK(mod_store_install(tweak_zip("c.zip", "twk", version, "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    }
    CHECK_EQ_INT(backups_of("twk"), 3);
    CHECK(mod_store_install(tweak_zip("same.zip", "twk", "0.6", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(strcmp(old, "0.6") == 0);   /* the same version again: reinstalled, with its backup */
    CHECK_EQ_INT(backups_of("twk"), 3);
}

static void test_the_same_version_again_says_so(void)
{
    ModStoreOutcome how = MOD_STORE_NEW;
    fresh();
    CHECK(mod_store_install_outcome(tweak_zip("a.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, &how, why, sizeof why));
    CHECK(how == MOD_STORE_NEW && old[0] == '\0');
    CHECK(mod_store_install_outcome(tweak_zip("a2.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, &how, why, sizeof why));
    CHECK(how == MOD_STORE_SAME && strcmp(old, "0.1") == 0);   /* the same files, the same version: reinstalled, not updated */
    CHECK_EQ_INT(backups_of("twk"), 1);   /* (still with its backup) */
    CHECK(mod_store_install_outcome(tweak_zip("a3.zip", "twk", "0.1", "track TR1 B changed\n"), &got, old, sizeof old, &how, why, sizeof why));
    CHECK(how == MOD_STORE_SAME_CHANGED && strcmp(old, "0.1") == 0);   /* other files, the same version: the author forgot to raise it */
    CHECK(file_is("mods/twk/track_light/TR1B.txt", "track TR1 B changed\n"));   /* it is replaced all the same */
    CHECK(mod_store_install_outcome(tweak_zip("b.zip", "twk", "0.2", "track TR1 B changed\n"), &got, old, sizeof old, &how, why, sizeof why));
    CHECK(how == MOD_STORE_UPDATED && strcmp(old, "0.1") == 0);
    CHECK(mod_store_install_outcome(tweak_zip("bad.zip", "twk", "0.2", "x\n"), NULL, NULL, 0, NULL, why, sizeof why));   /* every out is optional */
}

static void test_a_stopped_install_is_cleaned(void)
{
    fresh();
    write_at("mods/.staging/twk/junk", "left by a run that stopped");
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(!exists("mods/.staging/twk/junk") && !exists("mods/twk/junk"));
}

#ifndef _WIN32   /* no fork */
/* two programs that change the mods at once (two Managers, or one and `tnfs --install`) take turns: each install is whole */
static void test_two_programs_take_turns(void)
{
    enum { PROGRAMS = 3, TIMES = 25 };
    char zip[400];
    fresh();
    snprintf(zip, sizeof zip, "%s", tweak_zip("a.zip", "twk", "0.1", "track TR1 B\n"));
    pid_t child[PROGRAMS];
    for (int i = 0; i < PROGRAMS; i++) {
        child[i] = fork();
        if (child[i] != 0) continue;
        int broken = 0;
        for (int n = 0; n < TIMES; n++)
            if (!mod_store_install(zip, NULL, NULL, 0, why, sizeof why)) broken++, fprintf(stderr, "program %d: %s\n", i, why);
        _exit(broken > 100 ? 100 : broken);
    }
    for (int i = 0; i < PROGRAMS; i++) {
        int status = -1;
        CHECK(child[i] > 0 && waitpid(child[i], &status, 0) == child[i]);
        CHECK_EQ_INT(status, 0);
    }
    CHECK(exists("mods/twk/mod.ini") && file_is("mods/twk/track_light/TR1B.txt", "track TR1 B\n"));
    CHECK(!exists("mods/.staging/twk"));
    CHECK(mod_store_uninstall("twk", why, sizeof why));
}

/* programs that make the same folders at once all get them: one that found none and then found another's just made is not refused (it
 * would go on without the mods' lock) */
static void test_two_programs_make_the_same_folders(void)
{
    enum { PROGRAMS = 4, ROUNDS = 400 };
    fresh();
    pid_t child[PROGRAMS];
    for (int i = 0; i < PROGRAMS; i++) {
        child[i] = fork();
        if (child[i] != 0) continue;
        int broken = 0;
        for (int r = 0; r < ROUNDS; r++) {
            char rel[64];
            snprintf(rel, sizeof rel, "mods/race/%d/a/b/c/d", r);
            if (!platform_user_mkdirs(rel)) broken++;
        }
        _exit(broken > 100 ? 100 : broken);
    }
    for (int i = 0; i < PROGRAMS; i++) {
        int status = -1;
        CHECK(child[i] > 0 && waitpid(child[i], &status, 0) == child[i]);
        CHECK_EQ_INT(status, 0);
    }
}
#endif

/* one that does not end in a while is not waited for: nothing is changed, and the player is told */
static void test_a_busy_store_is_said(void)
{
    char dir[700];
    fresh();
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    snprintf(dir, sizeof dir, "%s/mods/.staging", pref);
    DataFolderLock *const other = data_folder_lock_alone(dir);
    CHECK(other != NULL);
    CHECK(!mod_store_install(tweak_zip("b.zip", "twk", "0.2", "changed\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "another window") != NULL);
    CHECK(!mod_store_uninstall("twk", why, sizeof why) && strstr(why, "another window") != NULL);
    CHECK(file_is("mods/twk/track_light/TR1B.txt", "track TR1 B\n") && backups_of("twk") == 0);
    data_folder_unlock(other);
    CHECK(mod_store_install(tweak_zip("b.zip", "twk", "0.2", "changed\n"), &got, old, sizeof old, why, sizeof why));
}

static void test_what_is_never_replaced(void)
{
    fresh();
    write_at("mods/twk/mine.txt", "put here by hand");   /* no mod.ini */
    CHECK(!mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "not installed by the game") != NULL);
    CHECK(file_is("mods/twk/mine.txt", "put here by hand") && !exists("mods/twk/mod.ini") && !exists("mods_backup"));
    CHECK(!mod_store_uninstall("twk", why, sizeof why));
    CHECK(file_is("mods/twk/mine.txt", "put here by hand"));
    fresh();
    static const char *const BAD[][2] = { { "../x", "x" }, { "run.exe", "MZ" }, { "SIMDATA/MISC/TR1.TRI", "x" } };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        const ZbEntry e[] = { zb_text("mod.ini", "id=bad\nname=Bad\nversion=1\n"), zb_text(BAD[i][0], BAD[i][1]) };
        const size_t size = zb_build(e, 2, buf, sizeof buf);
        char path[400];
        snprintf(path, sizeof path, "%s/bad.zip", zips);
        FILE *f = fopen(path, "wb");
        if (f != NULL) fwrite(buf, 1, size, f), fclose(f);
        CHECK(!mod_store_install(path, &got, old, sizeof old, why, sizeof why));
        CHECK(!exists("mods") && !exists("mods_backup"));   /* refused before anything is written */
    }
    char missing[400];
    snprintf(missing, sizeof missing, "%s/none.zip", zips);
    CHECK(!mod_store_install(missing, &got, old, sizeof old, why, sizeof why));
}

/* port (BYTES-685): Editions and tournaments as mods are checked, but no player can install one yet */
static void test_an_edition_mod_is_not_installed_yet(void)
{
    edition_mods_set(0);
    fresh();
    const ZbEntry e[] = { zb_text("mod.ini", "id=night\nname=Night\nversion=1\ntype=edition\n"),
                          zb_text("edition.ini", "name=Night\ncars=rx7\ntracks=city\n") };
    const size_t size = zb_build(e, 2, buf, sizeof buf);
    char path[400];
    snprintf(path, sizeof path, "%s/night.zip", zips);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && size > 0);
    if (f != NULL) fwrite(buf, 1, size, f), fclose(f);
    CHECK(!mod_store_check(path, &got, why, sizeof why));
    CHECK(strstr(why, "does not install editions") != NULL);
    CHECK(!mod_store_install(path, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "does not install editions") != NULL);
    CHECK(!exists("mods/night") && !exists("mods_backup"));
    size_t cd_files = 9;   /* the catalogue's check of a submission installs nothing: it takes the recipe all the same */
    CHECK(mod_store_check_no_cd(path, &got, &cd_files, why, sizeof why) && got.type == MOD_TYPE_EDITION && cd_files == 0);
}

#ifdef _WIN32
/* a junction at `rel` of the player's folder to the folder `target` */
static void make_junction(const char *rel, const char *target)
{
    char cmd[1200];
    int n = snprintf(cmd, sizeof cmd, "mklink /J \"%s/%s\" \"%s\" >NUL", pref, rel, target);
    for (int i = 0; i < n; i++)
        if (cmd[i] == '/' && i > 8) cmd[i] = '\\';   /* mklink takes no forward slashes; "/J" is its own */
    CHECK_EQ_INT(system(cmd), 0);
}
#endif

static void test_mods_not_a_folder(void)
{
    fresh();
    write_at("mods", "a file");
    CHECK(!mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(file_is("mods", "a file"));
#ifndef _WIN32   /* no links to make on Windows without a privilege */
    fresh();
    char elsewhere[400], link_path[400];
    snprintf(elsewhere, sizeof elsewhere, "%s/elsewhere", base);
    make_dirs(elsewhere);
    snprintf(link_path, sizeof link_path, "%s/mods", pref);
    CHECK(symlink(elsewhere, link_path) == 0);
    CHECK(!mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    char inside[500];
    snprintf(inside, sizeof inside, "%s/twk", elsewhere);
    struct stat st;
    CHECK(stat(inside, &st) != 0);   /* nothing written through the link */
    snprintf(inside, sizeof inside, "%s/.staging", elsewhere);
    CHECK(stat(inside, &st) != 0);
#else   /* a junction: Windows' folder link that needs no privilege */
    fresh();
    char elsewhere[400];
    snprintf(elsewhere, sizeof elsewhere, "%s/elsewhere", base);
    make_dirs(elsewhere);
    make_junction("mods", elsewhere);
    CHECK(!mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    char inside[500];
    snprintf(inside, sizeof inside, "%s/twk", elsewhere);
    struct stat st;
    CHECK(stat(inside, &st) != 0);   /* nothing written through the junction */
    snprintf(inside, sizeof inside, "%s/.staging", elsewhere);
    CHECK(stat(inside, &st) != 0);
    /* a junction inside a tree that is removed goes, what it points at stays */
    fresh();
    snprintf(inside, sizeof inside, "%s/kept.txt", elsewhere);
    FILE *f = fopen(inside, "wb");
    CHECK(f != NULL);
    if (f != NULL) fclose(f);
    CHECK(platform_user_mkdirs("mods/old"));
    make_junction("mods/old/link", elsewhere);
    CHECK(platform_user_remove_tree("mods/old") && !exists("mods/old"));
    CHECK(stat(inside, &st) == 0);
#endif
}

static void test_uninstall_and_restore(void)
{
    fresh();
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_install(tweak_zip("o.zip", "other", "1", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    use_edition("both", "twk,other");
    CHECK(mod_store_uninstall("twk", why, sizeof why));
    CHECK(!exists("mods/twk") && backups_of("twk") == 1);
    CHECK(strcmp(edition_text(), "both") == 0);   /* the edition, and its file, as they were: it skips the missing piece */
    CHECK(file_is("editions/both.ini", "name=Test\ncars=rx7\ntracks=city\ntweaks=twk,other\n"));
    ModStoreEntry e[4];
    CHECK_EQ_INT(mod_store_list(e, 4), 1);
    /* dep59 step 4b: an uninstalled mod with a backup is listed as removed, from its newest backup's card; the editions naming it counted */
    CHECK_EQ_INT(mod_store_removed(e, 4), 1);
    CHECK(strcmp(e[0].info.id, "twk") == 0 && strcmp(e[0].info.version, "0.1") == 0 && e[0].backups == 1 && !e[0].active);
    CHECK_EQ_INT(mod_store_used_in("twk"), 1);
    CHECK_EQ_INT(mod_store_used_in("nothing"), 0);
    CHECK(!mod_store_uninstall("twk", why, sizeof why));   /* not installed */
    CHECK(strstr(why, "not installed") != NULL);
    CHECK(mod_store_restore("twk", why, sizeof why));
    CHECK(file_is("mods/twk/track_light/TR1B.txt", "track TR1 B one\n") && backups_of("twk") == 0);
    CHECK_EQ_INT(mod_store_removed(e, 4), 0);   /* installed again: not removed */
    CHECK(strcmp(edition_text(), "both") == 0);
    CHECK(!mod_store_restore("twk", why, sizeof why));   /* no backup left */
    CHECK(mod_store_uninstall("other", why, sizeof why) && mod_store_uninstall("twk", why, sizeof why));
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.2", "track TR1 B\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_uninstall("twk", why, sizeof why));
    CHECK(backups_of("twk") == 2 && backups_of("other") == 1);
    CHECK(mod_store_drop_backups("twk", why, sizeof why));
    CHECK(backups_of("twk") == 0 && backups_of("other") == 1);   /* only that id's */
    CHECK(!mod_store_uninstall("../x", why, sizeof why));
    use_edition("solo", "twk");   /* a second edition naming it: two, whichever is in use */
    CHECK_EQ_INT(mod_store_used_in("twk"), 2);
    CHECK_EQ_INT(mod_store_used_in("other"), 1);
    CHECK_EQ_INT(mod_store_used_in("../x"), 0);
    char by[4][EDITION_ID_MAX + 1];   /* the same editions by id, in order; more than there is room for are counted */
    CHECK_EQ_INT(mod_store_used_by("twk", by, 4), 2);
    CHECK(strcmp(by[0], "both") == 0 && strcmp(by[1], "solo") == 0);
    CHECK_EQ_INT(mod_store_used_by("twk", by, 1), 2);
    CHECK_EQ_INT(mod_store_used_by("../x", by, 4), 0);
}

/* Previous version brings back the folder that left last, also when two left within a second (their names then order by version) or when the
 * clock went back since an older backup */
static void test_the_last_one_out_comes_back(void)
{
    fresh();
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_install(tweak_zip("b.zip", "twk", "0.2", "track TR1 B two\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_restore("twk", why, sizeof why));   /* 0.1 back, 0.2 out */
    CHECK(mod_store_uninstall("twk", why, sizeof why));   /* 0.1 out, the last */
    CHECK(mod_store_restore("twk", why, sizeof why));
    CHECK(file_is("mods/twk/track_light/TR1B.txt", "track TR1 B one\n"));
    fresh();
    write_at("mods_backup/twk-0.9-20370101-000000/mod.ini", "id=twk\nname=Test Tweak\nversion=0.9\n");
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_uninstall("twk", why, sizeof why));
    CHECK(mod_store_restore("twk", why, sizeof why));
    CHECK(file_is("mods/twk/track_light/TR1B.txt", "track TR1 B one\n"));
}

/* the card under the name the game reads, whatever the zip spelt: listed by its exact name (a case-blind folder would find either) */
static void test_the_card_lands_as_mod_ini(void)
{
    fresh();
    const ZbEntry e[] = { zb_text("MOD.INI", "id=twk\nname=Test Tweak\nversion=1\n"), zb_text("track_light/TR1B.txt", "track TR1 B\n") };
    const size_t size = zb_build(e, 2, buf, sizeof buf);
    char path[400];
    snprintf(path, sizeof path, "%s/upper.zip", zips);
    FILE *f = fopen(path, "wb");
    if (f != NULL) fwrite(buf, 1, size, f), fclose(f);
    CHECK(mod_store_install(path, &got, old, sizeof old, why, sizeof why));
    char dir_path[700];
    snprintf(dir_path, sizeof dir_path, "%s/mods/twk", pref);
    int lower = 0, upper = 0;
    DIR *d = opendir(dir_path);
    CHECK(d != NULL);
    for (struct dirent *de; d != NULL && (de = readdir(d)) != NULL;)
        lower += strcmp(de->d_name, "mod.ini") == 0, upper += strcmp(de->d_name, "MOD.INI") == 0;
    if (d != NULL) closedir(d);
    CHECK(lower == 1 && upper == 0);
    ModStoreEntry got[2];
    CHECK_EQ_INT(mod_store_list(got, 2), 1);
}

static void test_a_card_of_another_id_is_left_alone(void)
{
    fresh();
    write_at("mods/twk/mod.ini", "id=other\nname=Other\nversion=1\n");
    CHECK(!mod_store_uninstall("twk", why, sizeof why));
    CHECK(strstr(why, "not installed by the game") != NULL);
    CHECK(file_is("mods/twk/mod.ini", "id=other\nname=Other\nversion=1\n") && !exists("mods_backup"));
    write_at("mods_backup/twk-1-20260101-000000/mod.ini", "id=twk\nname=Test Tweak\nversion=1\n");
    CHECK(!mod_store_restore("twk", why, sizeof why));   /* nor replaced by a restore */
    CHECK(file_is("mods/twk/mod.ini", "id=other\nname=Other\nversion=1\n"));
}

/* --mods-list's "on": a mod an edition names in its tracks= is on too (it was "off" when only tweaks and cars were looked at) */
static void test_a_track_named_in_tracks_is_on(void)
{
    fresh();
    CHECK(mod_store_install(tweak_zip("t.zip", "trkmod", "0.1", "track TR1 B one\n"), &got, old, sizeof old, why, sizeof why));
    char path[700];
    snprintf(path, sizeof path, "%s/editions", pref);
    make_dirs(path);
    snprintf(path, sizeof path, "%s/editions/trk.ini", pref);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs("name=Test\ncars=rx7\ntracks=city,trkmod\n", f), fclose(f);
    PortSettings s = port_settings_of_profile(PROFILE_RESTOMOD);
    const PortExtras x = port_extras_of_profile(PROFILE_RESTOMOD);
    snprintf(s.edition, sizeof s.edition, "%s", "trk");
    CHECK(port_mode_save(&s, &x));
    ModStoreEntry e[4];
    CHECK_EQ_INT(mod_store_list(e, 4), 1);
    CHECK(strcmp(e[0].info.id, "trkmod") == 0 && e[0].active);
}

/* what changes the player's folder changes only mods/, mods_backup/ and editions/, whatever a caller asks */
static void test_the_tree_changes_only_mods(void)
{
    fresh();
    write_at("settings.ini", "kept\n");
    write_at("mods/a/x.txt", "x");
    const uint8_t data[] = "y";
    CHECK(!platform_user_mkdirs("elsewhere") && !exists("elsewhere"));
    CHECK(!platform_user_mkdirs("modsx/a") && !exists("modsx"));
    CHECK(!platform_user_write_file_at("settings.ini", data, 1) && file_is("settings.ini", "kept\n"));
    CHECK(!platform_user_remove_tree("settings.ini") && exists("settings.ini"));
    CHECK(!platform_user_rename("settings.ini", "mods/settings.ini") && exists("settings.ini"));
    CHECK(!platform_user_rename("mods/a", "a") && exists("mods/a/x.txt"));
    CHECK(platform_user_mkdirs("mods_backup/b") && platform_user_rename("mods/a", "mods_backup/b/a"));
    CHECK(platform_user_write_file_at("mods/y.txt", data, 1) && file_is("mods/y.txt", "y"));
    CHECK(platform_user_remove_tree("mods_backup/b") && !exists("mods_backup/b"));
    CHECK(platform_user_is_dir("mods") && !platform_user_is_dir("settings.ini"));   /* reading is not limited */
    /* dep59 step 4b: editions/ too (the editions the CONTENT screen writes), and nothing beside it */
    CHECK(platform_user_mkdirs("editions") && platform_user_write_file_at("editions/a.ini", data, 1) && file_is("editions/a.ini", "y"));
    CHECK(platform_user_rename("editions/a.ini", "editions/b.ini") && file_is("editions/b.ini", "y") && !exists("editions/a.ini"));
    CHECK(!platform_user_rename("editions/b.ini", "b.ini") && exists("editions/b.ini"));
    CHECK(!platform_user_mkdirs("editionsx") && !exists("editionsx"));
    CHECK(platform_user_remove_tree("editions/b.ini") && !exists("editions/b.ini"));
}

/* the length limit of an installed mod's paths (Windows keeps them under MOD_STORE_PATH_LIMIT; the check takes the limit, so it is tested here on any system): the longest file is named with its length and by how much it is over */
static void test_long_paths(void)
{
    ModEntry entries[3] = { { 0 }, { 0 }, { 0 } };
    snprintf(entries[0].path, sizeof entries[0].path, "mod.ini");
    snprintf(entries[1].path, sizeof entries[1].path, "track/CY1.txt");
    snprintf(entries[2].path, sizeof entries[2].path, "art/%0100d/deep/very-long-name.png", 7);
    ModCheck c = { 0 };
    c.entries = entries, c.entry_count = 3;
    char text[600] = "";
    const char *user = "/home/player/AppData/xx", *folder = "mods/.staging/abc";
    const int worst = (int)(strlen(user) + 1 + strlen(folder) + 1 + strlen(entries[2].path));   /* the longest file's whole path */
    CHECK(mod_store_paths_fit(&c, user, folder, 0, text, sizeof text));            /* no limit: anything fits */
    CHECK(mod_store_paths_fit(&c, user, folder, 240, text, sizeof text));
    CHECK(mod_store_paths_fit(&c, user, folder, worst, text, sizeof text));        /* exactly at the limit fits */
    CHECK(!mod_store_paths_fit(&c, user, folder, worst - 1, text, sizeof text));
    CHECK(strstr(text, "art/000") != NULL && strstr(text, "characters") != NULL && strstr(text, "by at least 1") != NULL);
    CHECK(strstr(text, "mod.ini") == NULL && strstr(text, "CY1") == NULL);          /* the longest, not the others */
    /* a longer user folder pushes it over */
    CHECK(!mod_store_paths_fit(&c, "/a/very/long/user/folder/for/the/player/on/windows/AppData/Roaming/Spirited Drive", folder, worst, text, sizeof text));
}

/* a folder of mods/ whose card does not read is not in mod_store_list; a launcher still has to show it, with why */
static void test_the_unreadable_are_said(void)
{
    fresh();
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, why, sizeof why));
    write_at("mods/newer/mod.ini", "id=newer\nname=Newer\nversion=1\nformat=9\n");
    write_at("mods/bare/readme.txt", "no card\n");
    write_at("mods/other/mod.ini", "id=twk\nname=Test\nversion=1\n");
    write_at("mods/loose.txt", "a file, not a mod\n");
    write_at("mods/Not An Id/mod.ini", "id=x\n");
    static ModStoreBroken b[8];
    CHECK_EQ_INT(mod_store_unreadable(b, 8), 3);   /* by id */
    CHECK(strcmp(b[0].id, "bare") == 0 && strstr(b[0].why, "mod.ini") != NULL);
    CHECK(strcmp(b[1].id, "newer") == 0 && strstr(b[1].why, "format 9") != NULL);
    CHECK(strcmp(b[2].id, "other") == 0 && strstr(b[2].why, "twk") != NULL);
    CHECK_EQ_INT(mod_store_unreadable(b, 1), 1);
}

/* Remove of a folder that does not read moves it out of mods/, whole, and into no backup (a backup with no card would hide the older ones) */
static void test_an_unreadable_folder_is_set_aside(void)
{
    fresh();
    CHECK(mod_store_install(tweak_zip("a.zip", "twk", "0.1", "track TR1 B one\n"), &got, old, sizeof old, why, sizeof why));
    write_at("mods/newer/mod.ini", "id=newer\nname=Newer\nversion=1\nformat=9\n");
    char to[200] = "";
    CHECK(mod_store_set_aside("newer", to, sizeof to, why, sizeof why));
    CHECK(strcmp(to, "mods_unreadable/newer") == 0 && exists("mods_unreadable/newer/mod.ini") && !exists("mods/newer"));
    CHECK_EQ_INT(backups_of("newer"), 0);
    write_at("mods/newer/readme.txt", "again, no card\n");   /* a second one of that name keeps the first */
    CHECK(mod_store_set_aside("newer", to, sizeof to, why, sizeof why));
    CHECK(strcmp(to, "mods_unreadable/newer-2") == 0 && exists("mods_unreadable/newer/mod.ini") && exists("mods_unreadable/newer-2/readme.txt"));
    CHECK(!mod_store_set_aside("twk", to, sizeof to, why, sizeof why));   /* one that reads is Remove's business */
    CHECK(exists("mods/twk/mod.ini"));
    CHECK(!mod_store_set_aside("gone", to, sizeof to, why, sizeof why));
    CHECK(!mod_store_set_aside("../x", to, sizeof to, why, sizeof why));
}

/* a format 2 mod: the file its files.ini names is not in the zip, the player's CD gives it */
static void test_a_format_2_mod_takes_its_files_from_the_cd(void)
{
    static const char LIGHT[] = "track TR1 B\n";
    char path[700], hash[65], list[200];
    snprintf(path, sizeof path, "%s/SIMDATA/MISC", cd);
    make_dirs(path);
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/LIGHT.TXT", cd);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(LIGHT, f), fclose(f);
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, LIGHT, strlen(LIGHT));
    sha256_hex(&s, hash);
    snprintf(list, sizeof list, "track_light/TR1B.txt = cd SIMDATA/MISC/light.txt %s\n", hash);   /* the CD in another case */
    const ZbEntry e[] = { zb_text("mod.ini", "id=two\nname=Two\nversion=1\nformat=2\n"), zb_text("files.ini", list) };
    const size_t size = zb_build(e, 2, buf, sizeof buf);
    char zip[400];
    snprintf(zip, sizeof zip, "%s/two.zip", zips);
    f = fopen(zip, "wb");
    CHECK(f != NULL && size > 0);
    if (f != NULL) fwrite(buf, 1, size, f), fclose(f);

    fresh();
    mod_store_set_cd(NULL);
    CHECK(!mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "--data") != NULL && !exists("mods/two"));
    mod_store_set_cd(cd);
    CHECK(mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(file_is("mods/two/track_light/TR1B.txt", LIGHT) && file_is("mods/two/mod.ini", "id=two\nname=Two\nversion=1\nformat=2\n"));
    CHECK(!exists("mods/two/files.ini") && !exists("mods/.staging/two"));
    /* a mod in effect with its own copy of the CD's file, as when the install is from the game's menus: the CD's bytes are still the ones taken */
    fresh();
    char over[500];
    snprintf(over, sizeof over, "%s/over/SIMDATA/MISC", base);
    make_dirs(over);
    snprintf(path, sizeof path, "%s/LIGHT.TXT", over);
    f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs("another mod's light\n", f), fclose(f);
    snprintf(over, sizeof over, "%s/over", base);
    const char *dirs[] = { over };
    CHECK(platform_set_mods(cd, dirs, 1));
    CHECK(mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(file_is("mods/two/track_light/TR1B.txt", LIGHT));
    CHECK(platform_set_mods(cd, NULL, 0));
    mod_store_set_cd(NULL);

    if (game != NULL) {   /* the whole path: the command finds the CD by --data */
        fresh();
        char command[1600];
        snprintf(command, sizeof command, "\"%s\" --user \"%s\" --data \"%s\" --install \"%s\"", game, pref, cd, zip);
#ifdef _WIN32   /* cmd takes off the first and the last quote of a command that starts with one */
        char wrapped[sizeof command + 2];
        snprintf(wrapped, sizeof wrapped, "\"%s\"", command);
        snprintf(command, sizeof command, "%s", wrapped);
#endif
        CHECK_EQ_INT(system(command), 0);
        CHECK(file_is("mods/two/track_light/TR1B.txt", LIGHT));
    }
}

/* the zip <zips>/<name>.zip of these entries, its path in `path` */
static void zip_of(const char *name, const ZbEntry *e, int n, char path[400])
{
    const size_t size = zb_build(e, n, buf, sizeof buf);
    snprintf(path, 400, "%s/%s.zip", zips, name);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && size > 0);
    if (f != NULL) fwrite(buf, 1, size, f), fclose(f);
}

static int listed_edition(const char *id)
{
    static char ids[64][EDITION_ID_MAX + 1];
    const int n = edition_list(ids, 64);
    int found = 0;
    for (int i = 0; i < n; i++) found += strcmp(ids[i], id) == 0;
    return found;
}

/* port (BYTES-685): with Editions as mods switched on, one installs when everything it needs is there, is offered and raced from
 * mods/<id>/, and is not the edition in use until the player picks it */
static void test_an_edition_mod_is_installed_with_what_it_needs(void)
{
    edition_mods_set(1);
    fresh();
    const ZbEntry e[] = { zb_text("mod.ini", "id=night\nname=Night\nversion=1\ntype=edition\nneeds=twk,other\n"),
                          zb_text("edition.ini", "name=Night\ncars=rx7\ntracks=city\ntweaks=twk,other\n") };
    char night[400], twk[400], other[400];
    zip_of("night", e, 2, night);
    snprintf(twk, sizeof twk, "%s", tweak_zip("twk.zip", "twk", "0.1", "track TR1 B\n"));
    snprintf(other, sizeof other, "%s", tweak_zip("other.zip", "other", "0.1", "track TR1 B\n"));

    CHECK(!mod_store_install(night, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "twk") != NULL && strstr(why, "other") != NULL);
    CHECK(!exists("mods/night") && !exists("mods_backup"));
    CHECK(mod_store_install(twk, &got, old, sizeof old, why, sizeof why));
    CHECK(!mod_store_install(night, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "other") != NULL && strstr(why, "twk") == NULL);
    CHECK(mod_store_install(other, &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_install(night, &got, old, sizeof old, why, sizeof why));

    CHECK(listed_edition("night") == 1);
    Edition ed;
    CHECK(edition_load("night", &ed, why, sizeof why) && strcmp(ed.name, "Night") == 0);
    CHECK(strcmp(edition_text(), "") == 0);   /* installing picks nothing */
    CHECK(mod_store_used_in("twk") == 1);

    /* it is the mod's: not changed in place, and a new edition of that name takes another id */
    CHECK(!edition_store_rename("night", "Mine", why, sizeof why));
    CHECK(strstr(why, "mod") != NULL && !exists("editions/night.ini"));
    char id[EDITION_ID_MAX + 1];
    CHECK(edition_store_create("Night", id, why, sizeof why) && strcmp(id, "night-2") == 0);
    CHECK(edition_store_duplicate("night", "Copy", id, why, sizeof why));

    CHECK(mod_store_uninstall("night", why, sizeof why));
    CHECK(listed_edition("night") == 0 && !edition_load("night", &ed, why, sizeof why));
}

/* the player's own edition of that id is never covered */
static void test_an_edition_mod_over_the_players_is_refused(void)
{
    edition_mods_set(1);
    fresh();
    use_edition("night", "");
    const ZbEntry e[] = { zb_text("mod.ini", "id=night\nname=Night\nversion=1\ntype=edition\n"),
                          zb_text("edition.ini", "name=Night\ncars=rx7\ntracks=city\n") };
    char path[400];
    zip_of("night", e, 2, path);
    CHECK(!mod_store_install(path, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "already") != NULL && !exists("mods/night"));
}

static void test_a_tournament_mod(void)
{
    edition_mods_set(1);
    fresh();
    const ZbEntry e[] = { zb_text("mod.ini", "id=cup\nname=Cup\nversion=1\ntype=tournament\n"),
                          zb_text("tournament.ini", "name=Cup\nrace=city\n") };
    char path[400];
    zip_of("cup", e, 2, path);
    CHECK(mod_store_install(path, &got, old, sizeof old, why, sizeof why));
    static TournamentIni t;
    CHECK(tournament_load("cup", &t, why, sizeof why) && strcmp(t.name, "Cup") == 0);
    static char ids[64][MOD_INI_ID_MAX + 1];
    const int n = tournament_list(ids, 64);
    int found = 0;
    for (int i = 0; i < n; i++) found += strcmp(ids[i], "cup") == 0;
    CHECK(found == 1);
    CHECK(!tournament_store_save("cup", &t, why, sizeof why));
    CHECK(strstr(why, "mod") != NULL && !exists("tournaments/cup.ini"));
    CHECK(mod_store_uninstall("cup", why, sizeof why));
    CHECK(!tournament_load("cup", &t, why, sizeof why));
}

/* port (BYTES-685): the player's edition made into a mod: the zip in exports/ installs on another player's folder once what it needs
 * is there, and is the edition again */
static void test_an_edition_is_made_into_a_mod(void)
{
    edition_mods_set(1);
    fresh();
    char twk[400];
    snprintf(twk, sizeof twk, "%s", tweak_zip("twk.zip", "twk", "0.3", "track TR1 B\n"));
    CHECK(mod_store_install(twk, &got, old, sizeof old, why, sizeof why));
    use_edition("night", "twk");
    const ModExportCard card = { "night-pack", "1.0", "Ann" };
    char path[MOD_EXPORT_PATH], zip[700];
    CHECK(mod_export(MOD_TYPE_EDITION, "night", &card, path, why, sizeof why));
    CHECK(strcmp(path, "exports/night-pack-1.0.zip") == 0 && exists(path));
    snprintf(zip, sizeof zip, "%s/made.zip", zips);
    {
        char from[700];
        snprintf(from, sizeof from, "%s/%s", pref, path);
        CHECK(rename(from, zip) == 0);
    }
    fresh();   /* another player */
    CHECK(!mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "twk") != NULL);
    CHECK(mod_store_install(twk, &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(strcmp(got.id, "night-pack") == 0 && strcmp(got.author, "Ann") == 0 && got.type == MOD_TYPE_EDITION);
    Edition ed;
    CHECK(edition_load("night-pack", &ed, why, sizeof why) && ed.tweaks == 1 && strcmp(ed.tweak[0], "twk") == 0);
    char made[700];
    snprintf(made, sizeof made, "%s/mods/night-pack/mod.ini", pref);
    char text[600] = "";
    FILE *f = fopen(made, "rb");
    CHECK(f != NULL);
    if (f != NULL) text[fread(text, 1, sizeof text - 1, f)] = '\0', fclose(f);
    CHECK(strstr(text, "needs=twk\n") != NULL && strstr(text, "made_with=twk@0.3\n") != NULL);

    /* refused, and nothing written: an edition that is not there, an id that is no mod's, no version */
    const ModExportCard bad_id = { "Bad Id", "1.0", "" }, no_version = { "ok", "", "" };
    CHECK(!mod_export(MOD_TYPE_EDITION, "nothing", &card, path, why, sizeof why));
    CHECK(!mod_export(MOD_TYPE_EDITION, "night-pack", &bad_id, path, why, sizeof why));
    CHECK(!mod_export(MOD_TYPE_EDITION, "night-pack", &no_version, path, why, sizeof why));
    CHECK(!exists("exports/night-pack-1.0.zip") && !exists("exports/ok-.zip"));
}

static void test_a_tournament_is_made_into_a_mod(void)
{
    edition_mods_set(1);
    fresh();
    static TournamentIni t;
    static const char ini[] = "name=Cup\nrace=city\nrace=coastal\n";
    CHECK(tournament_ini_parse((const uint8_t *)ini, sizeof ini - 1, &t, why, sizeof why));
    CHECK(tournament_store_save("cup", &t, why, sizeof why));
    const ModExportCard card = { "cup", "2", NULL };
    char path[MOD_EXPORT_PATH], zip[700], from[700];
    CHECK(mod_export(MOD_TYPE_TOURNAMENT, "cup", &card, path, why, sizeof why));
    snprintf(from, sizeof from, "%s/%s", pref, path);
    snprintf(zip, sizeof zip, "%s/made_cup.zip", zips);
    CHECK(rename(from, zip) == 0);
    fresh();
    CHECK(mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(tournament_load("cup", &t, why, sizeof why) && t.races == 2);
}

int main(int argc, char **argv)
{
#ifdef TNFS_EDITION_MODS
    CHECK(edition_mods_on());   /* a build with the content pages: the library has the switch on, before any test sets it */
#endif
    game = argc > 1 ? argv[1] : NULL;
    snprintf(base, sizeof base, "%s/tnfs_mod_store_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    snprintf(cd, sizeof cd, "%s/cd", base);
    snprintf(zips, sizeof zips, "%s/zips", base);
    make_dirs(pref), make_dirs(cd), make_dirs(zips);
    setenv("TNFS_PREF_DIR", pref, 1);
    CHECK(mod_set_start(cd, NULL));
    test_install_and_update();
    test_a_format_2_mod_takes_its_files_from_the_cd();
    test_the_same_version_again_says_so();
    test_a_stopped_install_is_cleaned();
#ifndef _WIN32
    test_two_programs_make_the_same_folders();
    test_two_programs_take_turns();
#endif
    test_a_busy_store_is_said();
    test_what_is_never_replaced();
    test_an_edition_mod_is_not_installed_yet();
    test_an_edition_mod_is_installed_with_what_it_needs();
    test_an_edition_mod_over_the_players_is_refused();
    test_a_tournament_mod();
    test_an_edition_is_made_into_a_mod();
    test_a_tournament_is_made_into_a_mod();
    edition_mods_set(0);
    test_mods_not_a_folder();
    test_uninstall_and_restore();
    test_the_last_one_out_comes_back();
    test_the_card_lands_as_mod_ini();
    test_a_card_of_another_id_is_left_alone();
    test_a_track_named_in_tracks_is_on();
    test_the_tree_changes_only_mods();
    test_the_unreadable_are_said();
    test_an_unreadable_folder_is_set_aside();
    mod_set_stop();
    test_rmtree(base);
    test_long_paths();
    return TEST_REPORT();
}

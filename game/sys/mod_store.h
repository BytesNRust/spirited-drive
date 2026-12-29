/* port (dep59 step 2): the mods installed in the player's folder. A mod's zip is checked whole (mod_check_zip) before anything is
 * written, then unpacked into mods/.staging/<id>/ and renamed to mods/<id>/; an update first moves the installed folder to
 * mods_backup/<id>-<version>-<date>/, and the last MOD_BACKUPS_KEPT backups of each id are kept (formats/mod_install.h). Uninstalling moves
 * the folder to a backup too: nothing is deleted but backups past the last three, or when asked for. A failure half way leaves nothing in
 * mods/ but what was there before. Nothing is written outside mods/ and mods_backup/, and no symbolic link is followed (platform.h).
 * One program at a time installs, uninstalls or restores: another waits its turn, some seconds at most, and is then refused with a reason.
 * port (dep59 step 4): installing or restoring a mod only makes it available, and uninstalling changes no edition (one that names it
 * skips it): the editions say which are in use (edition_file.h).
 * port (BYTES-685): an Edition or tournament mod installs only when switched on (edition_mods_set), with every mod it needs installed and
 * no file of the player's of its id. */
#ifndef TNFS_MOD_STORE_H
#define TNFS_MOD_STORE_H

#include "formats/edition_ini.h"
#include "formats/mod_check.h"
#include "formats/mod_ini.h"

#include <stddef.h>

/* The folder of the player's CD the game runs on, for the files a format 2 mod takes from it (mod_expand.h); NULL or "": none. Kept until the next call. */
void mod_store_set_cd(const char *dir);

/* Each returns 1, or 0 with the reason for the player in `why`. */
/* installs or updates the mod in the zip at `zip_path`: its card in `info_out` (NULL: not wanted; cleared on a failure), and the version
 * it replaced in `old_out` ("" when new) */
/* The longest path an installed mod may have, in characters, on Windows (its MAX_PATH is 260, and a player's Windows has no long paths unless it was set up for them); 0 elsewhere, where the paths are not limited. */
#ifdef _WIN32
enum { MOD_STORE_PATH_LIMIT = 240 };
#else
enum { MOD_STORE_PATH_LIMIT = 0 };
#endif

/* Whether every file of `c` fits `limit` characters once installed under `folder` ("mods/.staging/<id>", "mods_backup/<id>-<date>" or "mods/<id>") in the player's folder `user_dir` (limit 0: no limit). 1 when it
 * does; 0 with `why` naming the longest file, its length and what to shorten. */
int mod_store_paths_fit(const ModCheck *c, const char *user_dir, const char *folder, int limit, char *why, size_t why_cap);

int mod_store_install(const char *zip_path, ModInfo *info_out, char *old_out, size_t old_cap, char *why, size_t why_cap);
/* what an install did: a mod that was not there; another version over it; the same version again with the same files (a reinstall); or the same
 * version again with other files (the author did not raise version=; checked on the files the zip has, a file only the folder had is not seen) */
typedef enum { MOD_STORE_NEW, MOD_STORE_UPDATED, MOD_STORE_SAME, MOD_STORE_SAME_CHANGED } ModStoreOutcome;
/* 1 when the last install updated a car or track whose rules changed with it: its records start anew, the old ones are kept (piece_print.h) */
int mod_store_rules_changed(void);
/* mod_store_install, and in `outcome` (NULL: not wanted) which of the four it was */
/* 1 and the card in `info_out` when the zip at `zip_path` is a mod this game would install (made whole first when format 2, with the CD of
 * mod_store_set_cd); 0 with the reason in `why`. Nothing is written. */
int mod_store_check(const char *zip_path, ModInfo *info_out, char *why, size_t why_cap);

/* port (BYTES-685): the mods the zip's card needs that are not installed, in `missing`: 1; 0 with the reason in `why` when the zip is one this
 * game would not install */
int mod_store_missing_needs(const char *zip_path, ModNeeds *missing, char *why, size_t why_cap);
/* The check with no CD (mod_check_no_cd), against the table of the CD's files (cd_files.h); `cd_files` gets how many files the mod takes from it. */
int mod_store_check_no_cd(const char *zip_path, ModInfo *info_out, size_t *cd_files, char *why, size_t why_cap);

int mod_store_install_outcome(const char *zip_path, ModInfo *info_out, char *old_out, size_t old_cap, ModStoreOutcome *outcome, char *why,
                              size_t why_cap);
int mod_store_uninstall(const char *id, char *why, size_t why_cap);
/* the newest backup of `id` back to mods/<id>; an installed one there goes to a backup first */
int mod_store_restore(const char *id, char *why, size_t why_cap);
/* every backup of `id` removed */
int mod_store_drop_backups(const char *id, char *why, size_t why_cap);

typedef struct {
    ModInfo info;
    int active;    /* named by the edition in use (edition_file.h) */
    int backups;   /* how many backups it has */
} ModStoreEntry;
/* the installed mods (folders of mods/ with a card), by id; how many (at most `cap`) */
int mod_store_list(ModStoreEntry *out, int cap);
typedef struct {
    char id[MOD_INI_ID_MAX + 1];   /* the folder's name */
    char why[160];                 /* for the player, in English */
} ModStoreBroken;
/* the folders of mods/ that mod_store_list leaves out (no card, one that does not read, such as a newer format, or one of another id), by id;
 * how many (at most `cap`) */
int mod_store_unreadable(ModStoreBroken *out, int cap);
/* moves one of those out of mods/ to mods_unreadable/, whole (nothing is deleted); where to in `to`. 0 with the reason in `why`, a folder
 * that reads among them */
int mod_store_set_aside(const char *id, char *to, size_t to_cap, char *why, size_t why_cap);
/* port (dep59 step 4b): the mods not installed that still have a backup (the CONTENT screen's "(removed)", which Previous version brings
 * back): each with its newest backup's card and how many backups it has, by id; how many (at most `cap`) */
int mod_store_removed(ModStoreEntry *out, int cap);
/* port (dep59 step 4b): how many editions in editions/ name `id` among their cars, tracks or tweaks ("Used in N editions"); 0 for an id
 * that is not a mod's */
int mod_store_used_in(const char *id);
/* the same editions by id, in order: at most `cap` into `ids`, and how many there are */
int mod_store_used_by(const char *id, char ids[][EDITION_ID_MAX + 1], int cap);

#endif

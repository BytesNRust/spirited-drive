/* The player's data folder: everything in the player folder (the CD copy in gamedata/, saves, replays, config, mods, editions, log). It is the OS's per-user folder
 * ("base") until the player moves it; location.cfg in the base folder (one line, UTF-8, an absolute path) then says where it is, on every system. location.cfg
 * never moves. Order: --user, $TNFS_PREF_DIR (both ignore location.cfg), location.cfg, the base. A pointed folder that is not there while its parent folder is too (a drive
 * unplugged) is MISSING: nothing is created or written there or in the base. All paths are UTF-8; folders are given and returned with or without a trailing separator, and come
 * back with one. A pointed folder the player deleted (its parent is there) counts as no pointer: the base. */
#ifndef TNFS_DATA_FOLDER_H
#define TNFS_DATA_FOLDER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { DATA_FOLDER_PATH = 1200, DATA_FOLDER_WHY = 300 };

#define DATA_FOLDER_POINTER "location.cfg"
#define DATA_FOLDER_MARK ".spirited-drive"   /* in a moved data folder, and what its users lock: a mount point left empty is not taken for the data */

typedef enum {
    DATA_FOLDER_DEFAULT,   /* dir is the base folder */
    DATA_FOLDER_MOVED,     /* dir is where location.cfg says, and it is there */
    DATA_FOLDER_GIVEN,     /* dir is --user's or $TNFS_PREF_DIR's */
    DATA_FOLDER_MISSING,   /* dir is where location.cfg says ("" when it says nothing usable): not there; do not use */
    DATA_FOLDER_NONE       /* the system has no per-user folder */
} DataFolderState;

typedef struct {
    DataFolderState state;
    char dir[DATA_FOLDER_PATH];
    char base[DATA_FOLDER_PATH];   /* where location.cfg is ("" for GIVEN and NONE) */
} DataFolder;

/* user: --user, env: $TNFS_PREF_DIR, base: SDL_GetPrefPath's (each NULL or "": none). Reads only; creates nothing. */
void data_folder_resolve(const char *user, const char *env, const char *base, DataFolder *out);

/* data_folder_resolve with $TNFS_PREF_DIR and the system's own folder (SDL_GetPrefPath, which makes it; not asked when --user or the variable says where) */
void data_folder_find(const char *user, DataFolder *out);

/* A "recompdata" folder beside the program (`install`, with its trailing separator: SDL_GetBasePath) is the player's folder when neither --user (`user`) nor
 * $TNFS_PREF_DIR says one: RecompLauncher keeps the game's data there, and the Manager opened by hand from the install folder must see the same. Sets
 * $TNFS_PREF_DIR to it (so the game, the Manager and what they start agree) and returns 1; 0 and nothing changed otherwise. Call before the player's folder is
 * looked for. */
int data_folder_use_beside(const char *user, const char *install);

/* Writes location.cfg for `dir` atomically (and the mark in `dir`), or removes it when `dir` is the base. `dir` must be an existing folder. 1, or 0 with `why`.
 * This is Setup's "Choose folder" and "use this folder": nothing is copied. */
int data_folder_point(const char *base, const char *dir, char *why, size_t why_cap);

/* Held by the game, the Manager and Studio while they use `dir` (shared, any number at once); the mover takes it alone. NULL when somebody holds it the other way
 * ("busy"), and only then: where no lock can be made (a file system without locks, a folder that is read only or not there) the lock excludes nobody. */
typedef struct DataFolderLock DataFolderLock;
DataFolderLock *data_folder_lock(const char *dir);             /* shared */
DataFolderLock *data_folder_lock_alone(const char *dir);       /* nobody else: release your own shared lock first */
DataFolderLock *data_folder_lock_alone_wait(const char *dir, int ms);   /* the same, waiting up to `ms` for the others to end */
void data_folder_unlock(DataFolderLock *lock);                 /* NULL: nothing */

/* ---- the mover (PR A2) ---- */

typedef enum {
    DATA_DEST_REFUSED,     /* why says (inside the data folder or the program's folder, not writable, paths too long, no room) */
    DATA_DEST_EMPTY,       /* move into it */
    DATA_DEST_SUBFOLDER,   /* it has other files: the move goes into its "Spirited Drive" subfolder, `target` says */
    DATA_DEST_HAS_DATA     /* it already holds game data: only "use this folder" (data_folder_point), never a merge */
} DataDest;

/* What choosing `dest` would do, moving from `from`. `program` is the folder of the running program (refused), NULL for none. `target` gets the folder that would
 * hold the data. Writes and reads a test file in `dest`, leaves nothing behind. */
DataDest data_folder_check(const char *from, const char *dest, const char *program, char *target, size_t target_cap, char *why, size_t why_cap);

typedef enum { DATA_MOVE_RUNNING, DATA_MOVE_DONE, DATA_MOVE_CANCELLED, DATA_MOVE_FAILED } DataMoveState;

typedef struct {
    uint64_t bytes_done, bytes_total;
    int files_done, files_total;
    int removing;              /* the copy is verified and location.cfg written: the old files are being deleted (cancel does nothing now) */
    uint64_t freed;            /* bytes deleted from the old folder, when DONE */
    char why[DATA_FOLDER_WHY];   /* FAILED */
} DataMoveProgress;

/* Moves `from` to `target` (data_folder_check's): copy, verify every file, write location.cfg, then delete only what was copied and verified. NULL with `why` when
 * it cannot start (refused, busy: a program holds `from`). No thread: each data_folder_move_step does a small slice (a few MB at most), call it every frame. */
typedef struct DataMove DataMove;
DataMove *data_folder_move_start(const char *base, const char *from, const char *target, char *why, size_t why_cap);
DataMoveState data_folder_move_step(DataMove *move, DataMoveProgress *progress);
void data_folder_move_cancel(DataMove *move);   /* before `removing`: the half copy goes, `from` stays the data folder */
void data_folder_move_free(DataMove *move);     /* also cancels a running one */

#ifdef __cplusplus
}
#endif

#endif

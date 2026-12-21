/* The workspace: one folder with cars/ and tracks/ in it (<workspace>/cars/<kit>, <workspace>/tracks/<id>), chosen once in the File menu and kept in a small file
 * beside the recent projects. With one set, Open and New start in it and the start screen lists what it holds. Optional: with none, Studio asks the system
 * where to start, as before. Pure C: the "is this folder a project" question is passed in, so the tests answer it themselves. */
#ifndef TNFS_EDITOR_WORKSPACE_H
#define TNFS_EDITOR_WORKSPACE_H

#include <stddef.h>

enum { WORKSPACE_KIND_CAR = 0, WORKSPACE_KIND_TRACK = 1 };
enum { WORKSPACE_LIST = 96, WORKSPACE_NAME = 96 };

/* what the workspace holds: the names of the folders in cars/ and tracks/ that are projects, sorted without regard to case; a folder past WORKSPACE_LIST is left out */
typedef struct {
    char car[WORKSPACE_LIST][WORKSPACE_NAME];
    int cars;
    char track[WORKSPACE_LIST][WORKSPACE_NAME];
    int tracks;
} WorkspaceList;

/* the question "is `dir` a project of this kind" (WORKSPACE_KIND_*) */
typedef int (*WorkspacePresent)(const char *dir, int kind);

/* The folder `dir` made ready: it must be a folder; cars/ and tracks/ are made in it when missing. 1 when it is; 0 with `why` set. */
int workspace_prepare(const char *dir, char *why, size_t why_cap);

/* The default workspace, used while the player has chosen none: "Spirited Drive Studio" in their documents folder `docs` (with or without a trailing slash). 0 and "" with no
 * documents folder or when it does not fit. workspace_make makes that folder (its parent must be there) and prepares it: only the first project needs it on disk. */
int workspace_default_dir(const char *docs, char *out, size_t cap);
int workspace_make(const char *dir, char *why, size_t why_cap);

/* The projects in cars/ and tracks/ of `dir`. */
void workspace_scan(const char *dir, WorkspacePresent present, WorkspaceList *out);

/* <dir>/cars/<name> or <dir>/tracks/<name> into `out`; 0 when it does not fit */
int workspace_path(const char *dir, int kind, const char *name, char *out, size_t cap);

/* Where a folder dialog of `kind` starts: the workspace's cars/ or tracks/ when there is a workspace, else the folder that holds the project that is open (`open_dir`'s
 * parent), else "" (the system's own place). */
void workspace_start_dir(const char *dir, int kind, const char *open_dir, char *out, size_t cap);

/* The kept choice: the workspace folder ("" for none) and whether the offer to choose one was put aside. A missing file is no workspace and not put aside. */
void workspace_load(const char *file, char *dir, size_t cap, int *put_aside);
int workspace_save(const char *file, const char *dir, int put_aside);

/* The game repo's data/ folder, the third kept setting ("repo data<TAB><path>" in the same file, set by hand or by app_repo_data_set): where Copy to game repo writes. "" for none: the
 * copy action stays hidden. workspace_save keeps it as it is; workspace_save_repo changes it and keeps the others. 1 when written. */
void workspace_load_repo(const char *file, char *repo, size_t cap);
int workspace_save_repo(const char *file, const char *repo);

/* Developer mode, the fourth kept setting ("developer<TAB>0|1"): -1 when the file does not say (never chosen), else 0 or 1. The other saves keep it; workspace_save_developer changes it
 * and keeps theirs. 1 when written. */
int workspace_load_developer(const char *file);
int workspace_save_developer(const char *file, int on);

/* The folders of the player's game copies ("source <key><TAB><path>", key tnfs, aw6, nfs3 or od1; editor/sources.h): "" for none. The other saves keep them. 1 when written. */
void workspace_load_source(const char *file, const char *key, char *out, size_t cap);
int workspace_save_source(const char *file, const char *key, const char *path);
/* The first start's question about the CD's folder was put aside ("cd put aside<TAB>1"). */
int workspace_load_cd_aside(const char *file);
int workspace_save_cd_aside(const char *file, int aside);

/* The id a name makes (a mod's id: a-z, 0-9 and '-', up to `max` characters): lower case, every run of anything else one '-', none first or last. 0 when nothing is left. */
int workspace_id_from_name(const char *name, char *id, size_t cap, size_t max);

#endif

/* The Library's data (Studio M2, notes/studio-m2-plan-2026-12-12.md): one row per project of the workspace (cars/, tracks/, tweaks/): its kind, name, origin and state, read from the
 * project's own files without opening it. Pure C; no window, no format change. Origin (glossary): Retouch = a tweak of an original (replaces it), Clone = a copy of an original that
 * sits beside it (a car or a track whose studio/origin.ini says origin=clone), Imported = a track made from another program's (project.ini source=aw6), New = anything else. State: Draft, Valid (the last Check found no problem and nothing
 * changed since: <project>/studio/check.ini, Studio's own file, never in the zip), Tested (drive_state.h's state.ini holds the hash of the zip in build/),
 * Packed (check.ini holds the hash of the zip last made to share, still there and newer than every file of the project). */
#ifndef TNFS_EDITOR_LIBRARY_H
#define TNFS_EDITOR_LIBRARY_H

#include <stddef.h>

enum { LIBRARY_KIND_CAR = 0, LIBRARY_KIND_TRACK = 1 };
enum { LIBRARY_ORIGIN_NEW = 0, LIBRARY_ORIGIN_RETOUCH, LIBRARY_ORIGIN_CLONE, LIBRARY_ORIGIN_IMPORTED };
enum { LIBRARY_STATE_DRAFT = 0, LIBRARY_STATE_VALID, LIBRARY_STATE_TESTED, LIBRARY_STATE_PACKED };
enum { LIBRARY_NAME = 96, LIBRARY_PATH = 1024, LIBRARY_MAX = 256 };

typedef struct {
    int kind;                  /* LIBRARY_KIND_* */
    int origin;                /* LIBRARY_ORIGIN_* */
    int state;                 /* LIBRARY_STATE_* */
    char id[LIBRARY_NAME];     /* the folder's name */
    char name[LIBRARY_NAME];   /* the card's name= when it has one, else the id */
    char dir[LIBRARY_PATH];    /* the project's folder */
    char edits[LIBRARY_PATH];  /* a Retouch's working copy (cars/<kit>, tracks/<STEM>), "" when there is none */
    char base[64];             /* the original or piece it was made from (studio/origin.ini's base=), "" when not recorded */
    char zip[128];             /* the zip last made to share, "" when none was */
    long zip_time;             /* when it was made */
    int copy;                  /* 1: this row is a working copy whose tweak is not there: a Retouch, opened by its folder */
} LibraryRow;

/* The chosen row's line: "from F512TR · Draft · no zip yet", or "... · last zip coastal-1.0.zip, 2026-12-17". Reads no file. */
void library_detail(const LibraryRow *r, char *out, size_t cap);

/* The projects of <workspace>/cars, /tracks and /tweaks, sorted by kind then name without regard to case; at most `cap`. A folder that is none (no mod.ini, project.ini nor original.ini) is left
 * out, and so are Studio's passing folders (*.piece, *.project, *.making, *.exporting). A Retouch's working copy is part of the tweak's row (`edits`) while that tweak is there. Returns how many. */
int library_scan(const char *workspace, LibraryRow *rows, int cap);

/* The row the Library shows for the project in `dir` (a working copy's is its tweak's row); 0 when `dir` is no project. Reads the project's files: not for every frame. */
int library_row(const char *dir, LibraryRow *r);

/* Counts what can change a row's state (a Check, a zip made to share, a Save, a drive): whoever keeps a row reads it again when the count moves. */
unsigned library_changes(void);
void library_changed(void);

/* 1 when `dir` is the folder of the row, or of its working copy, however it is spelled. Looks at the disk. */
int library_row_is(const LibraryRow *r, const char *dir);

/* Puts the rows of the recently opened projects first, in the order of `recent` (their folders, the last opened first); the others keep theirs. */
void library_sort_recent(LibraryRow *rows, int n, const char *const *recent, int count);

/* Records the result of a Check (`problems` found, now): <dir>/studio/check.ini. 1 when written. */
int library_check_save(const char *dir, int problems, long now);

/* Records that the zip `zip` (a file of <dir>/build/) was made to share, now: the Library says Packed while that file is the same and no file of the project is newer. 1 when written. */
int library_packed_save(const char *dir, const char *zip, long now);

/* Records that a track project was made as a copy of an original's road (<dir>/studio/origin.ini, `base` the original's stem): the Library calls it a Clone. Nothing else says so: a track made
 * from an original and one made empty are the same files. 1 when written. */
int library_origin_save_clone(const char *dir, const char *base);

/* The state of the project in `dir` (see above); a project never checked or changed since its Check is Draft. */
int library_state(const char *dir);

/* "Car", "Track"; "New", "Retouch", "Clone", "Imported"; "Draft", "Ready" (checked, or driven), "Delivered" (the zip to share is made) */
const char *library_kind_name(int kind);
const char *library_origin_name(int origin);
const char *library_state_name(int state);

#endif

/* The Track light window's session on the new light file (light_track.h): one file of one track, data/track_light/<TRACK>.txt, open for tuning: the working copy, what was on
 * disk when it was opened or last saved, and the rules of Save. Save writes only <light folder>/track_light/<TRACK>.txt, and only into a light folder that has a track_light/ and
 * is not under an `original/` folder (the CD's data is only read); there is no other write. The file does not say how many nodes the track has: the caller gives the TRI's
 * count (original_track_nodes). Pure C and POSIX files, no window. */
#ifndef TNFS_EDITOR_LIGHT_TRACK_SESSION_H
#define TNFS_EDITOR_LIGHT_TRACK_SESSION_H

#include "light_brush.h"
#include "light_track.h"

#include <stddef.h>

enum { LIGHT_TRACK_SESSION_PATH = 4096 };

typedef struct {
    char dir[LIGHT_TRACK_SESSION_PATH];   /* the light folder: the one whose track_light/ is tuned */
    char track[16];
    unsigned nodes;
    int engine;                           /* 2: the file is the second light engine's, <TRACK>.engine2.txt (light_track_session_set_engine); else today's */
    char file_path[LIGHT_TRACK_SESSION_PATH];   /* set by light_track_session_open_file: the file itself, outside a light folder (dir is "") */
    int has_file;                         /* 0 when the folder has no file for this track (TR5's light is made in code): nothing to edit or save */
    LightTrack file;                      /* the working copy; edit it with light_track_set_*; valid only with has_file */
    char *loaded;                         /* the file's bytes as read or last saved */
    size_t loaded_size;
    LightUndo undo;                       /* the changes that can be undone (light_brush.h); Revert and close drop them */
    char *last;                           /* the working copy's text after the last change seen: what the next one's Undo goes back to */
    size_t last_size;
    unsigned saves;                       /* counts Saves: the saved file is what Before shows */
    int dirty_known, dirty_value;         /* light_track_session_dirty's answer, kept until the next change (it formats the whole file): light_track_session_changed drops it */
} LightTrackSession;

/* Opens <dir>/track_light/<TRACK>.txt for a track of `nodes` nodes. 1 when the folder is a light folder; with no file there, has_file is 0 and `why` says so. 0 with `why` when the
 * folder has no track_light/ or is under an `original/` folder, the track is not a name of A-Z and 0-9 ending in a digit, there are no nodes, or the file is not the light file of that track. */
int light_track_session_open(LightTrackSession *s, const char *dir, const char *track, unsigned nodes, char *why, size_t cap);
/* Opens the one file at `path`, under the name `track` (the photo's and the drive's), for a track of `nodes` nodes: a whole-track kit's stage keeps its light beside it, and
 * its `track` line names the CD track it was copied from, so neither the folder rules nor that line are checked, and Save writes the file back where it is. 1, or 0 with `why`
 * (no file there, or it is not a light file). */
int light_track_session_open_file(LightTrackSession *s, const char *path, const char *track, unsigned nodes, char *why, size_t cap);
void light_track_session_close(LightTrackSession *s);
/* The file of the light engine `engine` (1 or 2) takes the place of the open one: today's <name>.txt, or <name>.engine2.txt beside it, which is made and written the first time
 * from today's by the conversion (light_engine_file.h). 1, or 0 with `why` and the session as it was: with unsaved changes, or when the file cannot be read or made.
 * Without a file the engine is only noted. */
int light_track_session_set_engine(LightTrackSession *s, int engine, char *why, size_t cap);

/* The folder's rules alone: 1 when `dir` is a light folder (has a track_light/, is not under original/), else 0 with `why`. */
int light_track_session_check_folder(const char *dir, char *why, size_t cap);

/* The file's path in the light folder, "" without a file. */
void light_track_session_path(const LightTrackSession *s, char *out, size_t cap);
/* The working copy's bytes (malloc'd, NUL-terminated; NULL without a file or out of memory), as the jobs take them. */
char *light_track_session_text(const LightTrackSession *s, size_t *size);
/* the same with the `track` line naming the session's track: the game ignores a file that names another, and a whole track's light.txt names the CD's track it was made from
 * (the build renames it in the piece). For the copy a running game reads. */
char *light_track_session_drive_text(const LightTrackSession *s, size_t *size);
/* 1 when the working copy is not what is on disk (the bytes differ). Asked every frame by the title and the Save button: the answer is kept until light_track_session_changed. */
int light_track_session_dirty(const LightTrackSession *s);
/* The working copy changed (an edit through light_track.h, a Revert): the kept answer of Dirty is dropped. */
void light_track_session_changed(LightTrackSession *s);
/* A list's change is in the working copy: it can be undone (light_undo_keep's gesture). */
void light_track_session_record(LightTrackSession *s, unsigned gesture);
/* The working copy changed in a way that keeps its own history (a stroke, an Undo). */
void light_track_session_seen(LightTrackSession *s);
/* The working copy goes back to what was read or last saved. */
void light_track_session_revert(LightTrackSession *s);
/* A node of the photo kept inside the road: 0 .. nodes-1 (0 without a file). */
unsigned light_track_session_clamp_node(const LightTrackSession *s, long node);
/* Writes the working copy as the file (a temporary file next to it, then a rename) and makes it the new baseline. 1, or 0 with `why`; the file on disk is then as it was. */
int light_track_session_save(LightTrackSession *s, char *why, size_t cap);

#endif

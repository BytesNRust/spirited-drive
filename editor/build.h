/* The editor's two outputs: the package (the zip the game installs) built from a project's source, and the install of that zip. The source is
 * never edited by a build, and the installed content is never touched in place: the game's own installer does the install. */
#ifndef TNFS_TRACK_EDITOR_BUILD_H
#define TNFS_TRACK_EDITOR_BUILD_H

#include "formats/track_gen.h"
#include "project.h"

#include <stddef.h>

/* Builds <dir>/build/<id>.zip from the project and its trace: the road's nodes (refused while a node breaks a limit), turned into the TRI of
 * track_template_generic (no CD byte), the INFO of a generic piece and the stage's art (project.ini's art=, a FAM), and the card, checked the
 * way the game checks a track piece. 1 with `zip` the path written; 0 with `why` naming the fault otherwise. */
int build_project(const char *dir, const Project *p, const Trace *t, char *zip, size_t zip_cap, char *why, size_t why_cap);

/* Build's road file (the TRI, its objects placed) in memory, with no file read or written: the live view makes it at each edit. The objects' pictures are
 * the art's (build_scenery_pictures, read once). 1 with `tri` (malloc'd, `len` bytes); 0 with `why`. */
int build_road_tri(const Trace *t, const TrackSceneryPicture *pictures, int picture_count, uint8_t **tri, size_t *len, char *why, size_t why_cap);
/* the pictures of the project's art (read from its file): their count, up to `cap`; -1 with `why` */
int build_scenery_pictures(const Project *p, const char *dir, TrackSceneryPicture *out, int cap, char *why, size_t why_cap);

/* What Build refuses of the road's nodes, in its words: a node past a red limit (turn, radius, barrier, bank: Problems' red rows), then what
 * the generator itself refuses (too near or too far from the node before, a barrier past its byte, the node count: track_generate_check_turned).
 * 1 when Build takes them; 0 with `why`. The editor runs it on every recompute, so Problems shows a refusal before Build. */
int build_road_check(const TrackGenNode *nodes, int count, int circuit, char *why, size_t why_cap);

/* The card (mod.ini) of the piece: its keys the generator writes, the project's edge= and the author line, checked by the game's own parser. 1 with
 * `text` (`*len` bytes) and the parse in `info`; 0 with `why`. */
int build_card(const Project *p, double length_m, int circuit, uint8_t *text, size_t cap, size_t *len, ModInfo *info, char *why, size_t why_cap);

/* Installs `zip` into the player folder `user_dir` the way the game's own installer does (`tnfs --user DIR --install ZIP`), by running the
 * game. 1 when it exits 0; 0 with `why` otherwise. */
int install_zip(const char *game, const char *zip, const char *user_dir, char *why, size_t why_cap);

/* The shell command that does the same install by hand (what Windows prints, where the editor does not run the game itself): `GAME --user DIR
 * --install ZIP`, or `GAME --install ZIP` when `user_dir` is empty (the game then installs into its own player folder). */
void install_command_text(const char *game, const char *zip, const char *user_dir, char *out, size_t cap);

#endif

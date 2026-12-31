/* port (BYTES-728): a saved '26 Series game, a plain file in the player's folder (NAME.SER): the progress of every series that has any, one
 * `[id]` section each in the progress file's own words. `ids` are the series there are. */
#ifndef TNFS_SERIES_GAME_H
#define TNFS_SERIES_GAME_H

/* 1 when any of the series has a race run or a place kept */
int series_game_in_play(const char *const *ids, int n);
/* 1 when saved; 0 with nothing in play too */
int series_game_save(const char *name, const char *const *ids, int n);
/* 1 when loaded: the series of the file as it has them, the others of `ids` at a start; 0 and nothing changed when it is not a good file */
int series_game_load(const char *name, const char *const *ids, int n);
/* what the file holds, for the line under the list: its series, and how many of them have been finished */
int series_game_summary(const char *name, int *series, int *finished);

#endif

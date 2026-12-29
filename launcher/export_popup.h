/* port (BYTES-685): the "Make a mod" popup of the Editions and Tournaments pages: the mod's id, version and author */
#ifndef TNFS_EXPORT_POPUP_H
#define TNFS_EXPORT_POPUP_H

/* opened from a button: the fields start as `id`, "1.0" and the author last typed */
void export_popup_open(const char *id);
/* drawn every frame; true the frame OK is pressed, with what was typed */
bool export_popup(const char **id, const char **version, const char **author);
/* under the page: where the zip went, when `path` (under the player folder) is not "" */
void export_popup_done(const char *path);

#endif

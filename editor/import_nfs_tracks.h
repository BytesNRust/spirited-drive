// Import on My projects, the Need for Speed tracks tab (studio/nfs2.h, studio/nfs3.h): a row for each track of the player's discs, the ticked ones made into circuit
// projects one at a time.
#ifndef TNFS_EDITOR_IMPORT_NFS_TRACKS_H
#define TNFS_EDITOR_IMPORT_NFS_TRACKS_H

extern "C" {
#include "app.h"
}

// the tab above Close: the disc is read the first time it is drawn after nfs_tracks_free
void nfs_tracks_tab(App *a);
// one ticked row, while a->import_running (which it clears with the last)
void nfs_tracks_import_one(App *a);
void nfs_tracks_free();
// waits for a track still being imported (Studio is closing)
void nfs_tracks_close();

#endif

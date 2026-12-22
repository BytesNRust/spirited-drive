// Import on My projects, the Need for Speed III tracks tab (studio/nfs3.h): a row for each track of the player's disc, the ticked ones made into circuit
// projects one at a time.
#ifndef TNFS_EDITOR_IMPORT_NFS3_TRACKS_H
#define TNFS_EDITOR_IMPORT_NFS3_TRACKS_H

extern "C" {
#include "app.h"
}

// the tab above Close: the disc is read the first time it is drawn after nfs3_tracks_free
void nfs3_tracks_tab(App *a);
// one ticked row, while a->import_running (which it clears with the last)
void nfs3_tracks_import_one(App *a);
void nfs3_tracks_free();

#endif

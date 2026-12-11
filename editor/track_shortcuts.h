// The track room's keys (N, I, X, [ ] ... and Cmd+S/Z/C/V) and the test for "this edit is done", moved out of ui.cpp.
#ifndef TNFS_TRACK_EDITOR_TRACK_SHORTCUTS_H
#define TNFS_TRACK_EDITOR_TRACK_SHORTCUTS_H

extern "C" {
#include "app.h"
}

void shortcuts(App *a);            // when no text field has the keyboard
void track_command_keys(App *a);   // Save, Undo, Redo, Copy, Paste, Cut, Select all
bool track_edit_done();            // a track's edit is one step to undo once it is done

#endif

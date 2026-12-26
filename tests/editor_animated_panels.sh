#!/bin/sh
# A panel that draws from the clock moves by itself, and a window at rest draws only twice a second (editor/idle.h): such a panel must be named in app_animating (editor/idle.c) or it
# would stutter at 2 frames a second. This fails when a file of editor/ uses the clock (ImGui::GetTime, SDL_GetTicks, DeltaTime) and is not one of the two listed, each with its entry in
# a clock only read as a time stamp (a->tmask_now = ImGui::GetTime(), the Track masks poll's) draws nothing and is let through. app_animating: model_panel.cpp (Auto-rotate, Slow wheels, police lights) and preview_panel.cpp (police lights). A new one: add it to app_animating, then to the list here.
# usage: editor_animated_panels.sh REPO
set -u
repo=$1
# status_bar.cpp: its spinner turns only while a job runs, and the main loop already holds the frame rate for every one of them
# main_menu.cpp: the same spinner, in the window that waits for a car to be built
# import_popup.cpp, import_nfs_tracks.cpp, zip_dialog.cpp, wizard_popup.cpp, drive_panel.cpp: the spinner of an import, a zip, a new project or a track build in a thread; the main loop holds the frame rate while one is (busy)
# library_window.cpp: the spinner of the workspace read, which the main loop holds the frame rate for (library_window_reading)
known="model_panel.cpp preview_panel.cpp status_bar.cpp main_menu.cpp import_popup.cpp import_nfs_tracks.cpp zip_dialog.cpp wizard_popup.cpp library_window.cpp drive_panel.cpp catalogue_panel.cpp"
found=""
for f in "$repo"/editor/*.cpp; do
    b=$(basename "$f")
    case " $known " in *" $b "*) continue;; esac
    grep -nE 'ImGui::GetTime\(\)|SDL_GetTicks\(|DeltaTime' "$f" | grep -vE 'tmask_now = ' > /dev/null 2>&1 && found="$found $b"
done
if [ -n "$found" ]; then
    echo "FAIL: a panel draws from the clock but is not named in app_animating (editor/idle.c), so a window at rest draws it twice a second:$found" >&2
    exit 1
fi
echo "editor_animated_panels: ok"

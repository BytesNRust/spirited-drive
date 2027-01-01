# The one setup of a capture shown to the owner: Restomod's defaults, 16:9, every detail and effect on, the outside chase camera with the whole car in view.
# Source it, then call capture_preset USERDIR (a scratch player folder: it is made and its settings written) before the game runs:
#   . tools/capture_preset.sh; capture_preset "$work/user"
#   TNFS_LIGHT_TIME=dusk "$tnfs" --data original --user "$work/user" --drive CY1 --node 40 --screenshot "$work/a.ppm"
# A TNFS_ variable already set stays (the change under test may need another hour, weather or camera: say so in the caption, and name the real hour).
# Not set by it: the track, the node and the car. A capture that departs from the preset says why.
# A test that names its own hour, camera and weather (in its cfg or on the run) calls capture_preset_files: the same player folder, no variable set.
capture_preset_files() {
    mkdir -p "$1" || return 1
    printf 'profile=restomod\n' > "$1/port.cfg" || return 1
    # Restomod's defaults are all on; these four are pinned so a capture does not follow the display or the machine's cores
    printf 'format=16:9\nrender_scale=2\nlight_effects=1\nview_ultra=1\n' > "$1/restomod.cfg" || return 1
}
capture_preset() {
    capture_preset_files "$1" || return 1
    export TNFS_VIEW="${TNFS_VIEW:-2}" TNFS_LIGHT_TIME="${TNFS_LIGHT_TIME:-day}" TNFS_WEATHER="${TNFS_WEATHER:-clear}" TNFS_AUTOPILOT=1 TNFS_FRAMES="${TNFS_FRAMES:-1}" \
        TNFS_NO_SEND=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
}

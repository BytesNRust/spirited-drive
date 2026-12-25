#!/bin/sh
# Studio's Drive panel on a cloned track (a whole CD track): the same Drive, Stop and car pick as a track made from scratch; Drive builds the piece and runs the game on it.
# Usage: editor_kit_drive_panel.sh <tnfs-track-editor> <tnfs-studio>
# Runs on the synthetic disc of tests/track_kit_fixture.sh with a stand-in game that notes what it was asked. Prints SKIP when the python modules are missing.
set -u

editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
fail() { echo "FAIL: $*" >&2; exit 1; }
. "$(dirname "$0")/track_kit_fixture.sh"   # makes $data and $port

mkdir -p "$work/ws/tracks" "$work/u"
kit=$work/ws/tracks/my-road
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || fail "cannot make the clone: $(cat "$work/log")"

cat >"$work/standin" <<SH
#!/bin/sh
printf '%s\n' "\$*" >>"$work/asked"
SH
chmod +x "$work/standin"

perl -e 'alarm 120; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --game "$work/standin" --window 1280x800 --frames 6 \
    --steps "patience:5,ui-focus:Drive,ui-click:drive_panel_go,drive-wait:30000" >"$work/log" 2>&1 || fail "Drive from the panel: $(tail -8 "$work/log")"
[ -f "$kit/build/my-road.zip" ] || fail "Drive built nothing"
grep -q -- '--install .*my-road\.zip' "$work/asked" || fail "the track was not installed: $(cat "$work/asked")"
grep -v -- '--install' "$work/asked" | grep -q 'my-road' || fail "the game was not run on the track: $(cat "$work/asked")"
echo OK

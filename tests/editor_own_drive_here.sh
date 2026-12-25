#!/bin/sh
# Drive from here on a track made from scratch, with no CD (tests/track_kit_fixture.sh) and a stand-in game: the Node window's button runs a time trial on the
# project as it is now, the car put at the node the window shows (kept inside the raced part of a stage).
# usage: editor_own_drive_here.sh EDITOR STUDIO
set -u
editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"

cat > "$work/standin" <<GAME
#!/bin/sh
echo "args \$*" >> "$work/game.log"
echo "env stage=\${TNFS_DRIVE_STAGE:-} node=\${TNFS_START_NODE:-}" >> "$work/game.log"
GAME
chmod +x "$work/standin"
"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || { fail "New project: $(cat "$work/log")"; exit 1; }

drive() {   # POINT
    : > "$work/game.log"
    "$editor" "$work/p" --user "$work/u" --cd "$data" --port-data "$port" --game "$work/standin" --window 1280x960 --frames 6 --select "$1" \
        --steps "patience:5,ui-focus:Node,patience:5,ui-click:node_drive_here,drive-wait:30000" >"$work/log" 2>&1
}
node_of() { sed -n 's/^env stage=1 node=\([0-9][0-9]*\)$/\1/p' "$work/game.log" | tail -1; }

drive 0 || fail "Drive from the first point: $(tail -12 "$work/log")"
[ "$(node_of)" = 12 ] || fail "at the start the car is kept in the raced part: $(cat "$work/game.log")"
drive 4 || fail "Drive from a middle point: $(tail -12 "$work/log")"
[ "$(node_of)" -gt 12 ] 2>/dev/null || fail "the car is not at the point's node: $(cat "$work/game.log")"

[ "$failures" -eq 0 ] || exit 1
echo "ok"

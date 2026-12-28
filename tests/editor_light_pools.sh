#!/bin/sh
# The Tunnels table shades what does nothing: Reach where no lamp texture of the road lies in the tunnel's nodes, Lamps in a hall without one (in a plain tunnel it still sets the car's blink).
# A shaded value takes no typing, so the saved file does not get it. No CD data and no real game: a fake TRI and a fake game. Lamp textures: AL1 has none of its own; a slot 38 mask with
# yellow in the light folder gives it pools where the fake road uses that slot (segment 12, nodes 48..51).
# usage: editor_light_pools.sh EDITOR MAKE_FAKE_TRI PNG_WITH_YELLOW
set -u
editor=$1 make_tri=$2 yellow=$3
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
mkdir -p "$work/cd/SIMDATA/MISC" "$work/tmp"
"$make_tri" "$work/cd/SIMDATA/MISC/AL1.TRI" 30 12:38 || { echo "FAIL: no fake TRI" >&2; exit 1; }
export TMPDIR="$work/tmp/"
printf '#!/bin/sh\n' > "$work/fake_game" && chmod +x "$work/fake_game"
fresh() {
    rm -rf "$work/light" "$work/u"
    mkdir -p "$work/light/track_light" "$work/u"
    printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\ntunnel 40 55\ntunnel 60 71 lit\n\ntime B\n' > "$work/light/track_light/AL1.txt"
}
studio() { "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --user "$work/u" --ask light --window 1280x800 --frames 4 "$@" > "$work/log" 2>&1; }
type_in() {   # type_in SHOW ROW VALUE: a value typed in that row's Day cell, then Save
    studio --steps "light-idle:600,ui-click:time_B,light-idle:600,ui-click:tab_tunnels,ui-click:show_$1,ui-click:${2}_day,ui-text:$3,key:Return,ui-click:save,light-idle:600" || fail "typing $1 in $2: $(tail -3 "$work/log")"
}
has() { grep -q "$1" "$work/light/track_light/AL1.txt"; }

# rows: tunnel0 = 10..20, tunnel1 = 40..55, tunnel2 = the hall 60..71
fresh; type_in lamps tunnel0 50; has 'tunnel_look 10 20 lamps 50' || fail "a plain tunnel's Lamps (the car's blink) must take a value"
fresh; type_in lamps tunnel2 50; has 'lamps' && fail "a hall with no lamp texture: Lamps is shaded"
fresh; type_in reach tunnel0 3; has 'reach' && fail "a tunnel with no lamp texture: Reach is shaded"
fresh; type_in reach tunneldefault 3; has 'reach' && fail "a track with no lamp texture: the default row's Reach is shaded"
fresh; mkdir -p "$work/light/track_masks/AL1" && cp "$yellow" "$work/light/track_masks/AL1/slot_38.png"; type_in reach tunnel1 3
has 'tunnel_look 40 55 reach 3' || fail "a tunnel with a lamp texture takes Reach: $(cat "$work/light/track_light/AL1.txt")"
mkdir -p "$work/light/track_masks/AL1"; type_in reach tunnel0 3; has 'tunnel_look 10 20' && fail "the other tunnel has no lamp texture: still shaded"
type_in reach tunneldefault 3; has 'tunnel_look reach 3' || fail "the default row's Reach, with a lamp texture in a tunnel"

[ "$failures" -eq 0 ] && echo "editor_light_pools: ok"
exit "$failures"

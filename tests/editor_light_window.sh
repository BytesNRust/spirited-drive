#!/bin/sh
# The Track light window, headless (--ask light): it opens on a light folder, takes the photo of the working copy through the game (a fake one here, which records the
# light files it was given), and leaves the folder as it was; a folder with no track_light/ leaves the start screen up with the reason. No CD data and no real game.
# usage: editor_light_window.sh EDITOR REPO MAKE_FAKE_TRI [PART]
# PART a..f runs one sixth of the flows, all runs the six: ctest runs a..f side by side (the whole took ten minutes alone, the editor paints a frame in software here).
# Each part that goes on from the file as an earlier flow left it starts from that file, written out below (fixture); a..f together check what the one long run checked.
set -u
editor=$1 repo=$2 make_tri=$3 part=${4:-all}
runs() { [ "$part" = all ] || [ "$part" = "$1" ]; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

mkdir -p "$work/light/track_light" "$work/cd/SIMDATA/MISC" "$work/bare" "$work/tmp"
"$make_tri" "$work/cd/SIMDATA/MISC/AL1.TRI" 30 15:38 || { echo "FAIL: no fake TRI" >&2; exit 1; }   # the Studio reads the track's node count from the TRI: 30 segments are 120 nodes; segment 15 (nodes 60..63) wears slot 38, a lamp texture once a mask says so
export TMPDIR="$work/tmp/"
# AL1's light file in the new format: two tunnels (the second with a look of its own at day), a day sun
cat > "$work/light/track_light/AL1.txt" <<'TXT'
# tnfs track light 2
track AL1
tunnel 10 20
tunnel 60 71

time B
  sun 150 50 55
  tunnel_look 100
  tunnel_look 60 71 90 lamps 150
TXT
cat > "$work/fake_game" <<'SH'
#!/bin/sh
shot= mods=
while [ $# -gt 0 ]; do case $1 in --screenshot) shot=$2; shift;; --mods) mods=$2; shift;; esac; shift; done
{ echo "time=$TNFS_LIGHT_TIME view=$TNFS_VIEW nohud=${TNFS_NO_HUD:-0}${TNFS_LIGHT_ENGINE:+ engine=$TNFS_LIGHT_ENGINE}"; head -2 "$mods"/track_light/*.txt; } > "$FAKE_RECORD"
cp "$FAKE_PICTURE" "$shot"
SH
chmod +x "$work/fake_game"
export FAKE_RECORD="$work/record"
# the photo's picture, made once: making it in each photo took most of the photo's time (0.7 s on an old Mac, a copy 0.2 s)
export FAKE_PICTURE="$work/picture.ppm"
printf 'P6\n1280 960\n255\n' > "$FAKE_PICTURE"
head -c 3686400 /dev/zero | LC_ALL=C tr '\000' '\100' >> "$FAKE_PICTURE"
before=$(cksum < "$work/light/track_light/AL1.txt")

f="$work/light/track_light/AL1.txt"
# The starting files of the later flows: each is what an earlier flow leaves, byte for byte. fixture writes one; left checks, at the end of the flow that makes it, that it still does
fx_d() { cat <<'TXT'
# tnfs track light 2
track AL1
tunnel 10 20
tunnel 60 71

time B
  sun 84 30 70
  tunnel_look 100
  tunnel_look 60 71 90 lamps 220
  brightness 0 50 100 p1,p3,p5
TXT
}
fx_kind() { cat <<'TXT'
# tnfs track light 2
track AL1
tunnel 12 20 gradient 8
tunnel 60 71 gradient 0

time B
  sun 84 30 70
  tunnel_look 85
  tunnel_look 60 71 65 lamps 220 reach 3
  brightness 0 50 100 p1,p3,p5
  tunnel_look 12 20 lamps 120

time A
  tunnel_look 12 20 lamps 120
  tunnel_look 60 71 lamps 220

time C
  tunnel_look 12 20 lamps 120
  tunnel_look 60 71 lamps 220

time N
  tunnel_look 12 20 lamps 120
  tunnel_look 60 71 lamps 220
TXT
}
fx_e() { cat <<'TXT'
# tnfs track light 2
track AL1
tunnel 10 20
tunnel 60 71

time B
  sun 84 30 70
  tunnel_look 100
  tunnel_look 60 71 90 lamps 220
  brightness 0 50 100 p1,p3,p5
TXT
}
fx_f() { cat <<'TXT'
# tnfs track light 2
track AL1
tunnel 14 20 lit

time B
  sun 84 30 70
  tunnel_look 85
  brightness 0 50 100 p1,p3,p5
  tunnel_look 14 20 lamps 120

time A
  tunnel_look 14 20 lamps 120

time C
  tunnel_look 14 20 lamps 120

time N
  tunnel_look 14 20 lamps 120
TXT
}
fx_lall() { cat <<'TXT'
# tnfs track light 2
track AL1
tunnel 12 20 gradient 8
tunnel 60 71 gradient 0

time B
  sun 84 30 70
  tunnel_look 85
  tunnel_look 60 71 65 lamps 220 reach 3
  brightness 0 50 100 p1,p3,p5
  tunnel_look 12 20 lamps 120
TXT
}
fixture() { "$1" > "$f"; }
left() { "$1" | cmp -s - "$f" || fail "the flows no longer leave the file that $1 starts the next one from: $("$1" | diff - "$f" | head -8)"; }
views_run() {
    i=$1; shift
    for want in "$@"; do
    rm -f "$work/record"
    "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --light-view "$i" --window 1280x800 --frames 4 --user "$work/viewuser$i" --shot "$work/view$i.png" > "$work/outv" 2>&1 ||
        fail "--light-view $i did not run: $(tail -3 "$work/outv")"
    grep -q "^time=day view=$want nohud=1$" "$work/record" 2>/dev/null || fail "--light-view $i: the game was not given TNFS_VIEW=$want: $(cat "$work/record" 2>/dev/null)"
    i=$((i + 1))
    done
}
if runs a; then
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --shot "$work/window.png" > "$work/out" 2>&1 ||
    fail "the window did not run: $(tail -3 "$work/out")"
[ -s "$work/window.png" ] || fail "no picture of the window"
grep -q "^time=day view=1 nohud=1$" "$work/record" 2>/dev/null || fail "the photo was not taken at day, at the bumper (kind 1), without the HUD: $(cat "$work/record" 2>/dev/null)"
grep -q "^track AL1$" "$work/record" 2>/dev/null || fail "the game was not given AL1's file: $(cat "$work/record" 2>/dev/null)"
[ "$(cksum < "$work/light/track_light/AL1.txt")" = "$before" ] || fail "the light file changed without a Save"
[ -z "$(ls "$work/tmp")" ] || fail "the photo left its scratch folder behind: $(ls "$work/tmp")"

views_run 0 1 0 2 3
cp "$f" "$work/start.txt"
fixture fx_f
# the window's other widgets, clicked (ui_probe.h; light-state prints what the panel has): the View combo's item and the HUD box (the photo's camera and HUD), the Light compare radios, the Test drive button
# (it starts a drive on this track, time and node), a brightness line's Remove, and the track combo: a file with changes is not left for another track ("Save or Revert"), and after Revert it is asked
light_flow() { "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --steps "$1" > "$work/lout" 2>&1 || fail "the flow $1: $(tail -3 "$work/lout")"; }
light_flow light-state,ui-click:node_p1,ui-click:view_combo,ui-click:view_4,light-state,ui-click:hud,light-state
[ "$(grep -c '^light state: track AL1 view 0 hud 0 compare off' "$work/lout")" = 1 ] || fail "the window did not open on the Bumper view, no HUD, compare off: $(grep '^light state' "$work/lout")"
grep -q '^light state: track AL1 view 4 hud 0 ' "$work/lout" || fail "the View combo's Chase far item did not set view 4: $(grep '^light state' "$work/lout")"
grep -q '^light state: track AL1 view 4 hud 1 ' "$work/lout" || fail "the HUD box did not turn the HUD on: $(grep '^light state' "$work/lout")"
light_flow ui-click:node_p1,ui-click:compare_1,light-state,ui-click:compare_2,light-state,ui-click:compare_0,light-state
[ "$(grep '^light state' "$work/lout" | sed 's/.* compare \([a-z]*\) .*/\1/' | tr '\n' ' ')" = "before four off " ] || fail "the Light compare radios (Before, Four times, Off) did not set the mode: $(grep '^light state' "$work/lout")"
# the Test drive button starts a drive on this track, time and node, and the same button, now Stop test drive, stops it: with a game that stays up (the fake one ends at once, and a second click then starts a new drive)
# it stays up only as the drive (TNFS_LIGHT_EDIT); the window's photos are the fake game's, or each would be waited for 30 s
printf '#!/bin/sh\n[ "$TNFS_LIGHT_EDIT" = 1 ] && exec sleep 30\nexec "%s" "$@"\n' "$work/fake_game" > "$work/slow_game"
chmod +x "$work/slow_game"
"$editor" --game "$work/slow_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --steps ui-click:node_p1,ui-click:drive,print-drive,light-state,ui-click:drive,light-state > "$work/lout2" 2>&1 || fail "the Test drive / Stop flow: $(tail -3 "$work/lout2")"
grep -q '^drive: running AL1 B node ' "$work/lout2" || fail "the Test drive button did not start a drive on AL1's Day: $(grep '^drive' "$work/lout2")"
[ "$(grep '^light state' "$work/lout2" | sed 's/.* drive \([a-z]*\) .*/\1/' | tr '\n' ' ')" = "running stopped " ] || fail "Test drive then Stop test drive did not start and stop the drive: $(grep '^light state' "$work/lout2")"
light_flow ui-click:tab_brightness,ui-click:add_brightness,light-print,ui-click:brightness0_remove,light-print
counts=$(grep '^light:' "$work/lout" | sed 's/.* brightness \([0-9]*\) .*/\1/' | tr '\n' ' ')
[ "$(echo "$counts" | awk '{ print ($2 + 1 == $1) ? "yes" : "no" }')" = yes ] || fail "a brightness line's Remove did not take the line away (counts after Add, after Remove: $counts): $(grep '^light:' "$work/lout")"
light_flow light-idle:600,ui-click:tab_brightness,ui-click:add_brightness,light-print,light-idle:600,ui-click:track_combo,ui-click:track_CY1,light-state,ui-click:revert,ui-click:track_combo,ui-click:track_CY1,light-state
[ "$(grep -c '^light-idle: idle' "$work/lout")" = 2 ] || fail "the window's photo was still running or due before a click (the click would land on a moved panel): $(grep '^light-idle' "$work/lout")"
grep '^light:' "$work/lout" | sed -n 1p | grep -q '(unsave' || fail "the Add brightness click left the file unchanged, so the track change had nothing unsaved to refuse: $(grep '^light:' "$work/lout")"
grep '^light state' "$work/lout" | sed -n 1p | grep -q 'track AL1 .* error: the file has unsaved changes: Save or Revert before another track$' || fail "a track chosen with unsaved changes was not refused with Save or Revert: $(grep '^light state' "$work/lout")"
grep '^light state' "$work/lout" | sed -n 2p | grep -q 'Save or Revert' && fail "after Revert the track change was still refused for unsaved changes: $(grep '^light state' "$work/lout")"
cp "$work/start.txt" "$f"
fi
if runs b; then
views_run 4 4 12
grep -q "^LightView=5$" "$work/viewuser5/track-editor.ini" 2>/dev/null || fail "the High view was not kept in the ini: $(cat "$work/viewuser5/track-editor.ini" 2>/dev/null)"
rm -f "$work/record"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --user "$work/viewuser5" --shot "$work/viewkept.png" > "$work/outv" 2>&1 ||
    fail "the run on the kept view did not run: $(tail -3 "$work/outv")"
grep -q "^time=day view=12 nohud=1$" "$work/record" 2>/dev/null || fail "the kept view (High) was not used by the next run: $(cat "$work/record" 2>/dev/null)"
# the HUD checkbox: off by default (nohud=1 above), --light-hud 1 puts it back, kept in the ini like the view
rm -f "$work/record"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --light-hud 1 --window 1280x800 --frames 4 --user "$work/huduser" --shot "$work/hud.png" > "$work/outv" 2>&1 ||
    fail "--light-hud 1 did not run: $(tail -3 "$work/outv")"
grep -q "^time=day view=1 nohud=0$" "$work/record" 2>/dev/null || fail "--light-hud 1: the game still got TNFS_NO_HUD: $(cat "$work/record" 2>/dev/null)"
grep -q "^LightHud=1$" "$work/huduser/track-editor.ini" 2>/dev/null || fail "the HUD choice was not kept in the ini"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --light-hud 2 --frames 5 > "$work/outbad" 2>&1 && fail "--light-hud 2 was accepted"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --light-view 6 --frames 5 > "$work/outbad" 2>&1 && fail "--light-view 6 was accepted"

"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/bare" --ask light --window 1280x800 --frames 4 --shot "$work/bare.png" > "$work/out2" 2>&1 ||
    fail "a folder with no track_light/ ended the editor: $(tail -3 "$work/out2")"
[ -s "$work/bare.png" ] || fail "no picture for a folder with no track_light/"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --steps print-panels > "$work/panels" 2>&1 ||
    fail "print-panels in the Track light window: $(tail -3 "$work/panels")"
[ "$(grep -c '^panel [0-9]*: .*: open, drawn' "$work/panels")" = 3 ] && grep -q '^unlisted:$' "$work/panels" || fail "the Track light window's panels are not all in the Window menu: $(cat "$work/panels")"
# Copy to...: a brightness line at Day copied to Dawn, where the same nodes have another percent: the menu (clicked) leads to the clash window; Replace changes Dawn's line, Skip leaves it, Cancel
# touches nothing; the line says what was done
for answer in replace skip cancel; do
    rm -rf "$work/copyl"; mkdir -p "$work/copyl/track_light"
    printf '# tnfs track light 2\ntrack AL1\n\ntime A\n  brightness 5 9 40\ntime B\n  brightness 5 9 60\n' > "$work/copyl/track_light/AL1.txt"
    "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/copyl" --ask light --window 1280x800 --frames 4 \
        --steps ui-click:tab_brightness,ui-click:brightness0_copy,ui-click:brightness0_copy_Dawn,light-note,ui-click:copy_$answer,light-note,light-print,ui-click:save > "$work/copy_$answer" 2>&1 || fail "the Copy to flow ($answer): $(tail -3 "$work/copy_$answer")"
    grep -q "^light note:  | pending 1 " "$work/copy_$answer" || fail "a clashing copy did not wait for the window ($answer): $(grep '^light note' "$work/copy_$answer")"
    grep '^light note' "$work/copy_$answer" | tail -1 | grep -q "pending 0 " || fail "the window's $answer left the copy waiting: $(grep '^light note' "$work/copy_$answer")"
    case $answer in
    replace) want="  brightness 5 9 60"; times=2; note="Replaced at Dawn" ;;   # both lines now say 60
    skip) want="  brightness 5 9 40"; times=1; note="Dawn kept its own" ;;
    cancel) want="  brightness 5 9 40"; times=1; note="" ;;
    esac
    [ "$(grep -c "^$want$" "$work/copyl/track_light/AL1.txt")" = "$times" ] && [ "$(grep -c '^  brightness 5 9 ' "$work/copyl/track_light/AL1.txt")" = 2 ] || fail "$answer: the file's Dawn line is not as it should be: $(cat "$work/copyl/track_light/AL1.txt")"
    [ -z "$note" ] || grep '^light note' "$work/copy_$answer" | tail -1 | grep -q "$note" || fail "$answer: the note does not say '$note': $(grep '^light note' "$work/copy_$answer")"
done
# a copy that adds only (no clash) goes straight through: to Dusk, the menu's All others, then the file has the line at Dawn, Dusk and Night
rm -rf "$work/copyl"; mkdir -p "$work/copyl/track_light"
printf '# tnfs track light 2\ntrack AL1\n\ntime B\n  brightness 5 9 60\n' > "$work/copyl/track_light/AL1.txt"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/copyl" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:tab_brightness,ui-click:brightness0_copy,ui-click:brightness0_copy_all,light-note,ui-click:save > "$work/copy_all" 2>&1 || fail "the Copy to All others flow: $(tail -3 "$work/copy_all")"
grep '^light note' "$work/copy_all" | tail -1 | grep -q "Copied to Dawn, Dusk, Night" || fail "All others did not copy to the three: $(grep '^light note' "$work/copy_all")"
[ "$(grep -c '^  brightness 5 9 60$' "$work/copyl/track_light/AL1.txt")" = 4 ] || fail "the file does not have the line at the four times: $(cat "$work/copyl/track_light/AL1.txt")"
fi
if runs c; then
# the Tunnels section: AL1's two tunnels (the facts) with the day's look of each; a lamps strength set on the second one rewrites only its tunnel_look line, Save writes the file
# with every other line as it was
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --frames 4 --steps print-tunnels,tunnel-lamps:1,220,print-tunnels,light-print,save > "$work/tunnels" 2>&1 ||
    fail "the Tunnels steps: $(tail -3 "$work/tunnels")"
grep -q "^tunnels: 2$" "$work/tunnels" || fail "the file's two tunnels are not listed: $(grep '^tunnels' "$work/tunnels")"
grep -q "^default: light 100 lamps - " "$work/tunnels" || fail "the default row is not the day's tunnel_look without nodes: $(grep '^default' "$work/tunnels")"
grep -q "^tunnel 1: 60-71 own: light 90 lamps 150 " "$work/tunnels" || fail "the second tunnel does not have its own look: $(grep '^tunnel ' "$work/tunnels")"
grep -q "^tunnel 1: 60-71 own: light 90 lamps 220 " "$work/tunnels" || fail "the lamps strength was not set on the second tunnel: $(grep '^tunnel ' "$work/tunnels")"
grep -q "^light: AL1 nodes 120 time B (unsaved) tunnels 2 looks 2 " "$work/tunnels" || fail "light-print: $(grep '^light:' "$work/tunnels")"
grep -q "^  tunnel_look 60 71 90 lamps 220$" "$work/light/track_light/AL1.txt" || fail "Save did not write the tunnel's look: $(cat "$work/light/track_light/AL1.txt")"
[ "$(diff "$work/light/track_light/AL1.txt" - <<'TXT' | grep -c '^[<>]'
# tnfs track light 2
track AL1
tunnel 10 20
tunnel 60 71

time B
  sun 150 50 55
  tunnel_look 100
  tunnel_look 60 71 90 lamps 150
TXT
)" = 2 ] || fail "Save changed more than the one line: $(cat "$work/light/track_light/AL1.txt")"
# the sun of the time: set, Save, the file has the line; a node range outside the road is refused
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --frames 4 --steps sun:120,30,70,light-print,save > "$work/sun" 2>&1 || fail "the sun step: $(tail -3 "$work/sun")"
grep -q "^light: AL1 nodes 120 time B (unsaved) .* sun 120 30 70$" "$work/sun" || fail "the sun is not in the window's model: $(grep '^light:' "$work/sun")"
grep -q "^  sun 120 30 70$" "$work/light/track_light/AL1.txt" || fail "Save did not write the sun line: $(cat "$work/light/track_light/AL1.txt")"
# the panel's own widgets, clicked with the mouse (ui_probe.h): the sun's Direction slider, Add brightness, its Right shortcut and two clicks on the bar that turn points 2 and 4 off (the strip is then p1,p3,p5), Add tone and its Left shortcut,
# the Save button; the file has the lines, a new window reads them again, the Remove button takes a line away and Save writes that too
cp "$work/light/track_light/AL1.txt" "$work/ui_before.txt"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps ui-at:azimuth_slider,0.25,ui-click:tab_brightness,ui-click:add_brightness,ui-click:brightness0_strip,ui-click:brightness0_Right,ui-at:brightness0_bar,0.682,ui-at:brightness0_bar,0.864,key:Escape,ui-click:tab_tone,ui-click:add_tone,ui-click:tone0_Left,light-print,ui-click:save,light-print > "$work/ui" 2>&1 ||
    fail "the clicked flow: $(tail -3 "$work/ui")"
grep -q "^light: AL1 nodes 120 time B (unsaved) .*brightness 1 tones 1 " "$work/ui" || fail "the clicks did not make the lines: $(grep '^light:' "$work/ui")"
[ "$(grep '^light:' "$work/ui" | tail -1 | grep -c unsaved)" = 0 ] || fail "the Save button left the unsaved mark: $(grep '^light:' "$work/ui")"
az=$(sed -n 's/^  sun \([0-9]*\) 30 70$/\1/p' "$work/light/track_light/AL1.txt")
[ -n "$az" ] && [ "$az" -ge 70 ] && [ "$az" -le 110 ] || fail "the slider's click did not set the direction near 90: $(cat "$work/light/track_light/AL1.txt")"
grep -q "^  brightness [0-9]* [0-9]* 100 p1,p3,p5$" "$work/light/track_light/AL1.txt" || fail "Right then a click on points 2 and 4 is not the list p1,p3,p5: $(cat "$work/light/track_light/AL1.txt")"
grep -q "^  tone [0-9]* [0-9]* left ffe080:50$" "$work/light/track_light/AL1.txt" || fail "the Left shortcut did not make a left tone: $(cat "$work/light/track_light/AL1.txt")"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x850 --frames 4 --steps light-print,ui-click:tab_tone,ui-click:tone0_remove,light-print,ui-click:save,light-print > "$work/ui2" 2>&1 ||
    fail "the clicked flow, reopened: $(tail -3 "$work/ui2")"
[ "$(grep '^light:' "$work/ui2" | head -1 | grep -c 'brightness 1 tones 1 ')" = 1 ] || fail "the saved lines were not read again: $(grep '^light:' "$work/ui2")"
grep '^light:' "$work/ui2" | tail -1 | grep -q 'brightness 1 tones 0 ' || fail "the Remove button did not take the tone away: $(grep '^light:' "$work/ui2")"
grep -q "^  tone " "$work/light/track_light/AL1.txt" && fail "the removed tone is still in the file"
cksum < "$work/light/track_light/AL1.txt" > "$work/ui_cksum"
# the sections are sub-tabs: one is drawn at a time, and what is above them (Save here) stays where it is
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps sun:120,30,70,ui-rect:save,ui-rect:azimuth_slider,ui-click:tab_brightness,ui-rect:save,ui-rect:add_brightness,ui-click:tab_sun,ui-rect:azimuth_slider,light-print > "$work/tabs" 2>&1 ||
    fail "the sub-tabs flow: $(tail -3 "$work/tabs")"
[ "$(grep -c '^ui rect: azimuth_slider' "$work/tabs")" = 2 ] || fail "the Sun tab is not the first, or does not come back"
[ "$(sed -n 's/^ui rect: save //p' "$work/tabs" | sort -u | wc -l | tr -d ' ')" = 1 ] || fail "Save moved with the tab: $(grep '^ui rect: save' "$work/tabs")"
grep '^light:' "$work/tabs" | tail -1 | grep -q "sun 120 30 70$" || fail "the hidden tab lost the sun: $(grep '^light:' "$work/tabs")"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --steps ui-rect:add_brightness > "$work/tabs2" 2>&1 &&
    fail "Brightness is drawn under the Sun tab"
left fx_d
# a cell that takes the default's colour is shaded, its picker is not: the swatch is dim, and the hue bar of the picker it opens has its full green
mkdir -p "$work/light_pick/track_light"
printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\ntunnel 60 71\n\ntime B\n  sun 150 50 55\n  tunnel_look 100 1/0.8/0.15\n' > "$work/light_pick/track_light/AL1.txt"
pick() { "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light_pick" --ask light --window 1280x800 --frames 4 --steps "ui-click:time_B,ui-click:tab_tunnels,ui-click:show_colour,$1" --shot "$work/$2.png" > "$work/$2" 2>&1 || fail "the colour picker flow $2: $(tail -3 "$work/$2")"; }
pick ui-rect:tunnel0_day,patience:5 shaded
pick ui-click:tunnel0_day,patience:10 picker
python3 - "$work/shaded.png" "$work/picker.png" "$(sed -n 's/^ui rect: tunnel0_day //p' "$work/shaded")" <<'PY' || fail "the shaded cell's colour picker (see above)"
import sys, struct, zlib
def read(path):
    d = open(path, "rb").read(); at = 8; idat = b""
    while at < len(d):
        n = struct.unpack(">I", d[at:at+4])[0]; t = d[at+4:at+8]; b = d[at+8:at+8+n]; at += 12 + n
        if t == b"IHDR": w, h, depth, kind = struct.unpack(">IIBB", b[:10])
        if t == b"IDAT": idat += b
    assert depth == 8 and kind in (2, 6), "unexpected PNG form"
    bpp = 3 if kind == 2 else 4; raw = zlib.decompress(idat); stride = w * bpp; prev = bytearray(stride); rows = []
    for y in range(h):
        f = raw[y * (stride + 1)]; line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0; b = prev[i]; c = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line); prev = line
    return w, h, bpp, rows
def green(img):
    w, h, bpp, rows = img
    return sum(1 for r in rows for x in range(0, w * bpp, bpp) if r[x] < 60 and r[x+1] > 230 and r[x+2] < 60)
shaded, picker = read(sys.argv[1]), read(sys.argv[2])
x, y, cw, ch = (int(float(v)) for v in sys.argv[3].split())
at = (y + ch // 2, (x + cw // 2) * shaded[2])
px = tuple(shaded[3][at[0]][at[1]:at[1]+3])
ok = True
if not 20 < px[0] < 190: print("the inherited cell's swatch is not shaded: %s" % (px,)); ok = False
if green(picker) - green(shaded) < 20: print("the picker is drawn faint: %d full green pixels, %d without it" % (green(picker), green(shaded))); ok = False
sys.exit(0 if ok else 1)
PY
# the picker is a square with a hue bar. A hue chosen on white (or black) gives its full colour, where keeping the saturation of white would leave it white; on a grey the brightness
# stays, on a colour the saturation too; the square's left edge still gives a grey
hue() {   # NAME COLOUR STEP WANTED: the first tunnel takes the default row's COLOUR; its own one at day after STEP in the open picker
    mkdir -p "$work/hue_$1/track_light"
    printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\n\ntime B\n  sun 150 50 55\n  tunnel_look 100 %s\n' "$2" > "$work/hue_$1/track_light/AL1.txt"
    "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/hue_$1" --ask light --window 1280x800 --frames 4 \
        --steps "ui-click:time_B,ui-click:tab_tunnels,ui-click:show_colour,ui-click:tunnel0_day,$3,print-tunnels" > "$work/hue_$1.out" 2>&1 || fail "the picker flow $1: $(tail -3 "$work/hue_$1.out")"
    grep -qE "^tunnel 0: .* colour $4( |$)" "$work/hue_$1.out" || fail "the picker, $1: wanted $4, got: $(grep '^tunnel 0' "$work/hue_$1.out")"
}
green_third=ui-vspan:picker_hue,0.3333,0.3333
hue white ffffff $green_third '0[0-9a-f]ff0[0-9a-f]'
hue black 000000 $green_third '0[0-9a-f]ff0[0-9a-f]'
hue grey 808080 $green_third '0[0-9a-f]800[0-9a-f]'
hue colour ff8080 $green_third '8[0-9a-f]ff8[0-9a-f]'
hue edge ffffff ui-at:picker_shades,0 '(7[0-9a-f]|8[0-9a-f]){3}'
hue drag ffffff ui-vspan:picker_hue,0.3333,0.6667 '0[0-9a-f]0[0-9a-f]ff'

# the Colour column: a tunnel with no colour of its own shows the default row's (here written r/g/b, which a six-digit reading would turn white) and says so; a colour of its own has an x that gives it back
mkdir -p "$work/light2/track_light"
cat > "$work/light2/track_light/AL1.txt" <<'TXT'
# tnfs track light 2
track AL1
tunnel 10 20
tunnel 60 71

time B
  sun 150 50 55
  tunnel_look 100 1/0.8/0.15
  tunnel_look 60 71 90 336699
TXT
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light2" --ask light --window 1280x800 --frames 4 \
    --steps print-tunnels,ui-click:time_B,ui-click:tab_tunnels,ui-click:show_colour,ui-click:tunnel1_day_x,print-tunnels,ui-click:save,light-print > "$work/tcol" 2>&1 || fail "the Colour column flow: $(tail -3 "$work/tcol")"
grep -q '^tunnel 1: 60-71 own: light 90 lamps - 0 reach - 0 colour 336699' "$work/tcol" || fail "the tunnel's own colour is not listed before the x: $(grep '^tunnel ' "$work/tcol")"
grep -q '^tunnel 1: 60-71 own: light 90 lamps - 0 reach - 0 colour -$' "$work/tcol" || fail "the x did not give the tunnel back the default colour: $(grep '^tunnel ' "$work/tcol")"
grep -q '^default: light 100 lamps - 0 reach - 0 colour 1/0.8/0.15' "$work/tcol" || fail "the default row's r/g/b colour is not kept: $(grep '^default' "$work/tcol")"
grep -q '^  tunnel_look 60 71 90$' "$work/light2/track_light/AL1.txt" || fail "Save did not write the tunnel's look without its colour: $(cat "$work/light2/track_light/AL1.txt")"
grep -q '^  tunnel_look 100 1/0.8/0.15$' "$work/light2/track_light/AL1.txt" || fail "the default row's colour changed: $(cat "$work/light2/track_light/AL1.txt")"
sed 's|^  tunnel_look 100 1/0.8/0.15$|  tunnel_look 100 1/0.8/0.15 walls 150|' "$work/light2/track_light/AL1.txt" > "$work/walls_AL1.txt" && cp "$work/walls_AL1.txt" "$work/light2/track_light/AL1.txt"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light2" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:time_B,ui-click:tab_tunnels,ui-click:show_walls,ui-click:save > "$work/twalls" 2>&1 || fail "the Walls column flow: $(tail -3 "$work/twalls")"
grep -q '^  tunnel_look 100 1/0.8/0.15 walls 150$' "$work/light2/track_light/AL1.txt" || fail "the default row's walls word did not survive a save: $(cat "$work/light2/track_light/AL1.txt")"
# a tunnel's own row takes its own walls; the default row's stays
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light2" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:time_B,ui-click:tab_tunnels,ui-click:show_walls,ui-click:tunnel1_day,ui-text:120,key:Return,ui-click:save > "$work/twalls2" 2>&1 || fail "the tunnel's own Walls cell: $(tail -3 "$work/twalls2")"
grep -q '^  tunnel_look 60 71 90 walls 120$' "$work/light2/track_light/AL1.txt" || fail "the tunnel's own walls are not in the saved file: $(cat "$work/light2/track_light/AL1.txt")"
grep -q '^  tunnel_look 100 1/0.8/0.15 walls 150$' "$work/light2/track_light/AL1.txt" || fail "a tunnel's walls changed the default row's: $(cat "$work/light2/track_light/AL1.txt")"
# a key whose up is lost (focus gone with it down) is let go: what is typed into a cell stays
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light2" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:time_B,ui-click:tab_tunnels,ui-click:show_walls,ui-click:tunnel1_day,key-lost:Backspace,ui-text:130,stall:150,stall:150,stall:150,stall:150,key:Return,ui-click:save > "$work/twalls3" 2>&1 || fail "typing with a lost key: $(tail -3 "$work/twalls3")"
grep -q '^  tunnel_look 60 71 90 walls 130$' "$work/light2/track_light/AL1.txt" || fail "a lost key-up wiped what was typed: $(cat "$work/light2/track_light/AL1.txt")"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --steps patience:30,ui-click:no_such_widget > "$work/ui3" 2>&1 && fail "a click on a widget that is not there went"
grep -q "no such widget drawn" "$work/ui3" || fail "the click on a widget that is not there failed for another reason: $(tail -3 "$work/ui3")"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --frames 4 --steps tunnel-lamps:5,100 > "$work/tunnels" 2>&1 && fail "a tunnel that is not there went"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --shot "$work/tunnels.png" > "$work/tunnels" 2>&1 || fail "the window with the new sections: $(tail -3 "$work/tunnels")"
fi
if runs d; then
fixture fx_d
cksum < "$f" > "$work/ui_cksum"
# the window's other widgets, clicked: the node buttons move the photo's node, Add tunnel adds a tunnel, a moment's button keeps the one file's edits, Revert puts the file back as it was opened.
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps light-node,ui-click:node_p10,ui-click:node_p10,ui-click:node_p1,light-node,ui-click:node_m10,ui-click:node_m1,light-node,ui-at:node_slider,0.9,light-node,ui-click:tab_tunnels,ui-click:add_tunnel,light-print,ui-click:time_C,light-print,ui-click:revert,light-print,ui-click:tunnel0_remove,light-print,ui-click:time_B,light-print > "$work/ui4" 2>&1 ||
    fail "the clicked node, tunnel, moment and Revert flow: $(tail -3 "$work/ui4")"
nodes=$(grep '^light node:' "$work/ui4" | awk '{print $3}' | tr '\n' ' ')
set -- $nodes
[ "$#" = 4 ] && [ "$(($2 - $1))" = 21 ] && [ "$(($3 - $2))" = -11 ] && [ "$4" -gt "$3" ] || fail "the node buttons did not move the photo's node by +21, -11 and the slider to the right: $nodes"
lines=$(grep '^light: ' "$work/ui4")
[ "$(echo "$lines" | sed -n 1p | grep -c 'time B (unsaved) tunnels 3 ')" = 1 ] || fail "Add tunnel did not add a tunnel: $(echo "$lines" | sed -n 1p)"
[ "$(echo "$lines" | sed -n 2p | grep -c 'time C (unsaved) tunnels 3 ')" = 1 ] || fail "the Dusk button lost the unsaved tunnel: $(echo "$lines" | sed -n 2p)"
echo "$lines" | sed -n 3p | grep -q 'tunnels 2 ' && ! echo "$lines" | sed -n 3p | grep -q 'unsaved' || fail "Revert did not put the file back as it was opened: $(echo "$lines" | sed -n 3p)"
echo "$lines" | sed -n 4p | grep -q 'time C (unsaved) tunnels 1 ' || fail "a tunnel row's Remove (the table's first column, reachable at 1280 px) did not take a tunnel away: $(echo "$lines" | sed -n 4p)"
echo "$lines" | sed -n 5p | grep -q 'time B (unsaved) tunnels 1 looks 2 ' || fail "the Day button did not bring the Day block back with the edit: $(echo "$lines" | sed -n 5p)"
[ "$(cksum < "$work/light/track_light/AL1.txt")" = "$(cat "$work/ui_cksum")" ] || fail "an unsaved click flow changed the file"
# the Lamps section, clicked (it starts closed with no lamp): opened, Add lamp, the node and light boxes typed into, a Strip choice from the combo, Save writes the line, Remove takes it away and Save writes the file without it
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps light-print,ui-click:tab_lamps,ui-click:add_lamp,light-print,ui-click:lamp0_node,ui-text:80,ui-click:lamp0_pct,ui-text:60,ui-click:lamp0_strip,ui-click:lamp0_strip_left,ui-click:save,light-print > "$work/lamps1" 2>&1 ||
    fail "the clicked Lamps flow: $(tail -3 "$work/lamps1")"
l1=$(grep '^light: ' "$work/lamps1" | sed -n 1p | sed 's/.* lamps \([0-9]*\) .*/\1/'); l2=$(grep '^light: ' "$work/lamps1" | sed -n 2p | sed 's/.* lamps \([0-9]*\) .*/\1/')
[ "$((l2 - l1))" = 1 ] || fail "Add lamp did not add a lamp: $l1 -> $l2"
grep -q '^  lamp 80 60 left$' "$work/light/track_light/AL1.txt" || fail "the typed node and light and the Strip choice are not in the saved file: $(grep '^  lamp' "$work/light/track_light/AL1.txt")"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps light-print,ui-click:tab_lamps,ui-click:lamp0_remove,light-print,ui-click:save,light-print > "$work/lamps2" 2>&1 || fail "the clicked Lamps Remove: $(tail -3 "$work/lamps2")"
m1=$(grep '^light: ' "$work/lamps2" | sed -n 1p | sed 's/.* lamps \([0-9]*\) .*/\1/'); m2=$(grep '^light: ' "$work/lamps2" | sed -n 2p | sed 's/.* lamps \([0-9]*\) .*/\1/')
[ "$((m1 - m2))" = 1 ] || fail "a lamp row's Remove did not take the lamp away: $m1 -> $m2"
grep -q '^  lamp 80 60' "$work/light/track_light/AL1.txt" && fail "the removed lamp is still in the saved file"
# the Snow box: a click and Save writes the fact before the first time, a second click takes it back (a copy of the file: fx_e starts from the other)
mkdir -p "$work/light_snow/track_light" && cp "$work/light/track_light/AL1.txt" "$work/light_snow/track_light/"
for on in 1 0; do
    "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light_snow" --ask light --window 1280x800 --frames 4 \
        --steps ui-click:tab_tunnels,ui-click:snow_track,ui-click:save > "$work/snow$on" 2>&1 || fail "the clicked Snow box: $(tail -3 "$work/snow$on")"
    [ "$(sed -n '/^time /q;/^snow /p' "$work/light_snow/track_light/AL1.txt")" = "snow $on" ] || fail "Save did not write snow $on: $(head -8 "$work/light_snow/track_light/AL1.txt")"
done
# Snow road textures (`snow_map`), under the Snow box: a row added, FROM and TO typed (a slot past 143 is kept at 143), Save writes the line before the first time; Remove and Save take it back
snow_maps() { sed -n '/^time /q;/^snow_map /p' "$work/light_snow/track_light/AL1.txt"; }
snow_flow() {
    "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light_snow" --ask light --window 1280x800 --frames 4 \
        --steps "$1" > "$work/snowmap" 2>&1 || fail "the clicked snow textures flow $1: $(tail -3 "$work/snowmap")"
}
snow_flow ui-click:tab_tunnels,ui-click:add_snow_map,ui-click:snowmap0_from,ui-text:3,key:Return,ui-click:snowmap0_to,ui-text:36,key:Return,ui-click:save
[ "$(snow_maps)" = "snow_map 3 36" ] || fail "Save did not write the added snow_map line: $(head -8 "$work/light_snow/track_light/AL1.txt")"
snow_flow ui-click:tab_tunnels,ui-click:snowmap0_to,ui-text:900,key:Return,ui-click:save
[ "$(snow_maps)" = "snow_map 3 143" ] || fail "a slot past 143 was not kept at 143: $(snow_maps)"
snow_flow ui-click:tab_tunnels,ui-click:snowmap0_remove,ui-click:save
[ -z "$(snow_maps)" ] || fail "Remove left the snow_map line: $(snow_maps)"
# Undo takes back the lists' edits too, one press a change: an added tunnel, a removed lamp and a number typed key by key (one change, not one a key); the file is as it was after three presses, byte for byte
mkdir -p "$work/light_undo/track_light"
printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\n\ntime B\n  lamp 80 60\n  brightness 5 9 40\n  tone 10 20 ff8000:50\n' > "$work/light_undo/track_light/AL1.txt"
cp "$work/light_undo/track_light/AL1.txt" "$work/undo_before.txt"
undo_flow() {
    "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light_undo" --ask light --window 1280x800 --frames 4 \
        --steps "$1" > "$work/undo" 2>&1 || fail "the Undo flow $1: $(tail -3 "$work/undo")"
}
edits=ui-click:tab_tunnels,ui-click:add_tunnel,ui-click:tab_lamps,ui-click:lamp0_remove,ui-click:tab_brightness,ui-click:brightness0_remove,ui-click:tab_tone,ui-click:tone0_remove
undo_flow "$edits,ui-click:tab_tunnels,ui-click:tunnel0_from,ui-text:14,key:Return,ui-click:save"
cmp -s "$work/light_undo/track_light/AL1.txt" "$work/undo_before.txt" && fail "the edits before Undo did not reach the file"
cp "$work/undo_before.txt" "$work/light_undo/track_light/AL1.txt"
undo_flow "$edits,ui-click:tab_tunnels,ui-click:tunnel0_from,ui-text:14,key:Return,key:cmd-z,key:cmd-z,key:cmd-z,key:cmd-z,key:cmd-z,ui-click:save"
cmp -s "$work/light_undo/track_light/AL1.txt" "$work/undo_before.txt" || fail "five Undos did not take back five changes: $(cat "$work/light_undo/track_light/AL1.txt")"
# Redo makes them again, by key and by the bar's button, to the same bytes as the edits gave
typed=ui-click:tab_tunnels,ui-click:tunnel0_from,ui-text:14,key:Return
five_back=key:cmd-z,key:cmd-z,key:cmd-z,key:cmd-z,key:cmd-z
cp "$work/undo_before.txt" "$work/light_undo/track_light/AL1.txt"
undo_flow "$edits,$typed,ui-click:save"
cp "$work/light_undo/track_light/AL1.txt" "$work/redo_want.txt"
cp "$work/undo_before.txt" "$work/light_undo/track_light/AL1.txt"
undo_flow "$edits,$typed,$five_back,key:cmd-y,key:cmd-y,key:cmd-y,ui-click:redo,ui-click:redo,ui-click:save"
cmp -s "$work/light_undo/track_light/AL1.txt" "$work/redo_want.txt" || fail "five Redos did not make the five changes again: $(cat "$work/light_undo/track_light/AL1.txt")"
# a Brightness line takes one row (the strip behind a button), and Add is above the lines, where a track with many of them does not push it out of the window
mkdir -p "$work/light_rows1/track_light"
{ printf '# tnfs track light 2\ntrack AL1\n\ntime B\n'; for n in 1 2 3 4 5 6 7 8 9 10 11 12; do echo "  brightness $n $n 50"; done; } > "$work/light_rows1/track_light/AL1.txt"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light_rows1" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:tab_brightness,ui-rect:add_brightness,ui-rect:brightness0_remove,ui-rect:brightness1_remove > "$work/brows" 2>&1 || fail "the Brightness rows: $(tail -3 "$work/brows")"
awk '$1 == "ui" && $3 == "add_brightness" { add = $5 } $1 == "ui" && $3 == "brightness0_remove" { r0 = $5 } $1 == "ui" && $3 == "brightness1_remove" { r1 = $5 }
     END { exit !(add && r0 && r1 && add < r0 && r1 - r0 > 0 && r1 - r0 <= 32) }' "$work/brows" || fail "Add is not above the lines, or a line takes more than a row: $(grep '^ui rect' "$work/brows")"
# a click on a line's node number takes the photo there: a tunnel's From and To, a lamp's Node, a Brightness line's and a Tone line's From
mkdir -p "$work/light_goto/track_light"
printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\ntunnel 60 71\n\ntime B\n  lamp 80 60\n  brightness 5 9 40\n  brightness 33 39 40\n  tone 45 50 ff8000:50\n' > "$work/light_goto/track_light/AL1.txt"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light_goto" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:tab_tunnels,ui-click:tunnel1_from,light-node,ui-click:tunnel0_to,light-node,ui-click:tab_lamps,ui-click:lamp0_node,light-node,ui-click:tab_brightness,ui-click:brightness1_from,light-node,ui-click:tab_tone,ui-click:tone0_from,light-node > "$work/goto" 2>&1 || fail "the line clicks: $(tail -3 "$work/goto")"
[ "$(sed -n 's/^light node: //p' "$work/goto" | tr '\n' ' ')" = "60 20 80 33 45 " ] || fail "the photo did not follow the lines clicked: $(grep '^light node' "$work/goto" | tr '\n' ' ')"
left fx_e
fixture fx_kind
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:tab_tunnels,ui-click:tunnel0_from,ui-click:tunnel0_kind,ui-click:tunnel0_kind_hall,ui-click:save,light-print > "$work/tkind" 2>&1 || fail "the clicked Kind combo: $(tail -3 "$work/tkind")"
grep -q '^tunnel 12 20 lit' "$f" || fail "the Kind combo's hall is not in the saved file: $(grep '^tunnel' "$f")"
# a tunnel moved takes its looks of the four moments with it, and Remove takes the tunnel and its four looks: From 12 typed as 14 (the hall's looks at Dawn..Night follow), then the second tunnel removed
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:tab_tunnels,ui-click:tunnel0_from,ui-text:14,key:Return,ui-click:tunnel1_remove,ui-click:save,light-print > "$work/tmove" 2>&1 || fail "the tunnel move and Remove flow: $(tail -3 "$work/tmove")"
grep -q '^tunnel 14 20 lit' "$f" || fail "the moved tunnel is not at 14: $(grep '^tunnel' "$f")"
[ "$(grep -Ec '^  tunnel_look 14 20 ' "$f")" = 4 ] && ! grep -q '^  tunnel_look 12 20 ' "$f" || fail "the looks did not move with the tunnel in the four moments: $(grep -n 'tunnel_look' "$f")"
grep -q '60 71' "$f" && fail "Remove left the second tunnel or one of its looks: $(grep -n '60 71' "$f")"
left fx_f
fi
if runs e; then
fixture fx_e
# the Tunnels table, clicked (its Show choice picks the value the four moment columns hold): the nodes typed into From, the default row's and a tunnel's Light %, Lamps % and Reach (a reach out of 0.5..4 is refused with its reason), the Kind combo; Save writes them
mkdir -p "$work/light/track_masks/AL1" && cp "$repo/data/track_masks/TR3/slot_19.png" "$work/light/track_masks/AL1/slot_38.png"   # Reach takes a value only where a lamp texture hangs (editor_light_pools)
sed -i.bak '/^  lamp /d' "$work/light/track_light/AL1.txt" && rm -f "$work/light/track_light/AL1.txt.bak"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:time_B,ui-click:tab_tunnels,ui-click:tunnel0_from,ui-text:12,key:Return,ui-click:show_reach,ui-click:tunnel1_day,ui-text:20,key:Return,ui-click:tunnel1_day,ui-text:3,key:Return,ui-click:show_lamps,ui-click:tunnel0_day,ui-text:120,key:Return,ui-click:show_light,ui-click:tunnel1_day,ui-text:65,key:Return,ui-click:tunneldefault_day,ui-text:85,key:Return,ui-click:save,light-print > "$work/tcells" 2>&1 ||
    fail "the clicked tunnel cells flow: $(tail -3 "$work/tcells")"
f="$work/light/track_light/AL1.txt"
grep -q '^tunnel 12 20' "$f" || fail "the typed From node is not in the saved file: $(grep '^tunnel' "$f")"
grep -q '^  tunnel_look 85$' "$f" || fail "the default row's Light % is not in the saved file: $(grep tunnel_look "$f")"
grep -q '^  tunnel_look 60 71 65 .*lamps 220' "$f" || fail "the tunnel's Light % (its Lamps % kept) is not in the saved file: $(grep tunnel_look "$f")"
grep -q '^  tunnel_look 12 20 .*lamps 120' "$f" || fail "the first tunnel's Lamps % is not in the saved file: $(grep tunnel_look "$f")"
grep -Eq '^  tunnel_look 60 71 .*reach 3' "$f" || fail "the typed Reach is not in the saved file (20 is out of 0.5..4: the second entry, 3, is): $(grep tunnel_look "$f")"
# the Gradient column: the nodes inside each mouth the light falls over, a tunnel's own (not a moment's): typed 5 in the second tunnel's cell it is `tunnel 60 71 gradient 5` in the saved file, the first
# tunnel has none (the game's default 3); 0 (a straight cut) is written as such, and a value past 8 is held at 8
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:time_B,ui-click:tab_tunnels,ui-click:tunnel1_gradient,ui-text:5,key:Return,ui-click:save,light-print > "$work/tgrad" 2>&1 || fail "the clicked Gradient cell flow: $(tail -3 "$work/tgrad")"
grep -q '^tunnel 60 71 gradient 5$' "$f" || fail "the typed Gradient is not in the saved file: $(grep '^tunnel' "$f")"
grep -q '^tunnel 12 20$' "$f" || fail "the first tunnel gained a gradient it was not given: $(grep '^tunnel' "$f")"
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:time_C,ui-click:tab_tunnels,ui-click:tunnel1_gradient,ui-text:0,key:Return,ui-click:tunnel0_gradient,ui-text:99,key:Return,ui-click:save,light-print > "$work/tgrad0" 2>&1 || fail "the clicked Gradient cell flow, 0 and 99: $(tail -3 "$work/tgrad0")"
grep -q '^tunnel 60 71 gradient 0$' "$f" || fail "a Gradient of 0 (a straight cut) is not in the saved file: $(grep '^tunnel' "$f")"
grep -q '^tunnel 12 20 gradient 8$' "$f" || fail "a Gradient past 8 was not held at 8: $(grep '^tunnel' "$f")"
left fx_lall
fi
if runs f; then
fixture fx_lall
# the other moments' columns: the Lamps % typed in Dawn, Dusk and Night of both tunnels (copying a value is typing it there) gives the four lines of each in the saved file, and no other value goes with them
"$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 \
    --steps ui-click:tab_tunnels,ui-click:show_lamps,ui-click:tunnel0_dawn,ui-text:120,key:Return,ui-click:tunnel0_dusk,ui-text:120,key:Return,ui-click:tunnel0_night,ui-text:120,key:Return,ui-click:tunnel1_dawn,ui-text:220,key:Return,ui-click:tunnel1_dusk,ui-text:220,key:Return,ui-click:tunnel1_night,ui-text:220,key:Return,ui-click:save,light-print > "$work/lall" 2>&1 || fail "the moments' columns flow: $(tail -3 "$work/lall")"
[ "$(grep -Ec '^  tunnel_look 12 20 .*lamps 120' "$f")" = 4 ] || fail "typing the Lamps % in the other columns did not write the tunnel's lamps 120 in the four moments: $(grep -n 'time\|tunnel_look' "$f")"
[ "$(grep -Ec '^  tunnel_look 60 71 .*lamps 220' "$f")" = 4 ] || fail "the second tunnel's lamps 220 is not in the four moments: $(grep -n 'time\|tunnel_look' "$f")"
[ "$(grep -Ec '^  tunnel_look [0-9]+ [0-9]+ .*reach 3' "$f")" = 1 ] || fail "a value other than the lamps was written with them (the Reach 3 of the Day row): $(grep -n 'tunnel_look' "$f")"
left fx_kind
fixture fx_f
# the Sun's other two sliders and the three "auto" ticks, clicked: Height and Shadow strength set (the slider's ends are +-76 and the click at 0.9 of its width 76), each part unticked in turn (a "-" in the
# line: the generator's own), and a sun with every part auto is no line at all; the file is saved after each flow
sun_flow() { "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --ask light --window 1280x800 --frames 4 --steps "$1" > "$work/sunout" 2>&1 || fail "the sun flow $1: $(tail -3 "$work/sunout")"; }
sun_flow ui-at:elevation_slider,0.9,ui-at:shadow_slider,0.2,ui-click:save
grep -Eq '^  sun [0-9]+ 7[0-9] (1[5-9]|2[0-5])$' "$f" || fail "the Height and Shadow strength sliders did not set the sun's height near 76 and shadow near 20: $(grep '  sun' "$f")"
sun_flow ui-click:shadow_tick,ui-click:save
grep -Eq '^  sun [0-9]+ 7[0-9] -$' "$f" || fail "unticking Shadow strength did not leave it auto (-): $(grep '  sun' "$f")"
sun_flow ui-click:elevation_tick,ui-click:save
grep -Eq '^  sun [0-9]+ - -$' "$f" || fail "unticking Height did not leave it auto (-): $(grep '  sun' "$f")"
sun_flow ui-click:azimuth_tick,light-print,ui-click:save
grep -q '^  sun ' "$f" && fail "a sun with every part auto is still a line in the file: $(grep '  sun' "$f")"
grep '^light:' "$work/sunout" | head -1 | grep -q ' sun ' && fail "the window's model still has a sun with every part auto: $(grep '^light:' "$work/sunout")"
sun_flow ui-click:azimuth_tick,ui-click:shadow_tick,ui-click:save
grep -Eq '^  sun 180 - 55$' "$f" || fail "ticking Direction and Shadow strength from no sun at Day did not start from the generator's own values (sun 180 - 55): $(grep '  sun' "$f")"
fi
if runs b; then
# the light engine switch: shown only when the player's port.cfg names a light engine; "new" makes that engine's file beside the track's, edits and saves go to it, the photo is taken with that engine
mkdir -p "$work/engine/track_light" "$work/plain_user" "$work/user"
printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\n\ntime B\n  tunnel_look 100\n' > "$work/engine/track_light/AL1.txt"
today=$(cksum < "$work/engine/track_light/AL1.txt")
engine_flow() { "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/engine" --user "$1" --ask light --window 1280x800 --frames 4 --steps "$2" > "$work/eout" 2>&1; }
engine_flow "$work/plain_user" ui-absent:light_engine_new || fail "the light engine switch is shown with no light_engine in port.cfg: $(tail -3 "$work/eout")"
printf 'light_engine=1\n' > "$work/user/port.cfg"
engine_flow "$work/user" ui-click:light_engine_new,ui-click:tab_tunnels,ui-click:show_lamps,ui-click:tunnel0_day,ui-text:130,key:Return,patience:30,ui-click:save || fail "the light engine flow: $(tail -3 "$work/eout")"
grep -q 'lamps 130' "$work/engine/track_light/AL1.engine2.txt" 2>/dev/null || fail "the edit made with the new engine is not in AL1.engine2.txt: $(ls "$work/engine/track_light")"
[ "$(cksum < "$work/engine/track_light/AL1.txt")" = "$today" ] || fail "the edit made with the new engine reached AL1.txt"
grep -q ' engine=2$' "$FAKE_RECORD" || fail "the photo was not taken with the new engine: $(head -1 "$FAKE_RECORD")"
# The Shade tab, the new engine only: the file made from AL1's carries AL1's texture gains; one added and typed, one removed
e2="$work/engine/track_light/AL1.engine2.txt"
engine_flow "$work/user" ui-click:light_engine_old,ui-absent:tab_shade || fail "the Shade tab is shown with the old engine: $(tail -3 "$work/eout")"
grep -qx 'texture_gain 21 3' "$e2" || fail "the converted AL1 has no texture gains: $(cat "$e2")"
shade=ui-click:light_engine_new,ui-click:tab_shade
engine_flow "$work/user" $shade,ui-click:shade_slot,ui-text:39,key:Return,ui-click:shade_add,ui-click:gain5,ui-text:2.5,key:Return,ui-click:gain0_remove,ui-click:save || fail "the Shade flow: $(tail -3 "$work/eout")"
grep -qx 'texture_gain 39 2.5' "$e2" || fail "the added texture's gain is not in the file: $(grep texture_gain "$e2")"
grep -q '^texture_gain 21 ' "$e2" && fail "the removed texture's gain is still in the file"
[ "$(cksum < "$work/engine/track_light/AL1.txt")" = "$today" ] || fail "the Shade edits reached AL1.txt"
# a file whose last gain is for the night only: a texture added after it is for every time, and the night's stays so when its number is typed
last="$(grep -n '^texture_gain ' "$e2" | tail -1 | cut -d: -f1)"
sed "${last}a\\
texture_gain 40 2 night
" "$e2" > "$work/e2.new" && mv "$work/e2.new" "$e2"
nth="$(($(grep -c '^texture_gain ' "$e2") - 1))"
engine_flow "$work/user" $shade,ui-rect:gain${nth}_marks,ui-click:gain$nth,ui-text:3,key:Return,ui-click:shade_slot,ui-text:41,key:Return,ui-click:shade_add,ui-click:save || fail "the Shade flow after a night gain: $(tail -3 "$work/eout")"
grep -qx 'texture_gain 40 3 night' "$e2" || fail "the night gain lost its word or its number: $(grep texture_gain "$e2")"
grep -qx 'texture_gain 41 2' "$e2" || fail "the texture added after a night gain: $(grep texture_gain "$e2")"
fi
[ "$failures" = 0 ] && echo "ok"
exit "$failures"

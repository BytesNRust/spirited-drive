#!/bin/sh
# Drive from a whole track's Light step (the game's files needed): the panel's Drive installs the kit as a piece and runs the game on the stage shown, with the light as the panel holds it.
# The game is a stand-in that hands the installer to the real one and runs the drive headless up to the race's first key wait; its log says which light file it read.
# usage: editor_kit_drive.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA STUDIO
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
studio_cli=$5
[ -r "$orig/SIMDATA/CARFAMS/P911.CFM" ] && [ -r "$orig/SIMDATA/MISC/CL2.TRI" ] || { echo "skip: no game files in $orig"; exit 77; }

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks" "$work/pref"
"$studio_cli" track kit --data "$orig" --port-data "$data" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit "$failures"; }

cat > "$work/standin" <<EOF
#!/bin/sh
for a in "\$@"; do [ "\$a" = --install ] && exec "$tnfs" "\$@"; done
u=; prev=
for a in "\$@"; do [ "\$prev" = --user ] && u=\$a; prev=\$a; done
TNFS_PREF_DIR="$work/pref" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 \\
    TNFS_INPUT_SCRIPT=0:WAIT:mark:race_keys:90,0:WAIT:mark:never:1 "$tnfs" "\$@" >"$work/game.out" 2>&1
cp "\$u/logs/spirited-drive.log" "$work/game.log"
m=; prev=
for a in "\$@"; do [ "\$prev" = --mods ] && m=\$a; prev=\$a; done
cp "\$m"/track_light/*.txt "$work/light.seen"
echo "stand-in: raced"
[ "\${TNFS_LIGHT_EDIT:-}" = 1 ] || exit 0
exec sleep 300
EOF
chmod +x "$work/standin"

# no patience: words, they are no delay, they make every later ui- step give up after N frames (a slow machine draws later)
drive() {   # STEPS
    : > "$work/game.log"
    perl -e 'alarm 250; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$orig" --port-data "$data" --game "$work/standin" --frames 6 \
        --steps "ui-click:step_Light,$1ui-click:drive,drive-ready:30000,print-drive,drive-stop" >"$work/log" 2>&1
}

# the sun is moved: a block with nothing set is the game's own made light and the game names no file
drive "ui-click:kit_light_stage_2,sun:90,45,60," || fail "Drive on stage 2: $(tail -15 "$work/log")"
grep -q '^drive: running MYROAD2 ' "$work/log" || fail "the drive is not stage 2's: $(grep '^drive' "$work/log")"
grep -qi 'track light: .*/mods/track_light/myroad2\.txt' "$work/game.log" || fail "the game did not race stage 2 with the panel's light: $(grep -i 'track light\|fatal\|no track' "$work/game.log" "$work/game.out")"

# a cut before the node shown: the car is put at the same place of the road, which the build numbers anew
node_of() { sed -n 's/^drive: running MYROAD2 . node \([0-9]*\) .*/\1/p' "$work/log"; }
drive "ui-click:kit_light_stage_2,ui-at:node_slider,0.5,sun:90,45,60," || fail "Drive at the middle: $(tail -15 "$work/log")"
whole=$(node_of)
printf 'first\tat\tlast\tdx\tdz\ncut\t100\t200\n' > "$kit/stage2/reshape.tsv"
drive "ui-click:kit_light_stage_2,ui-at:node_slider,0.5,sun:90,45,60," || fail "Drive with a cut: $(tail -15 "$work/log")"
[ "$(node_of)" = "$((whole - 200))" ] || fail "node $whole behind a cut of 200 nodes is $((whole - 200)), the car was put at $(node_of)"

# the light goes to the game numbered as the built road: a ranged line behind the cut arrives 200 nodes earlier (the panel's file keeps the tables' numbers)
drive "ui-click:kit_light_stage_2,ui-at:node_slider,0.5,light-bright:150," || fail "Drive with a ranged line: $(tail -15 "$work/log")"
grep -q "^  brightness $((whole - 200)) $((whole - 150)) 150$" "$work/light.seen" || fail "a brightness at node $whole arrived as: $(grep brightness "$work/light.seen")"

# Card step, Drive from here: a time trial with the choice's car on the stage of the plan, from the picked stretch's first node (its road fields edited first, so an edited road races). Node 400 behind the cut
# of 200 nodes is the built road's node 200
: > "$work/game.log"
perl -e 'alarm 250; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$orig" --port-data "$data" --game "$work/standin" --frames 6 \
    --steps "ui-click:step_Card,ui-click:kit_plan_stage2,ui-at:kit_road_from,0.2,ui-text:400,key:Return,ui-click:step_Edges and scenery,ui-click:kit_road_edges,ui-click:kit_road_left_wall,ui-text:9.5,key:Return,status,ui-click:step_Card,ui-click:kit_road_property,ui-text:4,key:Return,ui-click:kit_road_drive,drive-wait:30000" >"$work/log" 2>&1 \
    || fail "Drive from here: $(tail -15 "$work/log")"
grep -q '^status: nodes 400 to 400. left wall 9.500 m' "$work/log" || fail "the stretch typed is not the one edited: $(grep '^status' "$work/log")"
# the node goes before the first colon: CI's note shows no more of the line
at=$(sed -n 's/.*TNFS_START_NODE: the player car at node \([0-9]*\)$/\1/p' "$work/game.log" | tail -1)
[ "$at" = 200 ] || fail "the car starts at node ${at:-none}, not at the stretch's 200: $(grep -i 'START_NODE\|fatal\|track piece' "$work/game.log" "$work/game.out")"
grep -qi 'myroad2' "$work/game.log" || fail "the drive is not stage 2's: $(grep -i 'track piece\|stage' "$work/game.log" | head -5)"

# the card's run_off= (the race ends that many points before the road's end): a car asked for past the finish is put before it, 600 - 181 nodes earlier than with the CD's length
rm -f "$kit/stage2/reshape.tsv"
drive "ui-click:kit_light_stage_2,ui-at:node_slider,0.99,sun:90,45,60," || fail "Drive at the end: $(tail -15 "$work/log")"
last=$(node_of)
printf 'run_off=600\n' >> "$kit/mod.ini"
drive "ui-click:kit_light_stage_2,ui-at:node_slider,0.99,sun:90,45,60," || fail "Drive at the end with run_off: $(tail -15 "$work/log")"
[ "$(node_of)" = "$((last - 419))" ] || fail "with run_off=600 the car was put at $(node_of), not $((last - 419)) ($last with the CD's finish)"

[ "$failures" -eq 0 ] && echo "editor_kit_drive: ok"
exit "$failures"

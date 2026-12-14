#!/bin/sh
# track kit and track build of a circuit, with no CD: the "CD circuit" TR1 and TR2 are made here (the Studio's New > Circuit, built), then a kit of each
# is one stage with kind=circuit and the circuit's lap set, no traits_from, and its build gives the circuit's bytes back under the new stem.
# usage: track_kit_circuit.sh EDITOR STUDIO PORT_DATA
. "$(dirname "$0")/editor_headless_common.sh"
studio=$2
port=$3
ws="$work/ws"
data="$work/cd"
mkdir -p "$ws/tracks" "$work/u" "$work/nocd" "$work/piece" "$data/SIMDATA/MISC" "$data/SIMDATA/ETRACKFM" "$data/SIMDATA/GTRACKFM"

"$editor" --workspace "$ws" --user "$work/u" --cd "$work/nocd" --port-data "$port" --game no-game --frames 6 \
    --steps ui-click:origin_new,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_circuit,patience:5,ui-click:wizard_name,patience:5,ui-text:Ring,patience:5,ui-click:wizard_create,patience:30,title >"$work/log" 2>&1 ||
    { echo "FAIL: New circuit: $(tail -3 "$work/log")" >&2; exit 1; }
"$editor" "$ws/tracks/ring" --user "$work/u" --cd "$work/nocd" --port-data "$port" --game no-game --frames 6 --build >"$work/log" 2>&1 || fail "build: $(tail -5 "$work/log")"
unzip -q "$ws/tracks/ring/build/ring.zip" -d "$work/piece" || { echo "FAIL: no zip from the build" >&2; exit 1; }
for n in 1 2 5; do
    cp "$work/piece/SIMDATA/MISC"/*1.TRI "$data/SIMDATA/MISC/TR$n.TRI"
    cp "$work/piece/SIMDATA/MISC"/*1INFO "$data/SIMDATA/MISC/TR${n}INFO"
    cp "$work/piece/SIMDATA/ETRACKFM"/*1_001.FAM "$data/SIMDATA/ETRACKFM/TR${n}_001.FAM"
    cp "$work/piece/SIMDATA/GTRACKFM"/*1_001.FAM "$data/SIMDATA/GTRACKFM/TR${n}_001.FAM"
done
# TR5 is TR1's rally road: a byte of its INFO set apart, to tell whose file a kit or a piece holds
printf 'x' >>"$data/SIMDATA/MISC/TR5INFO"

for pair in TR1:long TR2:short; do
    base=${pair%:*}
    laps=${pair#*:}
    k="$work/$base"
    "$studio" track kit --from "$base" --id my-ring --stem MYRING --out "$k" --data "$data" --port-data "$work/no-port" >"$work/log" 2>&1 || { fail "$base: track kit: $(cat "$work/log")"; continue; }
    for line in type=track kind=circuit segments=1 "laps=$laps" stem=MYRING; do
        grep -qx "$line" "$k/mod.ini" || fail "$base: mod.ini has no $line: $(cat "$k/mod.ini")"
    done
    grep -q '^traits_from=' "$k/mod.ini" && fail "$base: a circuit's card takes no traits_from"
    grep -qx "base=$base" "$k/studio/origin.ini" || fail "$base: studio/origin.ini"
    [ -f "$k/stage1/road/nodes.tsv" ] || fail "$base: no stage"
    "$studio" track build "$k" >"$work/log" 2>&1 || { fail "$base: track build: $(cat "$work/log")"; continue; }
    b="$k/build/piece/SIMDATA"
    cmp -s "$data/SIMDATA/MISC/$base.TRI" "$b/MISC/MYRING1.TRI" || fail "$base: the TRI is not the circuit's"
    cmp -s "$data/SIMDATA/MISC/${base}INFO" "$b/MISC/MYRING1INFO" || fail "$base: the INFO is not the circuit's"
    cmp -s "$data/SIMDATA/ETRACKFM/${base}_001.FAM" "$b/ETRACKFM/MYRING1_001.FAM" || fail "$base: the art is not the circuit's"
    [ -f "$k/build/my-ring.zip" ] || fail "$base: no zip"
    if [ "$base" = TR1 ]; then   # its rally races TR5's road: the kit and the piece carry it as stage 2
        [ -f "$k/stage2/road/nodes.tsv" ] || fail "TR1: the kit has no rally road"
        cmp -s "$data/SIMDATA/MISC/TR5.TRI" "$b/MISC/MYRING2.TRI" || fail "TR1: the rally TRI is not TR5's"
        cmp -s "$data/SIMDATA/MISC/TR5INFO" "$b/MISC/MYRING2INFO" || fail "TR1: the rally INFO is not TR5's"
        cmp -s "$data/SIMDATA/ETRACKFM/TR5_001.FAM" "$b/ETRACKFM/MYRING2_001.FAM" || fail "TR1: the rally art is not TR5's"
    else
        [ ! -e "$k/stage2" ] && [ ! -e "$b/MISC/MYRING2.TRI" ] || fail "$base: a rally road it does not have"
    fi
done

"$studio" track kit --from TR8 --id my-ring --stem MYRING --out "$work/r" --data "$data" --port-data "$work/no-port" >/dev/null 2>&1 && fail "TR8 was accepted"
[ -e "$work/r" ] && fail "a refused kit wrote"

[ "$failures" -eq 0 ] && echo "track_kit_circuit: ok"
exit "$failures"

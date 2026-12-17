#!/bin/sh
# The Handling step's editor (editor/handling_panel.cpp), headless, on a kit with a made-up specs.tsv (no game data): a slider writes its own row at once and no
# other, Undo and Redo walk it, a change of the card after an Undo drops the Redo, the gears past the car's box are not there, and the other steps show none of it.
# Reset to the car Physics from names is greyed until one is picked; with the game's files (original/, else that part is left out) it takes that car's engine rows.
# usage: editor_handling_step.sh EDITOR SOURCE_DIR
. "$(dirname "$0")/editor_headless_common.sh"
kit=$work/kit
mkdir -p "$work/ws" "$kit/model/near/bank" "$kit/specs"
printf 'id=own\nname=Own\nversion=1\ntype=car\nstem=MYCAR\n' >"$kit/mod.ini"
specs=$kit/specs/specs.tsv
{
    printf '# PBS\n'
    printf '0x018\tfront_drive_share\ti32\t0\n0x01c\tfront_brake_share\ti32\t45875\n0x034\tdrag\ti32\t20000\n0x03c\tpower\ti32\t40000\n'
    printf '0x054\twheel_rpm\ti32\t8000000\n0x058\tgear_limit\ti32\t7\n'
    printf '0x068\tgear_ratio\ti32\t-131072\t201195\t196608\t131072\t98304\t81920\t65536\t-5\n'
    printf '0x288\tshift_rpm\ti32\t11\t12\t13\t7000\t7000\t7000\t7000\t99999999\t-8\t-9\t256\n'
    printf '0x2b8\tdrive_ratio\ti32\t256\t260\t270\t280\t285\t-9\n'
    printf '0x0b0\tidle_rpm\ti32\t800\n'
    printf '0x088\ttorque_points\ti32\t4\n0x0b4\ttorque_start_rpm\ti32\t1000\n0x0b8\ttorque_curve\ti32\t100\t1200\t120\t1400\t130\t1600\t110\t1800\t7\t9\n'
    printf '0x374\tgrip_front\tbytes\t64c8ff00\n0x574\tgrip_rear\tbytes\t0a141e28\n'
} >"$specs"
cp "$specs" "$work/specs.orig"
studio() { TNFS_NO_SEND=1 perl -e 'alarm 60; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --window 1440x900 --frames 10 --steps "$1" >"$work/log" 2>&1; }
shows() { studio "ui-click:step_Handling,ui-click:$1" || fail "Handling: $1 is not there: $(tail -2 "$work/log")"; }
hides() { studio "ui-click:$1,ui-click:$2" && fail "$1: $2 is there"; }
rows_changed() { diff "$specs" "$work/specs.orig" | grep -c '^<'; }
power() { awk -F '\t' '$2 == "power" { print $4 }' "$specs"; }

shows handling_power
shows handling_shift_all
shows handling_ratio5   # a five-speed car
studio "ui-click:step_Handling,ui-click:handling_group0,ui-click:handling_ratio6" && fail "a five-speed car has a sixth ratio"
hides step_Card handling_power
hides step_Sound handling_power

cp "$work/specs.orig" "$specs"   # a click on a slider sets it: the file as it was
# the slider at its right end: the power row is twice what it was, every other row is as it was; Undo gives the file back, Redo the change
studio "ui-click:step_Handling,ui-at:handling_power,0.99" || fail "the Power slider: $(tail -2 "$work/log")"
[ "$(power)" -gt 75000 ] || fail "Power at the right end wrote $(power)"
[ "$(rows_changed)" = 1 ] || fail "more than the power row changed: $(diff "$work/specs.orig" "$specs")"
cp "$work/specs.orig" "$specs"
studio "ui-click:step_Handling,ui-at:handling_power,0.99,undo" || fail "Undo: $(tail -2 "$work/log")"
cmp -s "$specs" "$work/specs.orig" || fail "Undo did not give the file back: $(diff "$work/specs.orig" "$specs")"
studio "ui-click:step_Handling,ui-at:handling_power,0.99,undo,redo" || fail "Redo: $(tail -2 "$work/log")"
[ "$(power)" -gt 75000 ] || fail "Redo did not write the change again: $(power)"
# a change made after an Undo drops the Redo, whatever stack it was on
cp "$work/specs.orig" "$specs"
studio "ui-click:step_Handling,ui-at:handling_power,0.99,undo,ui-click:step_Card,ui-click:card_Year,ui-text:1995,ui-click:card_Version,redo" || true
cmp -s "$specs" "$work/specs.orig" || fail "Redo took a change older than the card's last: $(diff "$work/specs.orig" "$specs")"
# nor does it come back when that newer card change is undone and redone: the slider's Redo is gone
studio "ui-click:step_Handling,ui-at:handling_power,0.99,undo,ui-click:step_Card,ui-click:card_Year,ui-text:1995,ui-click:card_Version,undo,redo,redo" || true
cmp -s "$specs" "$work/specs.orig" || fail "the slider's Redo came back after the card change was undone: $(diff "$work/specs.orig" "$specs")"

# the torque curve drawn over with the mouse: a level stroke makes every point the same height; only the torque words change, Undo takes the stroke back whole
shows handling_curve
cp "$work/specs.orig" "$specs"
studio "ui-click:step_Handling,ui-span:handling_curve,0.01,0.99" || fail "the torque curve: $(tail -2 "$work/log")"
[ "$(rows_changed)" = 1 ] || fail "more than the curve row changed: $(diff "$work/specs.orig" "$specs")"
awk -F '\t' '$2 == "torque_curve" { exit !($4 == $6 && $6 == $8 && $8 == $10 && $4 > 0 && $5 == 1200 && $7 == 1400 && $9 == 1600 && $11 == 1800 && $12 == 7 && $13 == 9) }' "$specs" || fail "the stroke wrote $(grep torque_curve "$specs")"
cp "$work/specs.orig" "$specs"
studio "ui-click:step_Handling,ui-span:handling_curve,0.01,0.99,undo" || fail "Undo of a curve: $(tail -2 "$work/log")"
cmp -s "$specs" "$work/specs.orig" || fail "Undo did not take the whole stroke back: $(diff "$work/specs.orig" "$specs")"

# each gear's own shift point
cp "$work/specs.orig" "$specs"
studio "ui-click:step_Handling,ui-click:handling_group0,ui-click:handling_each_gear,ui-click:handling_shift1" || fail "each gear's shift point is not there: $(tail -2 "$work/log")"

# Reset to <car>: greyed with its reason until Physics from names one
cp "$work/specs.orig" "$specs"
studio "ui-click:step_Handling,ui-tip:handling_reset0" || fail "the Reset button: $(tail -2 "$work/log")"
grep -q "^ui tip: handling_reset0: Pick a car in Physics from first$" "$work/log" || fail "no reason on the greyed Reset: $(grep '^ui tip' "$work/log")"
cd_dir=$2/original
if [ -d "$cd_dir" ]; then
    studio_cd() { TNFS_NO_SEND=1 perl -e 'alarm 60; exec @ARGV' "$editor" "$kit" --cd "$(cd "$cd_dir" && pwd -P)" --workspace "$work/ws" --user "$work/u" --window 1440x900 --frames 10 --steps "$1" >"$work/log" 2>&1; }
    studio_cd "ui-click:step_Handling,ui-click:physics_box,ui-click:physics_item2,ui-click:handling_reset0" || fail "Reset to a car: $(tail -2 "$work/log")"
    [ "$(power)" != 40000 ] || fail "Reset did not take the car's power"
    grep -q "$(grep '^0x288' "$work/specs.orig")" "$specs" || fail "Reset of the Engine group touched the gearbox"
    cp "$work/specs.orig" "$specs"
    studio_cd "ui-click:step_Handling,ui-click:physics_box,ui-click:physics_item2,ui-click:handling_reset0,undo" || fail "Undo of a Reset: $(tail -2 "$work/log")"
    cmp -s "$specs" "$work/specs.orig" || fail "Undo did not take the Reset back"

    # a clone: the base car's values are marked, and one value or the curve goes back to the base's; one Undo returns it
    studio_cd "ui-click:step_Handling,ui-click:handling_base_power" && fail "a car with no base has a Base button"
    mkdir -p "$kit/studio"
    printf 'origin=clone\nbase=CZR1\n' >"$kit/studio/origin.ini"
    studio_cd "ui-click:step_Handling,ui-click:handling_base_idle_rpm" || fail "Base of one value: $(tail -2 "$work/log")"
    [ "$(rows_changed)" = 1 ] || fail "Base of one value changed $(rows_changed) rows: $(diff "$work/specs.orig" "$specs")"
    [ "$(awk -F '\t' '$2 == "idle_rpm" { print $4 }' "$specs")" != 800 ] || fail "Base did not write the base car's idle rpm"
    cp "$work/specs.orig" "$specs"
    studio_cd "ui-click:step_Handling,ui-click:handling_base_idle_rpm,undo" || fail "Undo of Base: $(tail -2 "$work/log")"
    cmp -s "$specs" "$work/specs.orig" || fail "Undo did not take the base value back"
    studio_cd "ui-click:step_Handling,ui-click:handling_base_curve" || fail "Base of the curve: $(tail -2 "$work/log")"
    [ "$(rows_changed)" = 1 ] && grep -q '^0x0b8' "$specs" || fail "Base curve changed $(diff "$work/specs.orig" "$specs")"
    cmp -s "$specs" "$work/specs.orig" && fail "Base curve changed nothing"
    cp "$work/specs.orig" "$specs"
    rm "$kit/studio/origin.ini"
fi

[ "$failures" = 0 ] || exit 1
echo "editor_handling_step: ok"

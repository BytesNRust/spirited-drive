#!/bin/sh
# A car's finding in Problems goes to the step where it is fixed: a model that does not build to Model, masks to paint again to Look.
# usage: editor_problem_step.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"
kit=$work/kit
mkdir -p "$work/ws" "$kit/model/near/bank" "$kit/art-generated/model"
printf 'id=own\nname=Own\nversion=1\ntype=car\nstem=MYCAR\n' >"$kit/mod.ini"
echo yes >"$kit/art-generated/model/imported.txt"
studio() { TNFS_NO_SEND=1 perl -e 'alarm 60; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --window 1440x900 --frames 10 --steps "$1" >"$work/log" 2>&1; }

studio "ui-click:step_Card,check,ui-focus:Problems,patience:10,ui-click:check_model,patience:5,print-step" || fail "a model finding: $(tail -3 "$work/log")"
grep -q '^step [0-9]*: Model \*' "$work/log" || fail "a model finding goes to Model: $(grep '^step\|^check' "$work/log")"
studio "ui-click:step_Card,check,ui-focus:Problems,patience:10,ui-click:check_look,patience:5,print-step" || fail "a masks finding: $(tail -3 "$work/log")"
grep -q '^step [0-9]*: Look \*' "$work/log" || fail "a masks finding goes to Look: $(grep '^step\|^check' "$work/log")"

[ "$failures" = 0 ] && echo ok
exit "$failures"

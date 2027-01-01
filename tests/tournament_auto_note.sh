#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tests/tournament_auto.cmake with a game that never ends: the test stops it before ctest would (BUDGET, the seconds for all its walks) and says in GATE-LOG lines
# (tools/ci_gate_notes.sh prints them in the public CI log) which walk it was, how long each took, its last mark and how long the game's log had been still.
# usage: tests/tournament_auto_note.sh <source dir> <cmake>
set -eu
src=${1:?source dir}
cmake=${2:?cmake}
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_auto_note.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
cat > "$work/game" <<'G'
#!/bin/sh
while [ $# -gt 1 ]; do [ "$1" = --user ] && user=$2; shift; done
mkdir -p "$user/logs"
printf 'mark:screen=central\nmark:race_start\nsaved /srv/someone/x.sav\n' > "$user/logs/spirited-drive.log"
exec sleep 30
G
chmod +x "$work/game"
t0=$(date +%s)
rc=0
"$cmake" -DTNFS="$work/game" -DREPO="$src" -DWORK="$work/w" -DBUDGET=3 -P "$src/tests/tournament_auto.cmake" > "$work/out" 2>&1 || rc=$?
[ "$rc" != 0 ] || fail "a game that never ends passed"
[ $(($(date +%s) - t0)) -lt 20 ] || fail "the game was not stopped at the budget"
mkdir -p "$work/b/Testing/Temporary"
cp "$work/out" "$work/b/Testing/Temporary/LastTest.log"
public=$(sh "$src/tools/ci_gate_notes.sh" "$work/b")
has() { case $public in *"$1"*) ;; *) cat "$work/out"; fail "no «$1» in: $public" ;; esac; }
has 'tournament_auto: walk race stopped at the limit'
has 'walks race '
has ' s, log still for '
has 'last mark race_start'
has 'last line saved x.sav'
case $public in *someone*) fail "a path in: $public" ;; esac
echo ok

#!/bin/sh
# The link layer's mutable variables, file by file, are exactly those its table lists (game/frontend/link_node.h): the network sim swaps a machine's state by
# those tables, so a variable left out would be shared by every machine of a test. Reads the objects the game links (release; the sanitizers add globals).
# usage: link_node_parts.sh SOURCE_DIR BUILD_DIR OBJDUMP
set -eu
src=${1:?source dir}
build=${2:?build dir}
objdump=${3:?objdump}

# file, then the target whose object the game links; a third field "none": the file keeps no state (no table, no mutable variable)
FILES="game/frontend/link_game.c:tnfs game/frontend/link_session.c:tnfs game/frontend/link_central.c:tnfs game/frontend/link_messages.c:tnfs
game/frontend/link_race.c:tnfs game/frontend/link_banner.c:tnfs_game_logic game/frontend/link_mode.c:tnfs_game_logic
game/frontend/net_return.c:tnfs_game_logic game/frontend/net_others.c:tnfs_game_logic game/race/lobby_rules.c:tnfs_game_logic game/race/session_rules.c:tnfs_game_logic
game/race/race_link.c:tnfs_game_logic:none game/race/drive_clock.c:tnfs_game_logic:none"

failed=0
tmp=$(mktemp -d)
trap 'rm -rf "${tmp:?}"' EXIT
for entry in $FILES; do
    file=${entry%%:*}
    target=${entry#*:}
    kind=table
    case $target in *:none) target=${target%:none} kind=none ;; esac
    object=$build/CMakeFiles/$target.dir/$file.o
    [ -f "$object" ] || object=$build/CMakeFiles/$target.dir/$file.obj
    if [ ! -f "$object" ]; then
        echo "FAIL $file: no object at $object"
        failed=1
        continue
    fi
    # mutable data: macOS __DATA,__data/__bss/__common; ELF .data*, .bss*, COMMON (not .data.rel.ro: const)
    "$objdump" -t "$object" | awk '
        / O / || /\*COM\*/ {
            sect = ""; name = $NF
            for (i = 1; i <= NF; i++) if ($i ~ /^(__DATA,__(data|bss|common))$/ || $i ~ /^\.(data|bss)/ || $i == "*COM*") sect = $i
            if (sect == "" || sect ~ /^\.data\.rel\.ro/) next
            sub(/^_/, "", name); print name
        }' | sort -u >"$tmp/symbols"
    grep -o 'LINK_NODE_PART([A-Za-z_][A-Za-z_0-9]*)' "$src/$file" | sed 's/LINK_NODE_PART(\(.*\))/\1/' | sort -u >"$tmp/table"
    extra=$(comm -23 "$tmp/symbols" "$tmp/table" | tr '\n' ' ')
    missing=$(comm -13 "$tmp/symbols" "$tmp/table" | tr '\n' ' ')
    if [ -n "$extra" ]; then
        echo "FAIL $file: mutable, not in its table: $extra"
        failed=1
    fi
    if [ -n "$missing" ]; then
        echo "FAIL $file: in its table, not a mutable variable of the object: $missing"
        failed=1
    fi
    # data objdump cannot name: a file-scope compound literal
    if grep -n '^[A-Za-z].*= *&*([A-Za-z_][A-Za-z_0-9 ]*) *{' "$src/$file"; then
        echo "FAIL $file: a file-scope compound literal (unnamed mutable data)"
        failed=1
    fi
    if [ "$kind" = none ]; then
        [ ! -s "$tmp/table" ] || { echo "FAIL $file: keeps no state, so it has no table"; failed=1; }
    else
        [ -s "$tmp/table" ] || { echo "FAIL $file: no table"; failed=1; }
    fi
done
[ "$failed" = 0 ] && echo "link node parts: every mutable variable listed"
exit "$failed"

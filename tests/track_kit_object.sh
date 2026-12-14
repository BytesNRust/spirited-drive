#!/bin/sh
# A new scenery object added to a whole track's stage (studio/track_kit_object.h), with no CD (tests/track_kit_fixture.sh): an OBJ and its
# pictures into the kit, a descriptor of the road for it, and the built art of the stage carrying it.
# usage: track_kit_object.sh STUDIO TEST_PROGRAM
set -u
studio=$1
unit=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }

mkdir "$work/model"
cp "$work/p.png" "$work/model/wall.png"
printf 'newmtl wall\nmap_Kd wall.png\n' > "$work/model/shed.mtl"
printf 'mtllib shed.mtl\nv -1 0 0\nv 1 0 0\nv 1 2 0\nv -1 2 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl wall\nf 1/1 2/2 3/3 4/4\n' > "$work/model/shed.obj"
printf 'mtllib gone.mtl\nv 0 0 0\n' > "$work/model/no-mtl.obj"

"$unit" "$kit" "$work/model/shed.obj" "$work/model/no-mtl.obj" || fail "track_kit_add_object"
exit $((failures > 0))

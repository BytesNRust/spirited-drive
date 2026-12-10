#!/bin/sh
# Every track light file of data/track_light is on the open-tunnel scale and says so (the marker line of tools/light_tunnel_scale.py), so that tool, run over them, changes none:
# a second conversion would make every tunnel 2.55 times darker. usage: light_files_marked.sh REPO WORK
set -eu
REPO=$1 WORK=$2
MARKER='# tunnel looks: percent of the open road (light_tunnel_scale.py)'
mkdir -p "$WORK"
RUN=$(mktemp -d "$WORK/run.XXXXXX")
trap 'find "$RUN" -delete' EXIT
n=0
for f in "$REPO"/data/track_light/*.txt; do
    grep -qxF "$MARKER" "$f" || { echo "no marker: $f" >&2; exit 1; }
    cp "$f" "$RUN/"
    n=$((n + 1))
done
[ "$n" -gt 0 ] || { echo "no light files" >&2; exit 1; }
python3 "$REPO/tools/light_tunnel_scale.py" "$RUN"/*.txt | grep -qv "already converted" && { echo "the converter changed a marked file" >&2; exit 1; }
for f in "$REPO"/data/track_light/*.txt; do cmp -s "$f" "$RUN/$(basename "$f")" || { echo "changed: $f" >&2; exit 1; }; done
echo "ok: $n files"

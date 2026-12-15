#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The macOS zip RecompLauncher installs: the app and recomplauncher.json side by side at the top of the zip (the launcher's rule for a Mac game).
#
#   tools/package_macos_zip.sh APP JSON OUT.zip
#
# The app is the one the release signed, notarized and stapled: it is copied as it is (ditto keeps the signature, the links and the extended attributes).
set -eu
[ $# -eq 3 ] || { echo "usage: $0 APP JSON OUT.zip" >&2; exit 2; }
app=$1 json=$2 out=$3
[ -d "$app" ] || { echo "no app at $app" >&2; exit 1; }
[ -f "$json" ] || { echo "no recomplauncher.json at $json" >&2; exit 1; }
stage=$(mktemp -d)
trap 'find "${stage:?}" -delete' EXIT
ditto "$app" "$stage/$(basename "$app")"
cp "$json" "$stage/recomplauncher.json"
rm -f "$out"
ditto -c -k --sequesterRsrc "$stage" "$out"
echo "$out"

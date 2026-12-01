#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Notarizes a DMG that tools/package_macos.sh signed with a Developer ID (SIGN_IDENTITY), staples the ticket to it and checks that Gatekeeper accepts
# the DMG and the app inside it, as a player's Mac will after a download.
#
#   tools/notarize_macos.sh DMG     environment: APPLE_API_KEY_PATH (the .p8), APPLE_API_KEY_ID, APPLE_API_ISSUER_ID (an App Store Connect API key)
#
# Apple's answer takes minutes; after 30 the submission is given up. A refused submission prints Apple's log (which file, which problem) and fails.
# Stapling changes the DMG: its checksum is taken after this script.
set -eu

[ $# -eq 1 ] || { echo "usage: $0 DMG" >&2; exit 2; }
DMG=$1
[ -f "$DMG" ] || { echo "no DMG at $DMG" >&2; exit 1; }
: "${APPLE_API_KEY_PATH:?the .p8 of the App Store Connect API key}"
: "${APPLE_API_KEY_ID:?the release environment has no APPLE_API_KEY_ID secret}"
: "${APPLE_API_ISSUER_ID:?the release environment has no APPLE_API_ISSUER_ID secret}"
[ -f "$APPLE_API_KEY_PATH" ] || { echo "no API key at $APPLE_API_KEY_PATH" >&2; exit 1; }

work=$(mktemp -d)
mp="$work/mount"
cleanup() {
    [ ! -d "$mp" ] || hdiutil detach "$mp" -force -quiet 2>/dev/null || true
    rm -rf "${work:?}"
}
trap cleanup EXIT

# field NAME: that field of notarytool's JSON answer, empty when there is none (plutil prints its error on stdout: only its exit status is trusted)
field() { if v=$(plutil -extract "$1" raw -o - "$work/submit.json" 2>/dev/null); then printf '%s' "$v"; fi; }
auth() { "$@" --key "$APPLE_API_KEY_PATH" --key-id "$APPLE_API_KEY_ID" --issuer "$APPLE_API_ISSUER_ID"; }

codesign --verify --strict "$DMG" || { echo "$DMG has no valid signature: package it with SIGN_IDENTITY set" >&2; exit 1; }

echo "notarizing $DMG"
# a submission that got no id never reached Apple (network, Apple's service down): tried again, 3 times in all, a minute apart. One with an id has Apple's
# answer (or is still being looked at after the time limit) and is never sent again.
id="" status=""
for try in 1 2 3; do
    auth xcrun notarytool submit "$DMG" --wait --timeout 30m --output-format json > "$work/submit.json" || true
    id=$(field id) status=$(field status)
    [ -z "$id" ] || break
    [ "$try" = 3 ] || { echo "no answer from the notary service (try $try of 3), again in ${NOTARY_RETRY_WAIT:-60} s" >&2; sleep "${NOTARY_RETRY_WAIT:-60}"; }
done
echo "submission ${id:-?}: ${status:-no answer}"
if [ "$status" != Accepted ]; then
    cat "$work/submit.json" >&2 || true
    [ -z "$id" ] || auth xcrun notarytool log "$id" >&2 || true
    exit 1
fi

xcrun stapler staple "$DMG"
xcrun stapler validate "$DMG"
spctl --assess --type open --context context:primary-signature -vv "$DMG"

mkdir -p "$mp"
hdiutil attach "$DMG" -mountpoint "$mp" -nobrowse -readonly -quiet
for app in "$mp"/*.app; do
    spctl --assess --type execute -vv "$app"
done
echo "notarized and stapled: $DMG"

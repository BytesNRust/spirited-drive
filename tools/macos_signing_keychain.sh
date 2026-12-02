#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The signing keychain of a release job (release.yml, build-macos): a throwaway keychain with the Developer ID certificate and its key, and Apple's
# Developer ID G2 intermediate (a Keychain Access export holds the certificate only; without the intermediate codesign finds no valid identity).
#
#   tools/macos_signing_keychain.sh create KEYCHAIN    environment: MACOS_CERT_P12_BASE64, MACOS_CERT_PASSWORD, SIGN_IDENTITY
#   tools/macos_signing_keychain.sh delete KEYCHAIN
#
# create puts the keychain first in the user search list (codesign and package_macos.sh find the identity there) and fails when SIGN_IDENTITY is not
# a valid code signing identity in it. delete removes it and takes it off the search list; it never fails (it runs after a failed step too).
set -eu

# Apple's "Developer ID Certification Authority" G2 (https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer, valid to 2031-09-17)
# (both can be overridden by the environment: tests/macos_signing.sh uses a made-up intermediate; the digest is checked either way)
G2_URL=${G2_URL:-https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer}
G2_SHA256=${G2_SHA256:-f16cd3c54c7f83cea4bf1a3e6a0819c8aaa8e4a1528fd144715f350643d2df3a}

usage() { echo "usage: $0 create|delete KEYCHAIN" >&2; exit 2; }
[ $# -eq 2 ] || usage
KEYCHAIN=$2

case "$1" in
create)
    : "${MACOS_CERT_P12_BASE64:?the release environment has no MACOS_CERT_P12_BASE64 secret}"
    : "${MACOS_CERT_PASSWORD:?the release environment has no MACOS_CERT_PASSWORD secret}"
    : "${SIGN_IDENTITY:?the release environment has no MACOS_SIGN_IDENTITY secret}"
    work=$(mktemp -d)
    trap 'rm -rf "${work:?}"' EXIT
    kc_password=$(openssl rand -hex 24)

    security create-keychain -p "$kc_password" "$KEYCHAIN"
    security set-keychain-settings -lut 7200 "$KEYCHAIN"   # stays unlocked for the job (2 h), locks by itself after
    security unlock-keychain -p "$kc_password" "$KEYCHAIN"

    printf '%s' "$MACOS_CERT_P12_BASE64" | base64 --decode > "$work/cert.p12"
    security import "$work/cert.p12" -k "$KEYCHAIN" -f pkcs12 -P "$MACOS_CERT_PASSWORD" -T /usr/bin/codesign >/dev/null
    rm -f "$work/cert.p12"

    curl -fsSL --retry 3 -o "$work/g2.cer" "$G2_URL"
    echo "$G2_SHA256  $work/g2.cer" | shasum -a 256 -c - >/dev/null || { echo "Apple's G2 intermediate does not have the expected SHA-256" >&2; exit 1; }
    # the owner's .p12 may already carry the intermediate: importing it again is "The specified item already exists in the keychain". It is imported only when
    # the keychain does not hold it (find-certificate -Z prints the SHA-256 and the SHA-1 of each certificate); every other import error still fails.
    g2_sha1=$(shasum -a 1 < "$work/g2.cer" | cut -d' ' -f1)
    if security find-certificate -a -Z "$KEYCHAIN" | grep -qiE "hash: ($G2_SHA256|$g2_sha1)\$"; then
        echo "Apple's G2 intermediate is already in the keychain (it came with the .p12)"
    else
        security import "$work/g2.cer" -k "$KEYCHAIN" >/dev/null
    fi

    # codesign may use the key without a password prompt (there is no one to answer it on a runner)
    security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$kc_password" "$KEYCHAIN" >/dev/null
    # the new keychain first, then the ones already listed (security prints each path in double quotes, one per line: the quotes are taken off and each line
    # is one word, a space in a path too; nothing in a path is run)
    old_list=$(security list-keychains -d user | sed 's/^ *"//; s/"$//')
    set -- "$KEYCHAIN"
    while IFS= read -r kc; do [ -z "$kc" ] || set -- "$@" "$kc"; done <<LIST
$old_list
LIST
    security list-keychains -d user -s "$@"

    if ! security find-identity -v -p codesigning "$KEYCHAIN" | grep -qF "$SIGN_IDENTITY"; then
        echo "MACOS_SIGN_IDENTITY is not a valid code signing identity in the imported certificate; the identities found:" >&2
        security find-identity -p codesigning "$KEYCHAIN" | sed 's/"[^"]*"/"…"/' >&2   # hashes only: the names stay out of the log
        exit 1
    fi
    echo "signing keychain ready: $KEYCHAIN"
    ;;
delete)
    security delete-keychain "$KEYCHAIN" 2>/dev/null || true
    ;;
*) usage ;;
esac

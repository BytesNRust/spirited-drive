#!/bin/sh
# The macOS release is signed with the Developer ID and notarized (owner 2026-12-01). Checked here, with no Apple account and no network:
#  - release.yml: build-macos takes the environment "release" (the secrets); the keychain is made before packaging, the package is signed with the identity,
#    the DMG is notarized after it, its checksum taken after stapling (stapling changes the DMG), the keychain and API key removed even after a failure;
#  - package_macos.sh: hardened runtime and timestamp with SIGN_IDENTITY, ad hoc without it (Build Test and dev Macs);
#  - notarize_macos.sh, with made-up xcrun/codesign/spctl/hdiutil: an accepted submission is stapled and checked; a refused one prints Apple's log, is not
#    stapled and fails;
#  - macos_signing_keychain.sh: a missing secret fails before any keychain is made.
# usage: tests/macos_signing.sh <repo root>      Where there is no plutil (not a Mac) the notarize part is skipped.
set -u
repo=$1
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
rel=$repo/.github/workflows/release.yml
pk=$repo/tools/package_macos.sh

# --- release.yml: build-macos job only
job=$(awk '/^  build-macos:/ {f=1; print; next} f && /^  [a-z]/ {exit} f' "$rel")
printf '%s\n' "$job" | grep -q '^    environment: release$' || fail "build-macos does not use the environment release"
line() { printf '%s\n' "$job" | grep -n -- "$1" | head -1 | cut -d: -f1; }
kc=$(line 'macos_signing_keychain.sh create')
pkg=$(line 'tools/package_macos.sh build/rel dist')
nt=$(line 'tools/notarize_macos.sh')
sum=$(line 'shasum -a 256')
del=$(line 'macos_signing_keychain.sh delete')
up=$(line 'actions/upload-artifact')
for v in kc pkg nt sum del up; do eval "[ -n \"\$$v\" ]" || fail "build-macos has no step for $v"; done
if [ -n "$kc$pkg$nt$sum$del$up" ] && [ "$fails" = 0 ]; then
    [ "$kc" -lt "$pkg" ] || fail "the keychain is made after packaging"
    [ "$pkg" -lt "$nt" ] || fail "notarization comes before packaging"
    [ "$nt" -lt "$sum" ] || fail "the checksum is taken before stapling"
    [ "$sum" -lt "$up" ] || fail "the DMG is uploaded before its checksum"
    [ "$(printf '%s\n' "$job" | grep -c 'shasum -a 256')" = 1 ] || fail "the DMG's checksum is taken more than once"
fi
printf '%s\n' "$job" | grep -B3 'macos_signing_keychain.sh delete' | grep -q 'if: always()' || fail "the keychain is not removed after a failed step"
printf '%s\n' "$job" | grep -q 'SIGN_IDENTITY: ${{ secrets.MACOS_SIGN_IDENTITY }}' || fail "the package is not signed with MACOS_SIGN_IDENTITY"
grep -q 'environment: release' "$repo/.github/workflows/build-test.yml" && fail "Build Test asks for the signing secrets (it must stay ad hoc)"

# --- package_macos.sh: the two ways it signs
grep -q 'codesign --force --options runtime --timestamp --sign "$SIGN_IDENTITY"' "$pk" || fail "package_macos.sh does not sign with hardened runtime and timestamp"
grep -q 'codesign --force --sign - ' "$pk" || fail "package_macos.sh lost the ad hoc signature for builds without an identity"
grep -q 'codesign --force --timestamp --sign "$SIGN_IDENTITY" "$DMG"' "$pk" || fail "package_macos.sh does not sign the DMG"

# --- macos_signing_keychain.sh: no secret, no keychain
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
mkdir "$work/bin"
printf '#!/bin/sh\necho "security $*" >> "%s/calls"\n' "$work" > "$work/bin/security"
chmod +x "$work/bin/security"
if env -u MACOS_CERT_P12_BASE64 PATH="$work/bin:$PATH" MACOS_CERT_PASSWORD=x SIGN_IDENTITY=x \
       sh "$repo/tools/macos_signing_keychain.sh" create "$work/k.keychain-db" > /dev/null 2> "$work/err"; then
    fail "the keychain was made without MACOS_CERT_P12_BASE64"
fi
grep -q MACOS_CERT_P12_BASE64 "$work/err" || fail "a missing certificate secret is not named"
[ ! -f "$work/calls" ] || fail "security ran before the secrets were checked"

# --- notarize_macos.sh with made-up tools
if ! command -v plutil > /dev/null 2>&1; then
    [ "$fails" = 0 ] && { echo "SKIPPED-PART: macos_signing: no plutil, the notarize part is skipped (the other checks are ok)"; exit 0; }
    exit 1
fi
calls=$work/calls
for t in codesign spctl; do
    printf '#!/bin/sh\necho "%s $*" >> "%s"\n' "$t" "$calls" > "$work/bin/$t"
done
# hdiutil attach: the mount point gets the app
printf '#!/bin/sh\necho "hdiutil $*" >> "%s"\nif [ "$1" = attach ]; then while [ $# -gt 0 ]; do [ "$1" = -mountpoint ] && mkdir -p "$2/Spirited Drive.app"; shift; done; fi\n' "$calls" > "$work/bin/hdiutil"
# xcrun notarytool submit prints the answer in $NOTARY_STATUS
printf '#!/bin/sh\necho "xcrun $*" >> "%s"\nif [ "$2" = submit ]; then printf "{\\"id\\":\\"abc-123\\",\\"status\\":\\"%%s\\"}\\n" "$NOTARY_STATUS"; fi\n' "$calls" > "$work/bin/xcrun"
chmod +x "$work/bin/"*
: > "$work/game.dmg"
: > "$work/AuthKey.p8"
notarize() { rm -f "$calls"; env PATH="$work/bin:$PATH" NOTARY_STATUS="$1" APPLE_API_KEY_PATH="$work/AuthKey.p8" APPLE_API_KEY_ID=K APPLE_API_ISSUER_ID=I \
                 sh "$repo/tools/notarize_macos.sh" "$work/game.dmg" > "$work/out" 2>&1; }

if notarize Accepted; then
    grep -q 'xcrun notarytool submit .*game.dmg --wait' "$calls" || fail "the DMG was not submitted with --wait"
    grep -q 'xcrun notarytool submit .*--key .*AuthKey.p8 --key-id K --issuer I' "$calls" || fail "the submission does not use the API key"
    grep -q 'xcrun stapler staple .*game.dmg' "$calls" || fail "an accepted DMG was not stapled"
    grep -q 'xcrun stapler validate' "$calls" || fail "the staple is not validated"
    grep -q 'spctl --assess --type execute .*Spirited Drive.app' "$calls" || fail "Gatekeeper is not asked about the app in the DMG"
    grep -q 'hdiutil detach' "$calls" || fail "the DMG stays mounted"
else
    fail "an accepted submission failed: $(cat "$work/out")"
fi
if notarize Invalid; then
    fail "a refused submission passed"
else
    grep -q 'xcrun notarytool log abc-123' "$calls" || fail "a refused submission does not print Apple's log"
    grep -q 'stapler staple' "$calls" && fail "a refused DMG was stapled"
fi

[ "$fails" = 0 ] || exit 1
echo "ok"

#!/bin/sh
# The files a release offers, and where the game's update notice sends a player: the notice opens UPDATE_RELEASES_PAGE ("the latest release"), so every platform's download has to be on the SAME release and a player has to
# find his file there by its name. Checks the release workflow and the Windows packer (pure text, no build): one workflow on the v* tags, ONE `gh release create` (a draft, with the tag verified) in the one job that may
# write, which needs every build (no wait loop, no draft when one build fails), the names of the files do not collide (one checksum list a platform), the zip is named Spirited-Drive-<version>-windows-x64.zip by the packer
# and the workflow checks the build's version against the tag.
# usage: tests/release_assets.sh      (run from the repo's root)
set -u
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh tools/ci_name.sh "$1"; }
wf_release=$(name release_workflow) &&
    wf_build_test=$(name build_test_workflow) || { echo "release_assets: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
fail=0
bad() { echo "FAIL: $1"; fail=1; }
rel=.github/workflows/${wf_release}
pack=tools/package_windows.sh
page=$(sed -n 's|^#define UPDATE_RELEASES_PAGE  *"\(.*\)"|\1|p' core/update/update_check.h)
for f in "$rel" "$pack" core/update/update_check.h; do [ -f "$f" ] || bad "$f is missing"; done
[ $fail -eq 0 ] || exit 1
case "$page" in */releases/latest) ;; *) bad "the update notice does not open the latest release's page ($page)" ;; esac
grep -q "tags: \['v\*'\]" "$rel" || bad "the release workflow does not trigger on the v* tags"
[ -e .github/workflows/release-macos.yml ] || [ -e .github/workflows/release-windows.yml ] && bad "an old per-platform release workflow is still there: two releases for one version, and the notice sees only one"
[ "$(grep -c 'gh release create' "$rel")" = 1 ] || bad "the release workflow does not open exactly one release"
# the Windows job's default shell is msys2: a `run` step before setup-msys2 installs it fails with "msys2: command not found" (the rc1 dry run)
first_run=$(awk '/^  build-windows:/ {f=1; next} /^  [a-z-]+:$/ {f=0} f && /^        run:/ {print NR; exit}' "$rel")
msys_setup=$(grep -n 'msys2/setup-msys2' "$rel" | head -1 | cut -d: -f1)
{ [ -n "$first_run" ] && [ -n "$msys_setup" ] && [ "$msys_setup" -lt "$first_run" ]; } || bad "a run step of build-windows comes before setup-msys2 (its shell is msys2, not there yet)"
grep -q 'gh release create "\$GITHUB_REF_NAME"' "$rel" || bad "the release workflow does not open the tag's release"
grep -q -- '--draft' "$rel" || bad "the release is not a draft"
grep -q -- '--verify-tag' "$rel" || bad "the release does not verify the tag exists"
grep -q 'gh release upload' "$rel" && bad "something uploads into a release after it was created: the wait loop is gone, the one publish job creates it whole"
grep -q 'needs: \[on-main, build-macos, build-windows, build-linux\]' "$rel" || bad "the publish job does not need the on-main check and every build"
# the release builds and checks the packages; the tests ran on the commit before it reached main (on-main asks for those runs)
grep -v '^ *#' "$rel" | grep -q 'nightly-checks\|ctest' && bad "the release repeats tests: the candidate Gate and Checks ran them on this commit"
for check in 'check_dmg_contents.sh dist' 'installer_smoke.sh dist' 'mods-list' 'appimage_smoke.sh dist' 'lintian --fail-on' 'sha256sum'; do
    grep -q -- "$check" "$rel" || bad "the release no longer checks its files ($check)"
done
# only checked downloads come from a cache, and a release writes none. A cache is unpacked wherever its archive says (tar -P), before anything can check it: only
# the job "downloads", which builds nothing, restores one; the builds take its files as the run's artifact and check them again
grep -q 'actions/cache/save\|actions/cache@' "$rel" && bad "the release writes a cache"
restores_outside=$(awk '/^  [a-z][a-z0-9-]*:$/ { job = $1 } /uses: actions\/cache/ && job != "downloads:" { print job }' "$rel")
[ -z "$restores_outside" ] || bad "a release job that builds restores a cache: $restores_outside"
grep -q 'uses: actions/cache/restore' "$rel" || bad "the release's downloads job does not restore the cache"
grep -v '^ *#' "$rel" | grep -q 'curl .*appimagetool\|fetch .*libsdl-org' && bad "the release downloads past tools/fetch_pinned.sh"
for job in build-macos build-linux; do
    body=$(awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$rel")
    printf '%s\n' "$body" | grep -Eq '^    needs: (downloads|\[(.*, )?downloads(, .*)?\])$' || bad "$job does not wait for the downloads"
    printf '%s\n' "$body" | grep -q 'name: pinned-downloads' || bad "$job does not take the downloads artifact"
    printf '%s\n' "$body" | grep -q 'tools/fetch_pinned.sh sdl' || bad "$job does not check SDL's sources again"
done
grep -q 'tools/fetch_pinned.sh appimage "$RUNNER_TEMP/pinned/appimage-tools"' "$rel" || bad "the Linux job does not check appimagetool again"
grep -q 'actions/cache/save' .github/workflows/${wf_build_test} && grep -q 'tools/fetch_pinned.sh appimage' .github/workflows/${wf_build_test} || bad "Build Test does not fill the downloads' cache the release restores"
for key in pinned-appimage- pinned-sdl-; do
    [ "$(grep -h "key: $key" "$rel" | sed 's/^ *//' | sort -u)" = "$(grep -h "key: $key" .github/workflows/${wf_build_test} | sed 's/^ *//' | sort -u)" ] || bad "the release and Build Test do not use the same $key key"
done
grep -q 'merge-base --is-ancestor "\$GITHUB_SHA" origin/main' "$rel" || bad "the release does not check the tagged commit is an ancestor of origin/main"
[ "$(grep -c 'contents: write' "$rel")" = 1 ] || bad "more than one job (or none) may write to the repository: only publish may"
grep -q 'dist/\*.dmg' "$rel" && grep -q 'dist/\*.zip' "$rel" || bad "the release does not offer the DMG and the zip"
grep -q 'dist/\*-setup.exe' "$rel" || bad "the installer is not offered by the release (the installer commit is the one to take out, with this line)"
grep -q 'dist/\*\.AppImage dist/\*\.deb dist/SHA256SUMS.txt --draft' "$rel" || bad "the release does not offer the AppImage, the .deb and the one checksum list, and no other list"
grep -q 'tools/release_checksums.sh dist' "$rel" || bad "the publish job does not make the one checksum list of every asset"
grep -q 'tools/package_deb.sh build/rel dist' "$rel" || bad "the release does not build the .deb"
grep -q 'tools/deb_smoke.sh dist/\*\.deb' "$rel" || bad "the .deb is not installed, upgraded and removed before it is released"
grep -q 'Spirited-Drive-\$VERSION-linux-\$DEB_ARCH.deb' tools/package_deb.sh 2>/dev/null && grep -q '^Architecture: \$DEB_ARCH$' tools/package_deb.sh || bad "the .deb is not named, or marked, for the architecture it is packed on"
# the packages are named for the machine that packs them: the program is built there (a fake uname stands for it)
fake=$(mktemp -d)
for arch in "x86_64 amd64" "aarch64 arm64"; do
    printf '#!/bin/sh\necho %s\n' "${arch% *}" > "$fake/uname"; chmod +x "$fake/uname"
    got=$(PATH="$fake:$PATH" sh -c '. tools/linux_arch.sh && echo "$ARCH_NAME $DEB_ARCH"' 2>/dev/null)
    [ "$got" = "$arch" ] || bad "a ${arch% *} machine does not make ${arch% *} packages (got: $got)"
done
printf '#!/bin/sh\necho riscv64\n' > "$fake/uname"
PATH="$fake:$PATH" sh -c '. tools/linux_arch.sh' >/dev/null 2>&1 && bad "a machine there is no package for packs one anyway"
for script in tools/package_appimage.sh tools/package_deb.sh; do
    grep -q '^\. "$SRC_DIR/tools/linux_arch.sh"$' "$script" || bad "$script does not take its architecture from tools/linux_arch.sh"
done

# the one checksum list, on made-up assets: every asset in it, each as its build job listed it (the few tiny files stay in the system's temporary folder)
sums=$(mktemp -d)
sha() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$@"; else shasum -a 256 "$@"; fi; }
for f in a.dmg a-windows-x64.zip a-setup.exe a.AppImage a.deb; do printf '%s\n' "$f" > "$sums/$f"; done
(cd "$sums" && sha a.dmg > SHA256SUMS-macos.txt && sha a-windows-x64.zip a-setup.exe | sed 's/  / */' > SHA256SUMS-windows.txt && sha a.AppImage a.deb > SHA256SUMS-linux.txt)
if sh tools/release_checksums.sh "$sums" >/dev/null 2>&1; then
    [ "$(grep -c . "$sums/SHA256SUMS.txt")" = 5 ] || bad "the one list does not have the five assets"
    (cd "$sums" && sha -c SHA256SUMS.txt >/dev/null 2>&1) || bad "the one list does not check with sha256sum -c"
    grep -q '\*' "$sums/SHA256SUMS.txt" && bad "the one list keeps the binary mark of one system"
else
    bad "release_checksums.sh fails on a whole set of assets"
fi
printf 'changed\n' > "$sums/a.deb"
sh tools/release_checksums.sh "$sums" >/dev/null 2>&1 && bad "an asset that is not what its build job listed gets into the list"
printf 'a.deb\n' > "$sums/a.deb"
printf 'x\n' > "$sums/unlisted.AppImage"
sh tools/release_checksums.sh "$sums" >/dev/null 2>&1 && bad "an asset no build job listed gets into the list"
sums=$(mktemp -d)
printf 'a\n' > "$sums/a.dmg"
(cd "$sums" && sha a.dmg > SHA256SUMS-macos.txt)
sh tools/release_checksums.sh "$sums" >/dev/null 2>&1 && bad "a release without some system's files gets a list"
# the AppImage is offered twice: under its versioned name and under one that never changes (releases/latest/download/<name> always gets the newest). The step's own commands, on made-up files
step=$(awk '/^      - name: / { on = index($0, "The AppImage under its fixed name") > 0; next } on && /^      - / { on = 0 } on && /^        run: \|$/ { body = 1; next } on && body && /^          / { print substr($0, 11); next } { body = 0 }' "$rel")
[ -n "$step" ] || bad "the release workflow has no step that copies the AppImage under its fixed name and lists the checksums"
linux=$(mktemp -d)
mkdir "$linux/dist"
printf 'app\n' > "$linux/dist/Spirited-Drive-9.8.7-linux-x86_64.AppImage"
printf 'deb\n' > "$linux/dist/Spirited-Drive-9.8.7-linux-amd64.deb"
if command -v sha256sum >/dev/null 2>&1; then shim=; else shim='sha256sum() { shasum -a 256 "$@"; };'; fi
if [ -n "$step" ] && (cd "$linux" && bash -eo pipefail -c "$shim$step") >/dev/null 2>&1; then
    # by their checksums, not by cmp: the release's Windows job runs this test and its MSYS2 has no diffutils
    [ -f "$linux/dist/Spirited-Drive-linux-x86_64.AppImage" ] && [ "$(sha < "$linux/dist/Spirited-Drive-9.8.7-linux-x86_64.AppImage")" = "$(sha < "$linux/dist/Spirited-Drive-linux-x86_64.AppImage")" ] || bad "the fixed-name AppImage is not a copy of the versioned one"
    [ "$(ls "$linux/dist" | grep -c '\.deb$')" = 1 ] || bad "something besides the AppImage got a second name"
    printf 'a\n' > "$linux/dist/a.dmg"; printf 'b\n' > "$linux/dist/a-windows-x64.zip"; printf 'c\n' > "$linux/dist/a-setup.exe"
    (cd "$linux/dist" && sha a.dmg > SHA256SUMS-macos.txt && sha a-windows-x64.zip a-setup.exe > SHA256SUMS-windows.txt)
    if sh tools/release_checksums.sh "$linux/dist" >/dev/null 2>&1; then
        for name in Spirited-Drive-9.8.7-linux-x86_64.AppImage Spirited-Drive-linux-x86_64.AppImage Spirited-Drive-9.8.7-linux-amd64.deb; do
            [ "$(grep -c "  $name\$" "$linux/dist/SHA256SUMS.txt")" = 1 ] || bad "the one checksum list does not name $name once"
        done
    else
        bad "release_checksums.sh refuses the Linux job's files"
    fi
else
    [ -z "$step" ] || bad "the fixed-name step fails on made-up files"
fi
# ... and it must reach the release: the step runs before the Linux job's upload, which takes every AppImage
upload_line=$(grep -n 'name: linux-appimage' "$rel" | head -1 | cut -d: -f1)
step_line=$(grep -n 'The AppImage under its fixed name' "$rel" | head -1 | cut -d: -f1)
{ [ -n "$step_line" ] && [ -n "$upload_line" ] && [ "$step_line" -lt "$upload_line" ]; } || bad "the fixed-name AppImage is made after the Linux job's upload"
awk '/name: linux-appimage/ { on = 1; next } on && /^  [a-z-]+:$/ { exit } on' "$rel" | grep -qx ' *dist/\*\.AppImage' || bad "the Linux upload does not take every AppImage (the fixed name would be left behind)"
# the smoke scripts take one AppImage: the second name is made after them
copy_line=$(grep -n 'The AppImage under its fixed name' "$rel" | head -1 | cut -d: -f1)
smoke_line=$(grep -n 'appimage_smoke\.sh dist/\*\.AppImage' "$rel" | tail -1 | cut -d: -f1)
{ [ -n "$copy_line" ] && [ -n "$smoke_line" ] && [ "$smoke_line" -lt "$copy_line" ]; } || bad "the fixed-name copy is made before the AppImage smoke run, which takes one file"
grep -q '^MAINTAINER="Bytes & Rust <hi@bytesnrust.com>"$' tools/package_deb.sh 2>/dev/null || bad "the .deb's maintainer is not the project's address"
grep -q '^Recommends: zenity, curl$' tools/package_deb.sh 2>/dev/null || bad "the .deb does not recommend zenity and curl (the file chooser and the update notice)"
readme=$(sed -n '/^cat > "\$README" <<EOF/,/^EOF/p' tools/package_appimage.sh)
deb_line=$(printf '%s\n' "$readme" | grep -n 'apt install \./\$DEB_NAME' | head -1 | cut -d: -f1)
app_line=$(printf '%s\n' "$readme" | grep -n 'Put \$APPIMAGE_NAME' | head -1 | cut -d: -f1)
[ -n "$deb_line" ] && [ -n "$app_line" ] && [ "$deb_line" -lt "$app_line" ] || bad "README-linux does not tell the .deb way first and the AppImage second"
printf '%s\n' "$readme" | grep -q 'apt remove spirited-drive' || bad "README-linux does not say how to remove the .deb"
grep -q 'Spirited-Drive-\$VERSION-linux-\$ARCH_NAME.AppImage' tools/package_appimage.sh || bad "the AppImage is not named Spirited-Drive-<version>-linux-<architecture>.AppImage"
[ "$(grep -c 'tnfs_version' "$rel")" -ge 2 ] && grep -q 'GITHUB_REF_NAME#v' "$rel" || bad "the release workflow does not check each build's version against the tag"
grep -q 'Spirited-Drive-\$VERSION-windows-x64.zip' "$pack" || bad "the Windows zip is not named Spirited-Drive-<version>-windows-x64.zip"
grep -q 'windows-zip' "$rel" || bad "the release workflow does not carry the Windows zip"
grep -v '^ *#' "$rel" | grep -qi 'prerelease\|pre-release' && bad "the release workflow marks a release pre-release: the notice would skip it"
rc=game/sys/spirited.rc.in
grep -q 'cp "\$EXE" "\$DIR/Spirited Drive.exe"' "$pack" || bad "the packer does not ship the program as Spirited Drive.exe"
grep -q 'tnfs\.exe' "$rel" && bad "the release workflow still looks for tnfs.exe in the zip"
sed -n '/^cat > "\$DIR\/README.txt"/,/^EOF/p' "$pack" | grep -q 'tnfs\.exe' && bad "the zip's README sends the player to tnfs.exe"
grep -q 'rsrc' "$pack" || bad "the packer does not check the exe carries the icon resource"
grep -q 'activeCodePage' "$pack" || bad "the packer does not check the exe carries the UTF-8 manifest"
grep -q 'Windows GUI' "$pack" || bad "the packer does not check the exe is a GUI program"
grep -q 'WIN32_EXECUTABLE' CMakeLists.txt || bad "CMake does not make the release a GUI program: Explorer would open a console window beside the game"
grep -q 'enable_language(RC)' CMakeLists.txt || bad "CMake does not enable RC: the .rc (icon, name) is not compiled and the exe keeps the default icon"
grep -q '^1 ICON' "$rc" && grep -q 'VALUE "FileDescription", "Spirited Drive"' "$rc" || bad "$rc has no icon or no Spirited Drive name"
# Spirited Drive Manager (the second program) is in the downloads: the release builds it on the three systems and sets WITH_MANAGER, so the packers and smoke tests take it
grep -q '^  WITH_MANAGER: "1"' "$rel" || bad "the release does not package the Manager"
[ "$(grep -c -- '-DTNFS_LAUNCHER=ON' "$rel")" = 3 ] || bad "the release does not configure the Manager on the three systems"
[ "$(grep -c -- '--target tnfs-launcher' "$rel")" = 3 ] || bad "the release does not build the Manager on the three systems"
grep -q 'check_dmg_contents.sh dist/\*.dmg 0 1$' "$rel" || bad "the release does not require the Manager in the DMG"
grep -q 'Spirited Drive Manager.*in the downloads\|in the downloads.*Spirited Drive Manager' NOTICE.md && ! grep -q 'neither of them in the downloads' NOTICE.md || bad "NOTICE.md does not say the downloads hold the Manager (and so Dear ImGui)"
! grep -q 'Spirited Drive Manager (not in the downloads)' NOTICE.md || bad "NOTICE.md still says a part of the Manager is not in the downloads"
grep -q 'codesign --verify --deep --strict "\$app"' "$rel" || bad "the release does not verify the apps' signatures to the last file"
grep -q 'tools/check_dmg_manager.sh dist/\*.dmg$' "$rel" || bad "the release does not start the Manager inside the game's app from the DMG"
grep -q '^option(TNFS_LAUNCHER .* ${TNFS_EDITOR})' CMakeLists.txt || bad "a build without the editor builds the Manager unasked"
bt=.github/workflows/build-test.yml
grep -q '^  WITH_MANAGER: "1"' "$bt" || bad "Build Test does not package the Manager"
[ "$(grep -c -- '-DTNFS_LAUNCHER=ON' "$bt")" = 3 ] || fail_bt=1
[ -z "${fail_bt:-}" ] || bad "Build Test does not configure the Manager on the three systems"
for s in tools/package_macos.sh tools/package_windows.sh tools/package_appimage.sh tools/package_deb.sh tools/installer_smoke.sh tools/appimage_smoke.sh tools/deb_smoke.sh; do
    grep -q '"${WITH_MANAGER:-0}" = 1' "$s" || bad "$s does not leave the Manager out unless WITH_MANAGER=1"
done
grep -q 'cp "\$MANAGER" "\$DIR/Spirited Drive Manager.exe"' "$pack" || bad "the Windows packer does not ship Spirited Drive Manager.exe"
mrc=launcher/manager.rc.in
grep -q '^1 ICON' "$mrc" 2>/dev/null && grep -q 'VALUE "FileDescription", "Spirited Drive Manager"' "$mrc" && grep -q '^1 24 ' "$mrc" || bad "$mrc has no icon, name or UTF-8 manifest"
grep -q 'manager\.rc' CMakeLists.txt || bad "CMake does not give the Manager its icon and name on Windows"
grep -q 'Spirited Drive Manager\.exe' tools/installer_smoke.sh || bad "the installer test does not look for the Manager"
# the release runs the installer test and no other start of the Windows Manager
grep -q '"$APP/Spirited Drive Manager\.exe" .*--frames' tools/installer_smoke.sh || bad "the installer test does not start the Manager it installed"
grep -q 'spirited-drive-manager\.desktop' tools/package_deb.sh tools/deb_smoke.sh || bad "the .deb has no menu entry for the Manager"
# clean images (Ubuntu's) install nothing under /usr/share/doc but copyright files: what the package ships there is looked for in the .deb, not on the system
grep -q 'for lic in MIT-imgui ' tools/deb_smoke.sh && grep -q 'dpkg-deb -c /tmp/new\.deb | grep -q .*LICENSES/\$lic\.txt' tools/deb_smoke.sh && ! grep -q 'test -s /usr/share/doc/spirited-drive/LICENSES' tools/deb_smoke.sh || bad "the .deb smoke test looks for the ImGui licence where a clean Ubuntu installs no doc files"
# the Manager's fonts are built into it, and the OFL asks that its text travel with them: the .deb, which copies licences one by one, names each
for lic in LICENSES/OFL-*.txt; do
    grep -q "${lic##*/}\|\b$(basename "$lic" .txt)\b" tools/package_deb.sh && grep -q "$(basename "$lic" .txt)" tools/deb_smoke.sh || bad "the .deb does not ship or check ${lic##*/}"
done
grep -q 'tnfs-launcher' tools/appimage_smoke.sh || bad "the AppImage test does not run the Manager"
# the AppImage has one entry point: its AppRun starts the game; the one written with the Manager also starts it when the first argument asks for it (the desktop file's action)
run=$(mktemp -d)
mkdir -p "$run/usr/bin"
for p in tnfs tnfs-launcher; do printf '#!/bin/sh\necho "%s:$*"\n' "$p" > "$run/usr/bin/$p"; chmod +x "$run/usr/bin/$p"; done
apprun() {   # N: the N-th AppRun the packer writes, run with the rest of the arguments
    n=$1
    shift
    { echo '#!/bin/sh'; awk -v n="$n" '/AppRun" <<.EOF.$/ { k++; on = 1; next } on && /^EOF$/ { on = 0 } on && k == n' tools/package_appimage.sh; } > "$run/AppRun"
    chmod +x "$run/AppRun"
    "$run/AppRun" "$@" 2>&1
}
[ "$(apprun 1 --data d)" = "tnfs:--data d" ] || bad "the AppImage does not start the game"
[ "$(apprun 1 --manager)" = "tnfs:--manager" ] || bad "the release's AppImage knows of the Manager"
[ "$(apprun 2 --data d)" = "tnfs:--data d" ] || bad "the Build Test AppImage does not start the game"
[ "$(apprun 2 --manager --user u)" = "tnfs-launcher:--user u" ] || bad "the Build Test AppImage's --manager does not start the Manager"
grep -q '^Actions=Manager;' tools/package_appimage.sh && grep -q '^Exec=tnfs --manager' tools/package_appimage.sh || bad "the AppImage's desktop file has no Manager action"
iss=packaging/windows/spirited-drive.iss
if [ -f "$iss" ]; then   # the installer commit's files (pure text): the folder is always asked, the old exe name goes, a doubled Spirited Drive folder is collapsed
    grep -q '^AppPublisher=Bytes & Rust.\{0,1\}$' "$iss" || bad "the installer does not name the publisher Bytes & Rust"
    grep -q '^DisableDirPage=no' "$iss" || bad "the installer does not always ask for the folder (DisableDirPage=no)"
    grep -q 'Name: "{app}\\tnfs.exe"' "$iss" || bad "the installer does not remove the old tnfs.exe"
    grep -B1 '^Name: "{autoprograms}\\Spirited Drive Manager"' "$iss" | grep -q '^#ifexist' || bad "the installer makes a Manager entry without looking for the program"
    grep -q '^Name: "{autoprograms}\\Spirited Drive Manager"; Filename: "{app}\\Spirited Drive Manager.exe"' "$iss" || bad "the installer makes no Start menu entry for the Manager"
    grep -q 'function IsUpdate' "$iss" && grep -q 'PrevAppDir' "$iss" || bad "the installer does not tell an update (an earlier install with its program) from a fresh install"
    grep -q 'DirBrowseButton.Visible := False' "$iss" || bad "the update page still lets the player browse for another folder"
    # [Run], the Finish page's box: the Manager when the folder has it, the game when not; never in a silent install
    run=$(sed -n '/^\[Run\]/,/^\[Code\]/p' "$iss" | tr -d '\r')
    printf '%s\n' "$run" | grep -A1 '^#ifexist .*Spirited Drive Manager\.exe' | grep -q '^Filename: "{app}\\Spirited Drive Manager\.exe";.*postinstall skipifsilent' || bad "finishing the installer does not open the Manager"
    printf '%s\n' "$run" | grep -A1 '^#else' | grep -q '^Filename: "{app}\\Spirited Drive\.exe";.*postinstall skipifsilent' || bad "without the Manager, finishing the installer does not start the game"
    grep -q 'location\.cfg' "$iss" || bad "the uninstaller does not read where the player moved the data folder (location.cfg)"
    grep -q 'function CollapsedDir' "$iss" || bad "the installer does not collapse a doubled Spirited Drive folder (Browse appends the name)"
    grep -qi 'APPDATA\|userappdata' "$iss" && grep -v '^ *[;{]' "$iss" | grep -i 'Type: .*\(userappdata\|appdata\)' | grep -q . && bad "the installer deletes something in the player's folder"
fi
[ $fail -eq 0 ] && echo "release_assets: ok"
exit $fail

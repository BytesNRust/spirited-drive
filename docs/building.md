# Building, running and testing

Spirited Drive is a C99 + SDL3 program for macOS, Linux and Windows; the program is called `tnfs`. The game data is not part of this repository: extract it from your own CD into
`original/` (gitignored). The tables the original keeps in `NFS_WIN.EXE` are not in the repository either: the game reads them from that exe at
start-up (`game/exe/`), and says so and stops if the file is missing or is not the PC Special Edition's.

## Environments (Nix flake)

| Shell | Command | Contents |
|-------|---------|----------|
| native build | `nix develop` | cmake, ninja, SDL3, lldb |

nixpkgs is pinned to `nixpkgs-26.05-darwin`, the last release that builds for Intel Macs.

## Build

```sh
nix develop -c sh -c 'cmake -S . -B build/native -G Ninja && cmake --build build/native'
```

ccache: when `ccache` is on the `PATH`, CMake uses it as the compiler launcher (`-DTNFS_CCACHE=OFF` turns that off, `-DCMAKE_C_COMPILER_LAUNCHER=...` keeps your own). It pays when a build dir is cold (a new worktree, a recreated dir): on one Mac a fresh release dir took 797 s with a cold cache and 350 s with a hot one. An ASan dir (Debug, `-g`) only hits across dirs with `ccache --set-config hash_dir=false` (without it 792 s twice; with it 852 s then 423 s); the price is that the debug info's working directory is not the dir you built in. A dir you already built is rebuilt by `ninja` alone in minutes; ccache does not help that.

`-DTNFS_RELEASE=ON` builds for distribution: no fallbacks to the source tree's data.
Only such a build carries a bare version number (from its tag) and may ask `api.bytesnrust.com` for updates or send the anonymous counters; any other build is `-dev` and sends nothing. `TNFS_NO_SEND=1` keeps a release build silent too (the tests and CI set it).

## Run

```sh
./build/native/tnfs [--data original] [--german]      # boot: EA logo, title, Game Mode menu
./build/native/tnfs --view original/FRONTEND/ART/TITLE.QFS   # browse FSH/QFS bitmaps
```

Track viewer (development): `./build/native/tnfs --track TR1` flies along a track (Up/Down move, Left/Right turn; names as in `SIMDATA/MISC`:
TR1..TR7, AL1..AL3, CL1..CL3, CY1..CY3). `--node N --screenshot out.ppm` renders one frame headless. It draws with the ported renderer; Space
switches to an earlier stand-in that also draws the scenery (`TNFS_STAND_IN=1` picks it for `--screenshot`).

Drive (development): `./build/native/tnfs --drive TR1 [--car N] [--racers 1..8]` races car N (0..7: TSupra, LDiabl, P911, CZR1, F512TR, DVIPER,
ANSX, MRX7) against the other models as computer racers (`--racers 1` drives alone). Arrows steer, accelerate and brake; A / Z change gear (the
cars are automatic: A once from N to D). The results print when the race ends, with `TNFS_VERBOSE=1`. `--node TICKS --screenshot out.ppm` runs
that many steps at full throttle headless and renders one frame.

`--user DIR` puts the player's files in `DIR` and `--mods DIR` says where the mods are ([playing.md](playing.md#files)); a test run should use
scratch folders for both, never a player's own.

The game prints nothing to the console but fatal errors; `TNFS_VERBOSE=1` (or `--verbose`) turns on the rest (the race results, a shape or file
that could not be read). The other development variables are in [settings.md](settings.md).

Headless runs: `TNFS_CAPTURE_DIR` writes every n-th presented frame as PPM and `TNFS_INPUT_SCRIPT` replays input (`ms:KEY` held until the game
reads it, `ms:MOUSE:x:y`). The pointer's x and y are the frame's: 640x480 headless (the dummy display is 4:3), but a real window
follows the monitor's shape in Restomod (Auto: 768x480 on a 16:10 display and 854x480 on a 16:9 one, the 4:3 menus centred 64 or 107 to the right), so a window
run's clicks need the frame it got (the `--verbose` log's "presentation rect ... for WxH"). Example: boot, move down twice, then choose
Exit with the mouse:

```sh
SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software TNFS_CAPTURE_DIR=/tmp/frames \
  TNFS_CAPTURE_EVERY=1 TNFS_INPUT_SCRIPT="16000:DOWN,17000:DOWN,22000:MOUSE:320:400,23000:ENTER" \
  ./build/native/tnfs
```

## Tests

```sh
ctest --test-dir build/native --output-on-failure      # add -j N to run N at once
```

The unit tests need nothing but the build. The tests that read the CD's data (the assets, the races run headless) need `original/` in the source
tree and skip themselves without it, so a checkout with no game data runs fewer tests: compare `ctest -N`'s count before trusting a pass. Some
tests read the docs themselves (`docs/settings.md`'s tables are checked against the code).

Every test carries two labels, a layer and a product, so a run can pick a set: `ctest --test-dir build/native -L unit -j N` runs the unit tests only
(a few minutes: the `test_*`/`fuzz_*` binaries and the static checks), `-L integration` the short scripts that start the game, the editor or a tool,
`-L e2e` the long walks of menus, races and editor flows (20 s or more each). The product is `core`, `game`, `editor` or `both` (a test that links
or starts the two); repeat `-L` to combine (`-L unit -L editor`). The labels are set at the end of `CMakeLists.txt` from what each test is: a binary
is unit, a script integration, and the slow scripts are named in `TNFS_E2E_TESTS` there (add a new long script to that list). `cmake` prints
`ctest labels: no layer for: …` if a test has none.
A third label, `slow`, marks the tests that take 50 s or more in `tests/ci/costs-release.txt`, except the ones labelled `signal`, which no blocking run has anyway (read when `cmake` configures, and a configure dependency, so a refreshed costs file moves the label): `ctest -LE slow` leaves them out and `ctest -L slow` runs only them. `cmake` prints how many it labelled.

A fourth label, `signal`, marks the tests that start several games that talk to each other (`tools/link_loopback.sh`) or wait on the wall clock of a loaded machine: `tests/ci/signal.txt`, read by `CMakeLists.txt`. A red one is a signal, not proof of a bug, so no blocking CI run has them (`ctest -LE signal`); the Nightly's jobs `signal` (Linux, every night) and `signal-macos` (Apple Silicon every night, Intel on Sundays, once a day: `tools/signal_macs.sh`, `tools/intel_ran_today.sh`) run them alone. A test that takes the lock `link_loopback` must be in that list (or among the script's own checks, `TNFS_LOOPBACK_SCRIPT_TESTS`), or `cmake` stops. A few of the signal tests that pass 98 % or more of their Linux runs (`tools/test_pass_rate.sh`) also carry the label `net_smoke` (`TNFS_NET_SMOKE_TESTS`, at most 3): a merge queue group that touches the network runs those in release, each tried twice at most (the Gate's job `net-smoke`).

A sanitizer build is a separate build directory configured with the flags in `CMAKE_C_FLAGS`, for example
`cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"`; the tests that
run the real game get a longer timeout there.

## CI

One workflow for each moment, and one check that `main` requires: the job `result`. The workflows are in `.github/workflows/`; the names in the Actions bar are PR, Queue, Build cache, Build cache macOS, Nightly, Validate and Release, with the reusable ones (Gate, Nightly Checks, Windows pictures) behind them.

What runs where, by event (the table below has each workflow's detail):

- **A pull request, and a push to a branch:** PR. A push to a branch builds and tests on Linux. A pull request also gets Windows (build, every test, the exe's smoke, and a compile of Studio), `mac · build` (macOS Release with Studio: compiler warnings and no tests, not required), `owner ok` (the label `needs-owner` holds it) and `result`, the check `main` requires. A pull request that changes only docs skips the builds and runs the tests that read docs (`ctest -L docs`).
- **The merge queue's group:** Queue. Linux only: the sanitizer shards with the CD's data, the menu pictures, `owner ok` (it only reports there: the label was checked on the pull request) and `result`. A group that touches the network also runs the net smoke (the tests labelled `net_smoke`, in release). A group that changes only docs runs the docs tests alone. No macOS or Windows job: Linux is the reference platform before a merge (GitHub Free runs 5 macOS jobs at a time).
- **A push to `main`:** Build cache (Linux and Windows builds, the Linux sanitizer builds too, and their ccache) and Build cache macOS (the macOS builds, and the sanitizer builds, and their ccache), each in its own run so that a Mac waiting for a runner holds no Linux or Windows job; no test, no data, no secret.
- **Every night on `main`:** Nightly (06:23 UTC): the full Gate (every test with the CD's data on Linux and both Macs, the leaks, the menu pictures, the packages), Nightly Checks and Validate (the Windows tests and the Macs' tests, the long `net_*` scripts too). One result; a red night opens an issue. It runs nothing when the commit already has a green night or a green full Gate. A scheduled night also runs nothing when the Nightly already ran that day (UTC): GitHub can deliver the schedule hours late, after a night started by hand.
- **A pushed tag:** Release.
- **By hand:** PR, the Gate (`full`, `macos`, `leaks`), Nightly Checks, Validate (a commit's macOS and Windows tests with the CD's data; the way to test macOS after a merge), Build Test and Check app update infra.

A test that fails now and then is listed in `tests/ci/flaky.txt` and fixed or quarantined within a week (`docs/development.md`, "A flaky test"); the label `slow` (see Tests) marks the ones of 50 s or more.

The CI's own rules are tests too: `ctest -R gate_nightly` runs twelve scripts, one a topic (`tests/gate_nightly_<topic>.sh`, the made-up `gh` and the workflows' names in `tests/gate_nightly_lib.sh` and `tests/ci/workflows.txt`). They read the workflows, so a change to a workflow, a job name or a trigger changes a test in the same pull request.

| Workflow | When | What |
|----------|------|------|
| `pr.yml` (PR) | every pull request, every push to a branch (not `main`, `gate-candidate` or the queue's branches; not when only `*.md`, `docs/` or `notes/` change), by hand, and called by `candidate.yml` (with `linux_only`: the Linux job alone) | a push to a branch: Linux in Release with Studio (the flake's toolchain, every test). A pull request: `changes` (is it docs only?), Linux and Windows (MSYS2 UCRT64 gcc: every test, the exe's smoke, and a compile of Studio), `mac · build` (macOS Apple Silicon in Release with Studio: the build and its warnings, no tests, not required), `docs · tests` (a docs-only pull request: configure and `ctest -L docs`, no build), `owner ok` and `result`. By hand it also runs macOS (`macos · build + tests`: every test). A compiler warning fails any; the tests that need the CD's data skip themselves (a pull request never sees the data). `result` is green only when every job that had to run on the event ran green: a skip counts only where the workflow means it (Linux and Windows on a docs-only pull request, Windows on a push to a branch; `tools/pr_result.sh`) |
| `queue.yml` (Queue) | the merge queue | the queue's group on Linux only: the Gate (`gate.yml`) with the sanitizers in 8 shards and the menu pictures (and the net smoke when the group touches the network), `owner ok` and `result`, the check `main` requires, with the same name as PR's. The CD's two secrets are passed to the Gate by name |
| `main.yml` (Build cache) | every push to `main` (one run at a time: the run in progress is not cancelled, and only the newest of the pushes that wait is run), and by hand | builds Linux (Release, and AddressSanitizer + UndefinedBehaviorSanitizer) and Windows (Release) and saves their ccache under the commit, so the next build starts warm. It runs no test and needs no data or secret: what reaches `main` was tested before, and the night tests the rest |
| `main-macos.yml` (Build cache macOS) | every push to `main` (its own group: one run at a time, the run in progress is not cancelled, only the newest of the pushes that wait is run), and by hand | builds macOS (Release, and the sanitizers) and saves their ccache under the commit. It is apart from Build cache because a Mac can wait an hour for a runner (75 min on 2026-12-05) and the Linux and Windows jobs of the next push must not wait behind it. While a release (`release.yml`) is queued or in progress (started in the last 2 hours; one waiting for its approval does not count) the builds are skipped, so the signed macOS build gets the Macs. It runs no test and needs no data or secret |
| `candidate.yml` (Candidate) | every 4 hours on `main`'s head (xx:17 UTC), and by hand (group `candidate`: one run at a time, the run in progress is not cancelled) | a `plan` job (`tools/candidate_plan.sh`) cancels a scheduled run that has nothing to do: `main` has not moved since its last Candidate, or a release, the Nightly or a Gate holds the Macs (a cancelled run is neither green nor red); otherwise it calls PR (`pr.yml` with `linux_only`: Linux in Release with Studio, every test) and Validate (`validate.yml`, `slow` off: the Windows tests, and the Macs' with the CD's data) on the commit, both with `studio_warn`: the tests labelled `studio` (what only Studio has, which the downloads never contain) run apart and a red one only warns (`tools/ctest_studio.sh`); while a release is queued or in progress Validate waits for it (`tools/release_wait.sh`: the Macs are the signed build's; a wait that runs out turns the run red, never green). A green run counts for a release as both a PR run by hand and a Validate (`tools/gate_release_green.sh`), so the commit a release tags needs nothing run by hand: `tools/last_green.sh` names the newest commit of `main` that is green for a release |
| `nightly.yml` (Nightly) | every night at 06:23 UTC on `main`, and by hand | calls the full Gate (`full`, `leaks`, `macos`), Nightly Checks and Validate (`slow`) in one run, with one `result`, and its own jobs `signal` and `signal-macos` (the tests labelled `signal` on Linux and Apple Silicon every night and on the Intel Mac on Sundays (a night by hand with `intel`; the scheduled Sunday night leaves Intel out when a night by hand of the same day, UTC, ran it: `tools/intel_ran_today.sh`), `continue-on-error` and out of `result`: a red one holds nothing and opens or adds to its own issue from `signal-issue`, which names the red machines), and its job `flaky` (a test that passed on its second try opens or updates «flaky: <test>», `tools/flaky_issue.sh`); a `plan` job skips a scheduled night when the Nightly already has a run that day, UTC (`tools/nightly_ran_today.sh`), or when the commit already has a green Nightly or a green full Gate (`tools/gate_full_green.sh`; a Nightly counts only when its full Gate's job `gate` passed, so a night the plan skipped is not a test of its commit); on a red scheduled night the job `issue` opens the night's issue (`tools/red_issue.sh`; `issues: write` is granted to that job, `signal-issue` and `flaky` only). The CD's secrets are passed by name to the three calls that need the data |
| `gate.yml` (Gate) | called by `queue.yml` and by `nightly.yml`, a push to `gate-candidate`, and by hand | ctest with the CD's data in Release and with AddressSanitizer + UndefinedBehaviorSanitizer on Linux, split in shards by cost (`tools/ci_shards.py`, `tests/ci/costs-*.txt`), the menu pictures on Linux and on an Intel Mac, and with `macos` the Apple Silicon shards. A queue's group runs the sanitizers only, without the `slow` tests unless the group touches the network (`tools/gate_plan.sh`); the full Gate (the night's) runs everything but the `signal` tests, which no run of it has. Its job `gate` is the join of the file; no other workflow has a job named `gate`. The data comes from the environment `cd-data`, whose secrets only `main`, the merge queue and `gate-candidate` get, and a caller must pass them by name: a pull request's own runs never see them, but once a maintainer queues it, its code and its tests run with them |
| `nightly-checks.yml` (Nightly Checks) | called by `nightly.yml`, and by hand | what the checks of a push leave out, every job read-only: macOS Apple Silicon and Intel in Release (with Studio), Apple Silicon also with AddressSanitizer + UndefinedBehaviorSanitizer; Linux (Ubuntu, the flake's toolchain) in Release and with the sanitizers; the game-only release configuration of the downloads on macOS and on Windows (every test, and the Windows zip runs by itself); the link game; and the update notice's local part (fake servers: silence, no hang, proxy) on macOS, Windows and Linux |
| `validate.yml` (Validate) | by hand (on `main` or on a release tag: the CD data environment takes both), and called by `nightly.yml` and `candidate.yml` | the Windows and macOS half of a release's checks on one commit: the tests with the CD's data on Apple Silicon (release, 2 shards), the Windows build with its tests and smoke, and the Windows tests with the CD's data. A `plan` job makes it a no-op when the commit already has a green Validate (for `slow`: a green slow one) or a green full Gate; no job runs the `signal` tests (`slow` names the run only); `result` is green when every job is. It tests the head of the ref it is dispatched on: to validate a commit that is not main's head, dispatch on its tag (`gh workflow run validate.yml --ref vX.Y.Z`) |
| `flaky.yml` (Flaky) | the end of a Queue run, of a Validate run by hand or of a Candidate run (`workflow_run`, whatever the run ended in) | opens or updates the issue «flaky: <test>» of each test that passed on its second try in that run (`tools/flaky_issue.sh`) and the issue «Studio red» when its Studio tests only warned (`tools/studio_red_issue.sh`) (main's copies; it reads the run's warnings, no CD data). A workflow of its own so that no job with the CD's data needs `issues: write`; the Nightly has its own job `flaky`, and a pull request's run only warns |
| `windows-pictures.yml` (Windows pictures) | called only (no trigger of its own) | the menu pictures on Windows (golden frames, render bands, every menu target walked with the previous main's build and with this one: `tools/gate_pictures.sh`), with the CD's data and no artifact |
| `check-app-update-infra.yml` (Check app update infra) | once a week, by hand, and on `ci/update-**` branches | the update notice end to end on macOS, Windows and Linux against the live API (counts a start in its totals, so never on every push); the local part is in Nightly Checks |
| `build-test.yml` (Build Test) | by hand (Actions > Build Test > Run workflow) | the universal macOS app and its DMG, the Windows zip and installer, and the Linux AppImage (`tools/package_appimage.sh`: built on Ubuntu 22.04, so glibc 2.35 or newer, with SDL3 linked in; `tools/appimage_smoke.sh` runs it by itself on clean Ubuntu 22.04 and 24.04; `tools/appimage_desktop_smoke.sh` opens it in a real X11 and Wayland window and uploads pictures of the screen, and with your own CD data as a third argument it reaches the boot and title screens) from the branch you pick, as downloadable artifacts; nothing is released |
| `release.yml` (Release) | a pushed tag `vX.Y.Z` or `vX.Y.Z-beta.N` | the universal macOS app (DMG, signed with the Developer ID and notarized: `tools/macos_signing_keychain.sh`, `tools/notarize_macos.sh`, secrets in the environment `release`, which only `v*` tags may use), the Windows game (zip and installer) and the Linux game (AppImage and .deb, built on Ubuntu 22.04; an unreachable package mirror leaves the .deb's install check out, with a warning), each built by its own job and the files checked (no tests: the commit needs a green Gate (the Queue's run that put it on main, a candidate's, or a full one), the release configuration's tests on Linux (a green PR run by hand on the commit, a green Candidate run, or the night's full Gate) and green macOS and Windows tests (a green Validate run on that commit, a green Candidate run, or the Macs of a candidate's or a full Gate, which is the night's), `tools/gate_release_green.sh`; a red night is only a warning); when all pass, ONE draft GitHub Release with the downloads, their checksum lists and `RELEASE_NOTES.md`, that a maintainer publishes by hand |

The required check is `result` and nothing else: PR's for a pull request and Queue's for the merge queue's group. A pull request that carries the label `needs-owner` stays red until we take it off.

Caches and cancelling: PR cancels a run that a newer push to the same ref supersedes. Build cache, Build cache macOS, the Nightly, Build Test and the release workflows are never cancelled by a newer run. Caches: ccache (Linux, macOS and Windows) is saved on `main` by Build cache and Build cache macOS, and by Nightly Checks and Build Test, and the sanitizers' ccache also by the night's Gate (its first sanitizer shard); every other run only restores it. The MSYS2 packages (setup-msys2's cache), and in Build Test SDL's universal build (keyed by `SDL_COMMIT`) and the Windows ccache. The release saves nothing and its build jobs restore nothing: one job that builds nothing (`downloads`) restores the pinned downloads Build Test saved on `main` (appimagetool, its runtime, SDL's sources) and hands them on as the run's artifact; `tools/fetch_pinned.sh` checks each against its pin before use.

## Layout

- `game/`: recovered game code; each function names its `NFS_WIN.EXE` address
  - `sys/`: EA system layer (timer, video and palette fades, input, resources)
  - `frontend/`: boot screens and the front-end state machine
- `core/formats/`: QFS (RefPack, Huffman, BTree) and FSH, verified against the original
- `game/platform/platform.h`: the only OS interface game code may use
- `game/platform/sdl3/`: SDL3 backend
- `tests/`: the unit tests and the headless game tests `ctest` runs
- `tools/`: development scripts (frame and menu comparisons, mask tools)
- `docs/`: this and the other documents

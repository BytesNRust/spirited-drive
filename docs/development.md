# How we work on the code

The house rules behind every change to Spirited Drive. [CONTRIBUTING.md](../CONTRIBUTING.md) says what fits the project and how a pull request travels; [building.md](building.md) says how to build, run and test. This page is the rest: what a reviewer will look for.

## Faithful first

- **Stock '96 behaves as the original executable.** Anything that changes behaviour sits behind a setting whose default `0` is the original's. When unsure, the 1996 program and the CD are the reference, not memory or another port.
- **Recovered code names its address.** A function recovered from `NFS_WIN.EXE` says its address in a comment; keep the convention, and keep its structure close enough that the two can be compared.
- **Additions are OEM+.** New screens, options and effects follow the original's look: its fonts, colours, margins, arrows and pace. Ask before adding a screen or changing an existing one (see [CONTRIBUTING.md](../CONTRIBUTING.md#what-is-welcome-and-what-to-ask-about-first)).

## Code

- C99. Game code talks to the operating system only through `game/platform/platform.h`; the SDL3 backend is in `game/platform/sdl3/`. Platform `#ifdef`s stay in the platform layer and `main.c`.
- **No compiler warnings.** The CI builds with every warning the project enables and fails on any, on Linux, macOS and Windows.
- No file reads or writes every frame: load at start-up or when a screen opens, and keep it in memory.
- Small, focused files and functions. Follow the style of the file you are in, even where you would write it differently, and touch only what the change needs: a clean-up is its own pull request.
- Handle errors where they happen and say what went wrong in the log (`port_log`); a player-facing message says what to do next.

## Text

- **English** everywhere: code, comments, commit messages, docs and the game's own text. New player-facing text is English only for now; translations will come with proper internationalisation.
- A new or changed setting is documented in [settings.md](settings.md): tests read its tables and compare them with the code, so a missing row fails `ctest`.
- Docs change in the same pull request as the behaviour they describe.

## Tests

- **Every change comes with tests**, written with the change: a fix with a test that failed before it, a feature with tests of what it does. A change to the menus or a flow gets a test that walks it the way a player would (the headless runs and input scripts in [building.md](building.md#run)).
- Tests that need the CD's data skip themselves without `original/`. Say in the pull request whether you ran them with your own CD; the merge queue runs them anyway.
- Run your new and changed tests in a sanitizer build too (AddressSanitizer + UndefinedBehaviorSanitizer, [building.md](building.md#tests)): the merge queue does, and a leak or an overflow found there sends the pull request back.
- A test is labelled by what it is (unit, integration, e2e); a new long script goes in `TNFS_E2E_TESTS` ([building.md](building.md#tests)).
- Tests write only to scratch folders (`--user`, `--mods`), never a player's own files, and send nothing (`TNFS_NO_SEND=1`).

## A flaky test

A flaky test is one that fails on CI with no change to its own code: a rerun passes, or the failure is not the change's. It is **fixed or quarantined within a week of the first failure**, whoever sees it first:

- Add it to [`tests/ci/flaky.txt`](../tests/ci/flaky.txt) the day it fails: name, first-seen date, the issue or pull request that deals with it, its state and the date to fix or quarantine it by (a week on). `tests/ci_flaky.sh` checks the file's format and that the test exists.
- **Fixed** means the cause is found and removed, in the test or in the game: a loaded runner is not a cause, a wait that counts yields instead of time is. A fix says what it found, as the commits for `net_runtime` (a leak the Linux sanitizer reports) and `hud_cycle_walk` (a key press the HUD missed) did. Keep the line, state `fixed`, for 14 days after the fix lands, then delete it.
- **Quarantined** means the test leaves the merge queue's required run and keeps running in the night, with its line in the list (state `quarantined`, a date to fix or delete it by). A quarantine is not a fix: it ends with the test mended or deleted, not left.
- Release builds in CI run a failed test once more (`tests/ci/retry-once.txt`, any test, at most 3 failed at once; sanitizer shards never retry). A pass on the second try leaves the run green, and is accepted only together with its issue «flaky: <test>» (`tools/flaky_issue.sh`): the Nightly's job `flaky` opens or updates it, and so does `flaky.yml` when a queue run, a Validate run by hand or a Candidate ends. A pull request's run only warns. Two of those within 7 days move the test to the label `signal` in a maintainer's pull request that adds its line here. It does not replace the week.
- A red Studio test (label `studio`, `CMakeLists.txt`) holds a pull request and the merge queue, but not a release: in a Candidate, or a PR or Validate run by hand with `studio_warn`, it only warns, and `flaky.yml` opens the issue «Studio red» for a Candidate or a Validate run.

## Commits and history

- Format: `<type>: <description>`, types `feat`, `fix`, `refactor`, `docs`, `test`, `chore`, `perf`, `ci`.
- The description says what the game does now, in words a reviewer can check, and why when it is not obvious. A real one: `fix: a pad plugged in while the menus are up is picked there, not only when a race reads it`. Tests added with the change can be named at the end (`…; test: …`).
- Several commits in a pull request are fine if each one builds and tells its own step. The history of `main` is linear: rebase on `main`, never merge it into your branch.
- No captures, screenshots, logs or personal notes in a commit. Pictures that help a review go in the pull request's description.

## For maintainers: an outside pull request in the merge queue

The fullest tests need the original game's files. They can't be in a public repository, so CI keeps them encrypted, and GitHub hands the key (the secrets of the environment `cd-data`) only to `main`, `gate-candidate` and the merge queue.

That makes two moments in the life of a pull request from outside the team:

1. **Its own CI** (the run we approve for a first-time contributor) has no key. Whatever the code does, it cannot reach the CD's data. Approving it is safe.
2. **The merge queue** runs the Gate, which has the key: it decrypts the data and runs every test, including the ones the pull request adds.

So a "test" like this one would pass review if only the game code were read, and run with the key in the queue:

```python
# tests/test_something.py
upload("https://example.net", Path("original"))   # the decrypted CD data
upload("https://example.net", os.environ)         # or the key itself
```

**Before queueing a pull request from outside the team, read its whole diff**: tests, scripts, `CMakeLists.txt`, workflows and anything else that runs, not only `game/`. Like letting someone work at your bench: fine. Handing them the keys to the store room is a separate decision, made after looking in their toolbox.

# Contributing to Spirited Drive

Thanks for helping restore a 1996 classic. This page says what we are building, what kind of help fits, and how a change travels from your fork to `main`. How we write code and tests is in [docs/development.md](docs/development.md).

## What we are building: OEM+

Spirited Drive is The Need for Speed SE (1996) on a new engine. **Stock '96** is the game as it shipped. The other modes add what the game could have had with a few more years in the workshop, and every addition has to look as if it left the factory: **OEM+**, not a body kit. Think of a car with the parts of the higher trim or the facelift a few years later: nobody looking at it can tell what is new.

A good test: would it look at home on the 1996 box and in the 1996 menus, drawn the way the game draws, with its fonts, its colours and its pace? If yes, it probably fits. If it needs explaining, it probably doesn't.

Not for this project, however well made (each is a fine idea for a mod or another game):

- neon underglow, a drift-score combo meter, or a HUD that flashes and counts points;
- ray-traced reflections or a "remastered" texture pack that changes how the game looks;
- an open world, a battle royale, loot boxes;
- menus redesigned like a 2020s launcher.

## What is welcome, and what to ask about first

**Welcome, no need to ask:** bug fixes (the most welcome of all, whether ours or the original game's), crash fixes, tests, documentation, performance that does not change how the game looks or plays, and support for more controllers and hardware on the platforms we support.

**Ask first, in [Discussions](../../discussions):** before you spend days on it. Anything large; anything that changes the menus, the HUD or how the game looks; new game modes or features; ports to other platforms; Spirited Drive Studio, the editor, which is still in progress. A short thread first saves you work that might not fit.

**Fixes before features.** We prefer quality to speed: one change done well, merged slowly, over many merged fast. A pull request may stay open a while because a release or a fix comes first; it is not forgotten.

**Platforms:** Windows, macOS and Linux. Other platforms are not supported for now. Not because they are unwelcome, but for the same reason as above: a PC game needs real care to feel right on a touch screen, a handheld or a TV, and every platform we take on has to be tested and kept up as well as these three. App-store versions are a different matter: there won't be any, because the game needs the player's own copy of the original CD.

## How we talk: in writing, not in real time

Everything happens in writing on GitHub: issues, Discussions and pull request comments. There are no calls or chats to keep up with, and an answer may take a few days: we are a small team, and nothing here needs to be answered at once.

Writing it down is the point. A decision that lives in an issue or a pull request can be found and read years later by someone who was not there. So:

- link the issue or the discussion a pull request comes from;
- write so that someone who missed the conversation can follow it: what, why, and what was decided;
- if something was agreed in a comment, the pull request or the docs say it too, not only the thread.

## The one hard rule

**Never add game data** to the repository, an issue, a pull request or a release: nothing from the PC CD or the PlayStation disc, no textures, tracks, cars, sounds, music, videos, executables or dumps of them, not even small pieces in tests. Pull requests that contain any are closed. Our own data (light maps, car masks, artwork) is fine, under CC BY-SA 4.0.

Do not ask for, or link to, copies of the game.

## Reporting bugs

Open an issue with the **Bug report** template. Please include:

- the game version (main menu corner, or Options);
- your system: Windows, macOS (Intel or Apple Silicon) or Linux, and its version;
- the steps to reproduce, what you expected and what happened;
- the log file (the template says where it is).

Questions, ideas and show-and-tell go to [Discussions](../../discussions), not issues.

## Building

You need CMake 3.24+, Ninja, a C99 compiler and SDL 3.

```sh
cmake -S . -B build/native -G Ninja
cmake --build build/native
ctest --test-dir build/native
```

With Nix: `nix develop -c sh -c '…the same…'`. The game reads its data from `original/` (copy your CD there, it is gitignored) or from the folder chosen in the first-run screen. More in [docs/building.md](docs/building.md).

## How a pull request travels

1. **Ask first** if it is on the list above.
2. Fork the repo and branch from `main`. One change per pull request.
3. Behaviour changes go behind a setting whose default `0` means "as the original executable".
4. Add or update tests. `ctest` must pass and the build must have no compiler warnings. The rest of the house rules are in [docs/development.md](docs/development.md).
5. Open the pull request with the template: what changed, why, and how you tested it.
6. **Your first pull request waits for a maintainer** to let its CI run: GitHub asks that for every first-time contributor, it says nothing about your change. The checks then build and test it on Linux, macOS and Windows, without the CD's data: the tests that need it skip themselves.
7. **Review** happens in the pull request's comments. Expect questions and a round or two of changes; that is normal here, not a no.
8. When it is approved, a maintainer puts it in the **merge queue**. There the full test suite runs again, this time with the CD's data and with sanitizers. If something fails, we say so in the pull request.

The history of `main` is linear: rebase on `main` when asked, no merge commits.

### Using AI assistants

Much of this project is written with AI coding agents, directed, reviewed and tested by the maintainers. You may use them too, on the same terms: you have read and understood every line you submit, and the pull request says how it was tested, and on what (your own machine and CD, automated runs only, or not run at all).

## Licence of contributions

By submitting a pull request you agree that your contribution is licensed under the **GNU General Public License v3.0 or later** (code) or **CC BY-SA 4.0** (data and artwork), the same licences as the project, and that you have the right to submit it.

## Conduct

Be kind, assume good faith, keep it about the work. See [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).

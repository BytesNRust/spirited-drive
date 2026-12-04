## What and why

<!-- One change per pull request. What does it do, and why? Link the issue or the discussion it comes from: Refs #123 (the issue stays open until a release fixes it and the reporter confirms) -->

## Release note

<!-- If players will see this change, one line for the release notes, written for players. Otherwise: none. -->

Release note:

## How it was tested

<!-- ctest (with or without your own CD in original/), a sanitizer build, a headless capture, a race on track X, on which system... Say if it was only run by automation. -->

## Checklist

- [ ] No game data from the CD or the PlayStation disc (textures, tracks, cars, sounds, dumps) anywhere in the change
- [ ] Discussed first, if it is large, changes the menus or the look, adds a mode or a platform, or touches Studio ([CONTRIBUTING.md](https://github.com/BytesNRust/spirited-drive/blob/main/CONTRIBUTING.md#what-is-welcome-and-what-to-ask-about-first))
- [ ] Behaviour changes sit behind a setting whose default `0` is "as the original"
- [ ] Tests added or updated; `ctest` passes and the build has no compiler warnings
- [ ] Docs updated with the behaviour (a new setting in `docs/settings.md`)
- [ ] I agree my contribution is licensed GPL-3.0-or-later (code) / CC BY-SA 4.0 (data), as in CONTRIBUTING.md

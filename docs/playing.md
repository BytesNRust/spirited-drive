# Playing Spirited Drive

Spirited Drive plays *The Need for Speed SE* (PC, 1996) from your own copy of the game, in one of three modes. You pick one in
Spirited Drive Manager, which opens at the first start, and you can change it any time on the top row of the Game Mode screen (`‹ Restomod '26 ›`, Left / Right or a click):

- **Stock '96**: the 1996 game as it shipped, 4:3, original menus, only its bugs fixed;
- **Restored '96**: the same game on a modern screen, widescreen and smooth motion up to 144 fps (start here if unsure);
- **Restomod '26**: everything in Restored, plus the additions below (weather, four times of day, night lighting, shining cars, a 360 degree camera, the lost moon track), on by default, and everything yours to tune; it takes editions.

What you change is kept for that mode alone. All three play with keyboard, gamepad or wheel. Stock and Restored show the original's screens; Customize Spirited Drive
opens in every mode, but there only the cheats, the speed units, the mirror, rally and Lost Vegas switches, the update check and a few more rows are live,
and the rest is greyed out. Each addition below says which modes have it:

- **Graphics Detail** (Options → Graphics, one page). Full screen and scaling are in every mode; format and refresh are in Restored and Restomod;
  the rest is Restomod's:
  - format 4:3, 16:10, 16:9, 21:9 or Auto (the display's own shape, up to the real 21:9), with the same 640x480-style pixels, just wider (Restored, Restomod);
  - scaling: fill, or whole multiples only;
  - full screen (every mode) and refresh 60 / 120 / 144 Hz (Restored, Restomod; the race still steps at the original rate; the frames between steps are
    interpolated);
  - field of view;
  - view distance Close / Medium / Far / Ultra;
  - perspective-correct 3D, texture filter and fog;
  - light effects: the tracks' baked light and the cars' soft shadows;
  - render threads: Auto by default (as many as the machine's logical cores, at most eight), or off (the original's one
    thread), 2 or 4. The picture is the same with any of them; the game runs quicker with the threads on.
  - render scale: 1x by default, or 2x or 3x: the 3D world is drawn at that many times the frame's size and scaled
    down, so it is sharper (and slower) the higher it is.
  The pause menu's Graphics opens the same screen; the rows that need a new race say "(next race)".
  **Alt+Enter** (Windows, Linux) or **Cmd+Ctrl+F** (macOS) turns full screen on and off at any time, in every mode, in a menu or in a race; the choice is kept, as in Graphics. The format is left as it is (Graphics' Full screen row also takes the desktop's shape).
- **Controls** (Options → Controls setup; gamepads and wheels work in every mode): it binds any action (steering, gas, brake, gears, camera, handbrake, horn,
  pause, view, Nitro) to keys, pad buttons, triggers or axes. Its first screen has two groups: Keyboard (Assignments, Hotkeys) and Controller (Device, Device type, Test, Assignments, Tuning, Hotkeys). **Device type** is Auto (what the device says it is), Wheel or Gamepad: use it when a wheel is read as something else, for example a wheel base in a console compatibility mode.
  Controller → Tuning has three pages: Steering (dead zone, end stop, sensitivity, steering curve, speed sensitivity, wheel rotation), Pedals (dead zone, end stop and curve of each: Linear, Soft or Very soft) and Force feedback (the strength of the wheel; Steering force, Centring and Tyre slip, a wheel's own forces; the pad's Rumble; Road effects, the shake of the road under you; Impacts, the kicks of crashes, walls, knocked scenery and gear changes; Weight when slow, the heaviness of a wheel while the car is slow or stopped, which also stops it swinging when you let go; Invert FFB, which turns the steering forces the other way round, On for a wheel and Off for a pad until you choose; Minimum force, the least push a wheel is given, 0 to 20 %; and, apart from the rows, Defaults). Each force goes from 0 to 200 % and has a Test after its value, which plays that effect alone at the page's strengths; the controller in use is named under the title of the three pages. When the steering force and a vibration together would pass the wheel's top (the wheel adds them up, so the stronger hides the other), the Force feedback page says "Strong forces hide each other". Every row is there for every device and can be set: a force the device cannot play is not felt. Wheel rotation on a stick does nothing at 360, the default; under it, the full steer comes at that share of the stick's travel. The first two show what the game reads from the pad as you move it. In `controls.cfg` the Device type is `device_type=wheel` or `device_type=gamepad`, and no line for Auto. A wheel pedal that reads backwards can be turned round in a `controls.cfg` that says `custom=0` (`gas_invert=1`, `brake_invert=1`); a pedal or trigger assigned to a control reads from where it rests, and ignores those two lines.
- **Customize Spirited Drive** (Game Mode, or Options) is a hub of five screens, laid out like Controls setup: the title names the hub, a subtitle names the screen you are on, and there is no pager. Pick a screen with Up and Down and Return (or the mouse); on a screen, **Done** saves what you changed and goes back to the hub, and **Esc**, **Cancel** or the right mouse button undoes that screen's changes and goes back. On the hub **Done**, **Esc**, **Cancel** and the right button leave; what a screen saved stays. (In Stock and Restored only the rows named below are live; a screen with none, or one a host's game decides whole, is dimmed on the hub and does not open.)
  - **Cheats**: Explode, Nitro, Turbo, No flip on crash (your car takes every crash as a bump and stays on the road; not in network races), Warrior player car, Lunar Gravity (Restomod; Off, Lunar Springs only, or All Tracks);
  - **Unlocks and mods**: Warrior as a rival, Lunar Springs (Restomod only: the moon track of the PlayStation version, never released on PC and left hidden in the PC game's code and art; run as Rusty Springs' rally, from unlock level 2), unlock level, car colours, body shine, particle effects (Restomod: Original, or Improved with sparks, the exhaust's vapour and the wheels' new spray and dust);
  - **Driving**: speed units, no driving assists, difficulty (Easy, Original, Hard), and, in Restomod, under **Time trial**, the ghost car (your best lap, shown or hidden) and under **Head-to-head**, traffic (None, Less, Original, More: ten cars) and police (Off, Original) and police car (Default, Random or one of your installed police cars; on an added track Default is the police cars the track names, when you have them installed). Police car changes only how the police car looks: it keeps the original's size and performance, a replay shows the car it was recorded with, and it is dimmed while no police car mod (`police=yes`) is installed. These apply to races on this computer (a network race keeps the original's, except Single race traffic below), and a race with another amount of traffic or with police off is recorded like any other, its row saying so (NO COPS, LESS CARS, NO CARS, MORE CARS; in Best Times they come before the cheats in the same block of four, "+N" standing for what does not fit); under **Single race**, traffic (Off, On): a single race on a stage track with traffic has five traffic cars and, where the track has police, one police car (its row in the records says MORE CARS; in a network race of two players the host's choice applies, without police);
  - **Race screen**: bumper-view mirror, police radar in the exterior views, replay cameras in races, rival car markers, 3D render stats, right panel (the map, a clear map with no box, over a faint dark circle, the gear lever or neither), rev counter (shown or hidden in the outside views), 360 camera;
  - **Miscellaneous**: start screen (Game Mode, Network or Control Central), intro videos, card badges, on-screen keyboard, **Updates and statistics** (Off, Only updates, Usage data; New usage ID).
  Three actions stay on the hub itself: **Open the log folder**, **Star us on GitHub** and **Restore profile defaults** (the mode's defaults; it asks for a second Return).
  The typed cheat codes still work. In Restomod, with a cheat on, Control Central shows CHEATS ENABLED.
- **Unlock level**: as in the original, level 1 opens the mirror tracks, the Warrior and Lost Vegas; level 2 adds the
  rally tracks, the reverse way round (Restomod) and, in Restomod, the Lunar Springs switch. Stock and Restored keep the level in
  `config.dat`; Restomod keeps its own, 2 until you change it on Customize Spirited Drive.
- **Track variants**: in Stock and Restored the mirror and rally versions are entries of their own on the track
  screen. In Restomod they are switches on the track screen (Mirror, Reverse, Rally, over the track length), Control
  Central's arrows step the tracks alone, and the track card shows the layout letters, weather, time of day and laps.
  The original's tournament as played in Restomod takes its variants from the same switches before its first race; from then on every race
  runs them (Lost Vegas without mirror and rally) and the switches show them without turning. A saved tournament
  keeps them in `NAME.VAR` beside `NAME.SAV`; a save without one loads with the plain track. Stock and Restored
  tournaments are the original's, with no variants.
- **Records**: Stock and Restored keep the original's records in `config.dat`, every race in the same table.
  Restomod keeps its own in `race_records.dat`: a table per track, layout (normal, mirror, reverse, rally and their
  mixes), cheats or none, and lap count, saved after every race of every mode. A race with Explode, Nitro, Turbo,
  No flip on crash, the Warrior or the moon's gravity goes to the cheats table, each time marked N / E / T / W / L / G; every row also
  keeps its weather, time of day and difficulty. The best lap is shared by every lap count. Best Times picks the
  table on the strip under the track's name (Up and Down to a field, Left and Right to change it, Tab for the next
  page: the ten best, then the best lap or a stage's segments; the page's selector sits over Road/Track). With the
  mouse, the arrows step a field either way and a click on its word steps it on. The first Restomod run imports what `config.dat`,
  `records.dat` and `free_records.dat` hold and leaves those files as they were.
- **Keys in a race**: F1 / F2 the bumper view's mirror and radar, F3 view distance, F5 sound, F6 rival car markers,
  F7 / F8 HUD, F9 replay, F12 the 3D render stats overlay (Restomod only). With the Nitro cheat, hold N (or the pad's Nitro button)
  at the start for the launch.
- **A replay without its controls**: a double click on the picture while a replay plays hides the replay's controls and the
  pointer, and another shows them again (every mode). Hidden, the mouse presses nothing; the keys and Esc work as before. It
  stays as it is until the game is closed and is not saved. The HUD (dials, map) is not part of the controls and stays.

Every setting, its range and what each mode sets is in [settings.md](settings.md). Network races are in
[online.md](online.md), mods in [modding.md](modding.md).

## Tournaments (Restomod)

In Control Central, pick Tournament and step the tournament card: the original's tournament as Class A, B and C, and three more. The extra ones keep their own progress and leave the original's saved tournament and unlocks as they are. In these, each race's weather, time of day, laps and layout are set by the tournament: the track screen shows them shaded with the race you are on, and you cannot change them. A tournament file of your own can leave the time of day and the weather to the player ([modding.md](modding.md), `conditions=free`). The card shows your best place in the tournament and, with one in progress, the race you are on. RACE then asks whether to continue or to restart it; on a finished one it asks whether to start it again. Your best place is kept.

* **Circuit Masters**, in this order: Rusty Springs at dusk, Autumn Valley the reverse way round, Burnt Sienna mirrored, Vertigo Ridge in fog and Transtropolis.
* **Dust Devil Rally**: the rally versions of the same five circuits.
* **Midnight Cup**: City, Coastal and Transtropolis at night.

## Files

The game's own `config.dat` is kept as the original writes it. Spirited Drive adds its own files beside it, in **the game's user folder**:

<!-- the one place the folder's name and paths are written: a rename changes this line -->
the game's user folder is `Spirited Drive` in the OS's per-user data directory: `~/Library/Application Support/Spirited Drive/` on macOS, `%APPDATA%\Spirited Drive\` on Windows, `~/.local/share/Spirited Drive/` on Linux (`$XDG_DATA_HOME/Spirited Drive/` when that variable holds an absolute path; settings, records and the log are all there, nothing under `~/.config`).

`--mode stock|restored|restomod` starts that run in the mode named, and `--edition ID` starts it in Restomod with the edition
`editions/ID.ini` (`--edition original` is the standard edition; an ID that is not there is refused with
the ones there are). Both are for that run alone: your own mode and edition stay saved as they were, until
you pick another in the game.

`--user DIR` on the command line puts the game's user folder at `DIR` instead (a portable install). `--mods DIR`
only says where the mods are (by default the `mods/` folder in the game's user folder, when it exists) and holds none of the player's files.

When the data folder has been moved (Spirited Drive Manager), a small file, `location.cfg`, stays in the folder above and holds the path of the new one; the game, the Manager, Studio and the Windows uninstaller go by it. A version older than that does not read it: it starts with an empty folder, so keep to one version. `--user` takes no notice of the file.

`--managed-updates` is for a copy that a launcher or a package keeps up to date: the game neither asks for the newest version nor shows the update notice; with the Updates and statistics switch on, it only counts the start.
Anything the earlier folders held (`TNFS Restomod/`, then `tnfs/tnfs/`, in the same place, or a mods directory's `user/`) moves to the game's user folder once, said in
`spirited-drive.log`; a file that is already there stays and the old copy is left alone.

| File | Contents |
|------|----------|
| `port.cfg` | The mode in use (Stock, Restored or Restomod) and, if you have one, the folder of a PlayStation disc's files |
| `stock.cfg`, `restored.cfg`, `restomod.cfg` | What the player changed in that mode, and only that |
| `controls.cfg` | the bindings and axis settings |
| `extras.cfg` | Customize Spirited Drive's switches |
| `stats.cfg` | which of the anonymous counters this install has already sent, so each goes once |
| `usage.cfg` | only with **Usage data**: your consent and the random usage ID |
| `usage_queue.cfg` | only with **Usage data**: the events not yet sent, one a line |
| `running.cfg` | only with **Usage data**: there while a session runs, so the next start knows of one that closed unexpectedly |
| `internal` | not made by the game: a file of this name marks what one of our own development machines sends |
| `race_records.dat` | Restomod's records (`records.dat` and `free_records.dat`, from earlier versions, are only read once, to import them) |
| `race_records_cars.dat` | Restomod's records by car: every race's records in a table per car by its `id` (`rx7`, `viper`, `warrior` for the stock cars; an added car's own, see `docs/modding.md`, *Adding a car*), beside `race_records.dat`, which still gets every race. The first time, `race_records.dat`'s rows are copied in, each to its car's table. `race_records_added.dat`, from the version before, is only read while there is no `race_records_cars.dat` |
| `config.dat`, `Replay.rpl`, saved games | the game's own player file, the last replay and the saves |
| `Replay.rpx` | the last replay of a race with an added car; it plays back only with that car's mod loaded and unchanged, and with a game whose rules for added cars are those it was made with |
| `logs/` | what the game said, one file per run: `spirited-drive.log` is the last run (send it with a bug report; Customize Spirited Drive's Open the log folder opens this folder). Older runs are kept next to it, named by the time they started, up to about 20 MB or 50 runs, the oldest dropped first. The last run that did not end cleanly is kept as `spirited-drive-unclean.log`. The first start of this version moves the logs of older versions here. These files write your player's folder as `<user>` and your home folder as `~` |
| `gamedata/` | your copy of the game's files, made at the first start from your CD, a folder or an ISO image |
| `mods/` | the default place for a mod (an overlay of the game's files) |

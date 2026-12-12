**Spirited Drive** 0.16.3 reorganises Customize Spirited Drive into five screens, gives controller tuning three pages, groups Controls Setup by keyboard and controller, and smooths the videos and the frames in rain and storms.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.16.3-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.16.3-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.16.3-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.16.3-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.16.3

- **Customize Spirited Drive in five screens.** The screen that was called Customize Game is now Customize Spirited Drive, and its three pages became five screens: Cheats, Unlocks and mods, Driving, Race screen and Miscellaneous. The main list says what is set on each screen (for example «2 cheats on» or «mph, Original»). Done saves what you changed on a screen; Cancel, Escape or the right mouse button undo it. In Stock and Restored, a screen with nothing you can change there is dimmed and says why. Your saved settings and your codes are unchanged.
- **Controller tuning in three pages.** Steering, Pedals and Feedback, each with its own Defaults. Steering adds an end stop, a choice of steering curve (Auto, Linear, Original, Soft, Very soft) and a speed sensitivity setting for gamepads, off by default. Pedals sets the dead zone and end stop of the gas and the brake, on a wheel's pedals or a gamepad's triggers.
- **A tidier Controls Setup.** Its first screen is now in two groups, Keyboard and Controller. The controller's assignments list the same actions as the keyboard's, in the same order, and Pause and Race menu moved to the controller hotkeys. Your bindings are kept.
- **Separate strengths for force and rumble.** The Feedback page has Force feedback, for a wheel, and Rumble, for a gamepad, so lowering one no longer changes the other. Force now starts at 30 % and moves 1 % at a time below 20 %. Two new sliders, Road effects and Impacts, set the shake of the road and the kicks of crashes, walls and gear changes on top of that strength; both start at 100 %, which is what you felt before. A Test feedback row pushes once to each side, or says «Not supported».
- **Live bars while you tune.** The Steering and Pedals pages show what the game reads from your controller right now, with the dead zone and the end stop marked, so you can see what a setting does as you move.
- **The game picks the best controller you have plugged in.** A device with force feedback comes first, then a wheel, then a gamepad. A wheel driver's second, empty entry under the same name is no longer taken. With two or more devices connected, the one that moves when you capture a binding is the one the game plays with, and Cancel puts back the one it played with before.
- **Full lock at low sensitivity.** With Sensitivity below 100 %, pushing the stick all the way did not give full lock. Now it does: a lower value only softens the centre, and 100 % and above work as before.
- **The videos look right.** A new picture no longer shows for one refresh with the colours of the last one (the garbage frames), a damaged frame keeps the last good picture on screen instead of an older one, videos are scaled smoothly to the window instead of in uneven blocks, and the picture is paced at your display's own refresh rate, with no tearing at 75 or 144 Hz. Menus and races are drawn as before.
- **Gamepads in the car showcase.** The accept button did nothing in Car Setup or on the records screen, nor anywhere on the showcase of the Warrior or an added car; now it works. Car Setup has Done and Cancel, and a click on an empty spot inside it no longer closes it.
- **Tunnel mouths in Restomod.** The car no longer brightens at the first point inside a tunnel's mouth.
- **A black strip behind the start lights.** With some cars, the Diablo among them, the police flash could paint that strip blue or cream for the whole countdown. It stays black now.
- **Smoother frames in rain and storms.** The tables for the sky, the fog, the road and the spray are made again in less time when a brake lamp lights, and a storm's lightning levels are made while the race loads, so the first flashes no longer cost a long frame. The pictures are the same.
- **Newer mods say what is wrong.** A mod made for a newer mod format than the game reads is now refused with a message that tells you to update the game.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and tell us what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.

Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Spirited Drive, Open the log folder).

Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.

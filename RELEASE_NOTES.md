**Spirited Drive** 0.21.0 is our Christmas release: replays you hear from the television camera, traffic in single races, rivals that slip in rain and snow, and tournaments that remember where you were.

<p>
<img width="425" alt="A replay seen from a helicopter camera, two cars on the road" src="IMAGE-1" />
<img width="320" alt="A single race on City at dusk with traffic on the road" src="IMAGE-2" />
</p>

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.21.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.21.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.21.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.21.0-linux-x86_64.AppImage` |

On the first start, Spirited Drive Manager asks for your CD (a folder with its files, or an ISO image of your own disc) and where to keep your data. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept, in the same folder as before. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.21.0

There is a lot under the tree this year. The new driving and replay features are in Restomod, and the wheel settings work in all three modes. Try them and tell us how it goes.

### Replays like on television

- **Hear the car go by.** You now hear a replay from where the television camera stands: the engine swells as the car comes near, tyres, sirens and crashes move from one side to the other, and then it all fades down the road.
- **A news helicopter overhead.** It holds the car steady, pulls in and out, drifts round it with a slight tremble and opens its view when another car closes in. In a police chase, AUTO often looks back at the pursuit from ahead.
- **Cameras that find the car.** When a hill, a tree or a house front would get in the way, they move, and AUTO switches to a shot where you can see the action.
- **Pause means pause.** Smoke hangs in the air, the front wheels stay just as you left them, and a rewind shows the new moment as soon as you let go.

### Traffic

A single race now has traffic and police on City, Coastal and Alpine, a touch the race against your rivals never had: five cars to get past while you fight for the lead, and a police car where the track has police. The traffic stays around you, so rivals far away do not meet it. Turn it on in Customize Spirited Drive, Driving, under Single race. This is new and little tested.

Head-to-head gets **More**: ten traffic cars instead of six, and up to eight of them on the road at once, twice as many as before. With car colours on, traffic also comes in all sorts of colours.

The original circuits and tournaments stay as they were. Records set with extra traffic say MORE CARS, and 0.20.0 cannot play those replays.

### Rivals in rain and snow

The weather is no longer your problem alone. In rain and snow your rivals lose grip too, brake earlier and take bends more carefully, and on snow you will really see it.

### Tournaments that remember

Leave a tournament half way and pick it up where you were: the card shows your best place and the race you are on, and RACE offers Continue or Start again.

Each card shows its race's own weather, time and laps, finished races stay on the track selector, and you can browse every car.

### Wheels

Feel the car get heavy as you crawl and light up as you speed away. Every force feedback effect now has its own Test, goes up to 200 % and has a new minimum force to go with it, and the page warns you when steering force and vibration together are more than the wheel can give.

Accept and Back in the menus can use the same buttons you race with, and gamepads rumble on the Road effects Test.

### A ghost in your colours

Your best lap comes back to race you, painted as you drove it, and now you can watch it gaining on you in the mirror. Show or hide it in Customize Spirited Drive, Driving, or with G. 360 Camera has moved to the Race screen page.

**Going back to 0.20.0** after playing this version loses your ghosts.

### More to play with

- **Pedal and steering gauges** show where the pedals and the steering are, as the game reads them, while you race. Turn them on in Customize Spirited Drive, Race screen.
- **No flip on crash,** a new cheat: hit the wall and stay on your wheels. Its records are kept apart, marked NO FLIP, and it is off in network races.
- **Particle effects,** Original or Improved, in Customize Spirited Drive. Improved gives you the exhaust vapour of a standing car, sparks, and now spray and dust from the wheels too. The row takes the place of Effects in Graphics Detail.
- **Police radar beep** can be turned off, and the lights keep flashing.

### Network races

**Everyone needs 0.21.0** to play online, so update every computer before you meet.

**Traffic for two.** A two-player single race can have traffic too: the host turns it on in Restomod, and five cars join you, without police. New and little tested.

### Fixed

- Exhaust vapour stays at the pipes of a standing car on slopes and banked roads.
- The silver shine is back on the cars' dark window glass.
- At night and in tunnels, a car is no longer drawn all black for a moment.
- Clicking Done with the mouse in a replay opened from the pause menu no longer freezes the screen.
- The text we added to the menus now has the same soft shadow as the original's, and the shadow under menu items is a little lighter.
- On a very slow computer, one tap of a key in a menu no longer counts more than once.

Mods cannot be installed yet. When they can, they will find the ground ready: support for added tracks, cars and tournaments has been improved.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Wheels:** the new force feedback was tuned on a few wheels, so how it feels will differ from one wheel to another. If yours feels wrong, tell us the model and what it does, with `spirited-drive.log`.
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and let us know what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Let us know how it goes on yours.

## Bugs and ideas

Found a bug? Got an idea? Or just want to say hi? We read everything, in the open, on [GitHub Discussions](https://github.com/BytesNRust/spirited-drive/discussions).

For a bug, [open an issue](https://github.com/BytesNRust/spirited-drive/issues) with `spirited-drive.log` (Customize Spirited Drive, Open the log folder). Please don't attach files from the original game.

**Spirited Drive** 0.14.2 makes the Customize Game and Multiplayer screens easier to move through by keyboard, brings the Warrior into the car choice, and keeps the game's log files in one folder.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.14.2-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.14.2-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.14.2-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.14.2-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.14.2

- **Customize Game and Multiplayer by keyboard.** One press moves one step, and the focus goes past the rows that are held (dimmed) instead of stopping on them. Up and Down now walk round through the switches, Done and Cancel and back to the first switch, so you no longer need Left or Right to reach Cancel. Quick taps count too: pressing Down or Up fast no longer leaves the focus stuck on the first rows. On Multiplayer, Down on Cancel goes back to the tile you left, and Up on Host or Join goes to Cancel. On Customize Game the page indicator is a stop between Done and Cancel: Up and Down reach it, Left and Right change page. On the track screen (Restomod) Up and Down step through the items in the same order both ways.
- **Escape and held keys stay on their screen.** A key held down while a screen fades out is no longer read by the next screen: Escape held a moment on Graphics, Controls, Extras, Best Times or the car records used to go back two screens. Escape on a car showcase video now stops the video and leaves the showcase open.
- **Controls Setup has a Test row.** It sits between Device and Keyboard keys. With the focus on it, a controller's accept and cancel buttons do nothing but show on its line, so you can check them.
- **The Warrior joins the cars you can pick** (Restomod). It appears in the rival carousel, its card carries its name (Warrior PTO E/2) like every other car's, and its showcase page has its own purple background, a little dimmed. If the rival cannot be the Warrior (Warrior Rival Car off, or a single race), the showcase leaves it out of Next and Previous.
- **F5 silences the weather too.** Sound off now also silences the rain around a stopped and a moving car, the tyre spray, the puddle splashes, the thunder and the roll of tyres on snow. They used to keep playing.
- **Rain follows the road.** On climbs and descents the rain streaks now come from where the car is heading, not from a fixed point.
- **Traffic cars look better** (Restomod). At night a traffic car's tail lights get a soft red halo. The Jetta, the Jeep and the Le Mans have new masks painted for their lights and colours, which also changes how they shine by day.
- **Lunar Springs, in its own right.** The results of a Lunar Springs race and Best Times now read the Lunar Springs table and not the rally's. The results screens say Lunar Springs Raceway instead of Rusty Springs, the header no longer says RALLY, the line under the title is yellow like the other tracks', and a guest on a host's Lunar race sees their time in Lunar's records.
- **Lunar gravity pulls a crash too.** With lunar gravity on, a crashed car falls at the moon's pace. Old replays recorded with lunar gravity that contain a crash may play that crash differently now.
- **ABS and traction control stay put.** Set in the car showcase's SETUP panel, they are no longer reset when you go back to Control Central.
- **Menu details.** The Game Mode selector's arrows sit next to the widest mode name and its small lines and the Multiplayer title use the same sizes and places as the other screens. On Best Times, DONE no longer stays lit beside a lit field when you move with the keys.
- **Network stability improvements.** This version plays online only with itself (network version 3): update every computer.
- **Join by address.** On the Multiplayer screen, above the games list (captioned **Races in your LAN** under its box), **Connect to IP...** lets you type the host's IP address, with an optional port (IP or IP:PORT). The game remembers it and looks there every time, along with the LAN.
- **Log files in their own folder.** The game's log files now live in a `logs` folder inside your player folder, and the older ones are kept by size and count (about 20 MB and 50 runs). Customize Game, page 3, Open the log folder opens it. Attach `logs/spirited-drive.log` to a bug report.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your **local network (LAN)**. They are **very beta**: expect problems and tell us what you find. Use the same version on every computer. You can join a game over the internet by typing the host's address, but there is no server to find games and nothing is encrypted yet. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.

Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).

Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.

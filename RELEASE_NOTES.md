**Spirited Drive** 0.22.0 is our New Year release: new skies over the original tracks, storms with lightning in the distance, your replays on video tape and a helicopter that moves in and out. 0.22.1 refines the skies and fixes a few things.

<p>
<img width="56%" alt="A race under the new sky" src="https://github.com/user-attachments/assets/550b937d-b236-40d7-9792-36831ad32971" />
<img width="42%" alt="A replay from the helicopter camera with VHS replay on" src="https://github.com/user-attachments/assets/38aedeed-e759-4877-ac20-036c311e9411" />
</p>

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.22.1-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.22.1-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.22.1-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.22.1-linux-x86_64.AppImage` |

On the first start, Spirited Drive Manager asks for your CD (a folder with its files, or an ISO image of your own disc) and where to keep your data. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept, in the same folder as before. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.22.1

- **Lost Vegas has its night sky again.** It showed a daytime sky above the night city in Restomod.
- **Each track has its own sky in Restomod.** Banks of cloud over the sea on Coastal, grey skies over Vertigo Ridge and Industrial, darker nights in Lost Vegas and more.
- **Mist and smog.** In Restomod, mist stands at the foot of the hills on Vertigo Ridge and smog on Industrial. The grain of the sky is much finer and no longer looks like a checkerboard.
- **Exhaust on a standing car.** In Restomod, it is now pushed back out of the pipe and rises, gets thicker when you rev in neutral, and shows from the closest outside camera too.
- **Traffic in new colours.** In Restomod, a traffic car that comes back onto the road ahead now wears another colour.
- **Cleaner shadows.** In Restomod, the shadow under the cars no longer shows orange blots or a dark edge in the colours of the cars' paint.
- **Follow camera.** Seen from the side or the front, your car is no longer drawn over cars that are closer to the camera.
- **Drive page.** In Spirited Drive Manager, the boxes no longer overlap the DRIVE button, and long edition names fit.

## New in 0.22.0

### New skies

All tracks have a new sky for dawn, day, dusk and night, with sun, moon, clouds and stars. It turns with the road, the sun stands where the shadows are cast from and has a light lens flare (under Particle effects), and dawn and dusk colour the world to match. Each track has its own mood, from banks of cloud over the Coastal sea to grey skies and mist on Vertigo Ridge. Mountains, city and sea stay in front of it. At Render Scale 2x and 3x it is drawn twice as fine, and City's noon stays overcast, as in the original.

### Rain and storms

Rain now falls as many more thin drops, tinted by the sky, and at night the ones your headlights catch stand out. Rain, snow and fog have covered skies of their own, with clouds that drift and turn with the road. Storms are heavy and dark, with lightning bolts falling in the distance.

### Replays

- **VHS replay.** Watch your replays with the look and sound of a video tape, Soft or Full. Its on-screen counter shows the race clock, and the display can stay or fade. It is off by default; turn it on in Customize Spirited Drive, Miscellaneous.
- **Helicopter shots that breathe.** The replay's helicopter cameras now go from close shots of the car to wide ones full of scenery, and back.

### Also new

- The Rev counter row is now called Rev counter gauge.
- A new setting, Dash view mirrors, in Customize Spirited Drive, Race screen: choose Hidden to drive with no mirror in the cockpit view.

### Fixed

- **Network races with a high ping** no longer drift apart between the players' screens. Every player needs 0.22.0 for this.
- **Windows:** at dawn, dusk and night the whole dashboard takes the light of the time of day, not only part of it.
- **Windows:** the background behind the credits no longer has specks on it.
- **Replays:** the pad or wheel no longer shakes while you watch, also after rewinding. In Restomod the picture moves while you hold rewind or forward, not only when you let go.
- **Winding a saved replay** in Restomod now stops at the moment you chose.
- **Gear changes** are no longer silent while a crash or a horn sounds.
- **Skid marks** are laid under the tyres, and keep their width in the television replay cameras.
- **Night racing:** street lamps no longer leave part of the road black or turn the ground green or brown in places. Two dark buildings, on Alpine 1 and in Transtropolis, have lit windows.
- **Tunnels:** your headlights work inside by day too, the pale band some tunnel entrances showed at dawn and dusk is gone, street lamps no longer stop short of a tunnel, and City's tunnels at dawn and dusk are one clean orange.
- **In-car map box:** in Restored and Restomod it shows what is really behind it, so on wide screens a stale piece of dashboard no longer hides the road.
- **Mirror:** the horizon no longer sits too high in the bumper view or in Restomod, and at night it no longer shows a light grey sky.
- **Night and cars:** bright speckles no longer appear over the rev counter and other instruments, exhaust vapour is no longer near white, and the lamps of a car close to you keep their glow.
- **Rain** no longer falls towards the road on some uphill stretches.
- **Menus:** the soft shadow under the menu items is lighter, with the original's two-part shadow, and the In-race hotkeys heading is no longer hidden under the page title.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Wheels:** the new force feedback was tuned on a few wheels, so how it feels will differ from one wheel to another. If yours feels wrong, tell us the model and what it does, with `spirited-drive.log`.
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and let us know what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- **We are still refining the new skies.** Tell us what does not look right on your favourite track, with a screenshot if you can.
- **The new tournaments** are still in beta: the way they are presented will change in coming versions. Tell us what works for you and what does not.
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Let us know how it goes on yours.

## Bugs and ideas

Found a bug? Got an idea? Or just want to say hi? We read everything, in the open, on [GitHub Discussions](https://github.com/BytesNRust/spirited-drive/discussions).

For a bug, [open an issue](https://github.com/BytesNRust/spirited-drive/issues) with `spirited-drive.log` (Customize Spirited Drive, Open the log folder). Please don't attach files from the original game.

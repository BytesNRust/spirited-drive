# Network games (LAN)

A link game is the original's own: one machine hosts, up to seven join, and every machine runs the race from the same setup and the players' inputs.
Spirited Drive carries it over UDP. It is made for a **LAN**: machines on the same home or office network find each other by
themselves.

## Playing on a LAN

Two or more machines on the same network (the macOS, Windows and Linux builds). Each machine
runs its own copy. Start the game as usual: no options are needed, and the games on the LAN appear in a list.

In the menus:

1. Game Mode: **Multiplayer**, and enter your name. If the network port cannot be
   opened (another copy of the game is running, say), the game says so there.
2. The Multiplayer screen has three choices:
   - **Host a race**: on its screen, choose the connection type (**LAN** or **INTERNET**); **HOST IP** shows this
     machine's local IP, and **PORT** the port the race opens on (LAN 9495, INTERNET 9496 by default; each type keeps
     the one you type, from 1024 to 65535, in the player folder: `net_host_port_lan.txt`, `net_host_port.txt`). On
     INTERNET the screen reminds you to forward that UDP port on your router to **HOST IP**; your public IP is the one
     your router shows (the game asks no outside service for it). **HOST RACE**, at the bottom left, opens the race and others can join it
     (**SEARCH RACES** finds LAN races on 9495 only: on another port, joiners type its address);
   - **Join a race**: under the tile, choose the connection type (**LAN** or
     **INTERNET**), then **SEARCH RACES** (LAN) to open the box of open races, listed
     by their host's name, or **CONNECT** (at the bottom left) to join the host whose address you typed
     (see [Join by address](#join-by-address)). In the box, the race picked shows who
     is in it; choose it, then pick your car in Control Central. Esc or **Cancel**
     closes the box;
   - **Watch a race**: the same screen, to watch with no car.

   A race takes 8 racers and 4 watching. Joining one with 8 racers asks whether
   to watch it instead.
3. Control Central: the host sets the race type and location, then chooses
   **Race** (bottom left); the others start with it.
4. To leave, press Esc or choose **Cancel** in Control Central: the game asks first.

After 10 s with no race found, the box lists what to check, with this computer's
address on the network.

### Join by address

Under the **Join a race** (or **Watch a race**) tile, choose the connection type with Left and Right:

- **LAN**: **HOST IP** and **PORT**, then **SEARCH RACES** or **CONNECT**.
- **INTERNET**: **HOST IP**, **PORT** and **KEY** (the host's invitation key), then **CONNECT**.

Choose a field to type its value and press Enter. Only numeric IPv4 addresses work, not host names. A port left as it
was is the default one, shown dimmed. Pasting a whole invitation, `IP:PORT#KEY`, into any field fills all three and turns
the type to **INTERNET**. **CONNECT** looks for the race at that address and joins it; if it is not there, the game says
so on the right. Esc gives up the wait.

The game keeps the last IP and port of each type that connected, in your player folder: LAN's in `net_address.txt`
(it also looks for games there at every search, together with the LAN broadcast), Internet's in
`net_join_internet.txt`. The key is never written down: it is kept only until you leave the Multiplayer screens or quit
the game, and only its last 4 characters are shown.

A race from a version that yours cannot play with is shown as **Different version** and cannot be joined: update every
computer to the latest. 0.14.0 and 0.14.1 play only with each other, 0.15.0 and 0.16.0 play online with each other (0.16.0's encrypted games only with 0.16.0 and later: an older version neither sees nor joins them), and 0.9.0 to 0.13.x play among themselves; use the same version on every computer all the same.
From 0.16.0 the game's port is 9495, not 15000: a 0.16.0 game and a 0.15.0 game no longer find each other's races on
the LAN. Typing 15000 under **PORT** still joins a 0.15.0 host.

Firewall: allow incoming UDP on the port (9495) on every machine. On Windows, allow the game when the firewall
asks; if it was refused, allow it in Windows Security, Firewall & network protection, Allow an app through firewall.

On macOS, allow it when the system asks whether the game may reach your local network; if it was refused, allow it in
System Settings, Privacy & Security, Local Network.

### If a LAN game does not show up

- Try another network: guest Wi-Fi networks often keep devices apart.
- Check that the firewall lets UDP through on the port, on both machines.
- Check that both use the same port: a machine finds games by a broadcast to the LAN on its own port.
- Still nothing: some networks do not pass the broadcast the list relies on. Type the host's IP under **Join a race** and choose **CONNECT** (see [Join by address](#join-by-address)), or see [Advanced](#advanced-connecting-by-address), at the end.
- Look in `spirited-drive.log` (Customize Game, page 3, Open the log folder): a port that cannot be opened says
  `net_udp_open: port N: ...` (for example, already in use), and lines starting `net:` say what was sent, heard and
  could not be sent.

## What the host decides

Every machine runs the host's race: the original's setup (track, race type, laps, cars, track flags) and these rules of
Spirited Drive's, so that no two machines run different physics or draw a different race:

| Rule | From the host |
|------|---------------|
| mode | Stock '96, Restored '96 or Restomod '26: the session's shared rules |
| difficulty | Easy, Original or Hard for the rivals, the police and the traffic |
| weather, rain grip | clear, fog, rain or storm, and whether wet roads grip less |
| time of day | the exe's (morning, midday, evening) and the baked light's |
| reverse | the circuit driven the other way round |
| mirror, rally | the track's variants as the host's race runs them (its switches, or its tournament's) |
| the moon | Lunar Springs' textures, the moon's gravity (off, Lunar Springs or every track), rally gravel |
| cheats | NITRO, EXPLODE and TURBO |
| car colours | whether CUSTOMIZE colours are on, and the paint of each human's car |
| the Warrior | whether the Warrior is on offer for the car arrows (its switch or its level 1 and up): the host's setting, on or off: a guest of this version's Control Central follows it whatever its own mode's file or level say, and a host with it off turns any guest's car 11 into car 0 in the setup it sends (an older or modified guest too) |

Transmission, ABS and traction control stay each player's own choice, as in the original. Settings that only change what one player's own screen or
sound shows are not the host's and are not sent.

A guest never writes the host's values into its own files: they last for the race.

## The guests play in the host's mode

A guest of a Stock '96, Restored '96 or Restomod '26 host plays in that mode while in the game: its screens, picture and mods. On joining, a notice names the host's mode when it is not the guest's own ("Host's mode: Stock '96. Yours returns when you leave."; two lines in the message box); after leaving, or when the host is lost, the guest's own mode is back, with a second notice. Nothing is written to `port.cfg`.

- Fullscreen, scaling and speed units stay the guest's own.
- In Customize Game the rows the host decides (cheats, Warrior Player Car, Lunar Gravity, Lunar Springs Track, Unlock Level, Car Colours, Difficulty) are dimmed and marked "(host)".
- A visual setting the mode in force leaves free can still be changed; it is saved in that mode's file.
- A host of an earlier release sends its mode only with the race: the guest takes it for each race and returns to its own in the lobby.
- A guest of an earlier release keeps its own mode, as before.

## Colours

Each player's car has the paint that player picked. The rivals' paint is drawn from the race's seed on the host, so every machine shows the same colour
on every car.

In a Restomod session a click on the car card in Control Central opens the car's SETUP panel: colour, transmission, ABS and traction control. The panel
closes by itself when the host starts the race or the connection is lost. When the host plays without car colours, the Color row says so. The car's
showcase pages stay closed in a network game, as in the original, and so does the panel in Stock and Restored sessions.

## For developers

### Colours on the wire

Each guest sends its paint with its info record (`paint_pick` in the entry, spare byte +0x3d). The host puts every human's paint in its list; the one
car a rival must differ from is the host's.

### The rules on the wire

The setup goes in chunks `{1, 0, chunk, bytes}` of up to 0xf7 bytes, then `{1}`. The host's rules are one more chunk, number 4, before the end. A receiver
that knows no rules drops it, because chunk 4 lies past the end of the setup. A guest whose host sent none (an older version) keeps what it did before:
Original difficulty, no reverse, its own settings; from a host before the variants (record version 2) it keeps the mirror and
rally Control Central's link settings gave it.

The record is `TNFSSYN1`, a version byte, then one byte per field in the order of `game/race/session_rules.h`; a later version may add fields at the end.
Version 4 added the night as a last byte: byte 20 still says dusk for it, since a reader refuses the whole record with a time past dusk there, so a guest
older than version 4 races a night host at dusk.
Version 5 added the host's Warrior as a last byte (and the record is 34 bytes): an older guest reads the record as before and ignores it, so its own Control Central may
still offer the Warrior; the host does not rely on the guest: when its own Warrior is off it replaces a guest's car 11 by car 0 in the records of the setup it sends every
machine (link_rules_refuse_warrior), so that guest races car 0 as every machine does. A guest of this version with an older host's record (no word on the Warrior) keeps
its own. The network protocol number was raised to 2 in 0.14.0, so a 0.14 machine and an older one do not race together: the record's version 5 byte only matters between 0.14 builds. The Warrior's model is read from the CD by every machine whichever
car number a player sends.

In the lobby the host sends the same record after its settings message (kind 7), and sends the settings again when its rules change by themselves. A guest's
track card shows the host's weather, time, way round and moon from it. An older guest copies the settings' own bytes and ignores the rest; with an older host
the card shows the guest's own settings. In a link game the card's laps are the race's, on both sides (a custom count is not raced there).

### Testing it

`tools/link_loopback.sh BUILD_DIR finish|continue|quit|quitclick [OUT_DIR]` runs a host and a guest on one machine (UDP on localhost, SDL dummy drivers).
`HOST_ENV="TNFS_WEATHER=rain TNFS_REVERSE=1"` sets the host's environment only; the guest's log then says `session rules: ... weather 2 reverse 1`.
Its instances run with `TNFS_NET_LOOPBACK=1`: the network driver stays on 127.0.0.1 and asks nothing of the network, so a run neither joins a game someone
else is hosting nor shows up in theirs. Any other scripted run that opens the network screen should set it too.

### Trying it on one Mac

`tools/try_online_local.sh` opens two game windows, a host and a guest, that talk over UDP on localhost. Nothing needs a second computer.

1. Run it from the folder that holds `original/` (the game's data) and `mods/`: `tools/try_online_local.sh /path/to/tnfs`, or `./tnfs` / `build/release/tnfs` found by itself.
   It makes `user/` (the host's player folder) and `user-guest/` (the guest's) there and writes nothing else. The host listens on UDP 9495, the guest on 9497.
   Both windows run for at most two hours (`timeout -k`); closing one window, or Ctrl-C in the terminal, closes the other.
2. In the first window (the host): Game Mode, **Multiplayer**, your name, then **Host a race**. In Control
   Central choose the track, race type and settings you want (weather, reverse, difficulty and the car colours are the host's), and wait there.
3. In the second window (the guest): Game Mode, **Multiplayer**, a name, **Join a race**, and in the box of games pick the host's race. The host's Control Central then lists the guest,
   and the host starts the race with the button at the bottom left.
4. In the race, look for:
   - the host's weather (rain, fog) and the circuit's direction on both windows, whatever the guest has in its own settings;
   - the same colour on each car in both windows (a car's paint is the same in every slot), and the guest's own paint where it chose one;
   - the same result table when the race ends.
5. `user/logs/spirited-drive.log` and `user-guest/logs/spirited-drive.log` are the logs. A guest's log says `session rules: ... weather 2 reverse 1 ...` when it got the host's rules.

`DRY_RUN=1 tools/try_online_local.sh` only prints the two commands.

## Advanced: connecting by address

For a LAN game that does not show up in the list. To give the game options, start it from a terminal:

```sh
"/Applications/Spirited Drive.app/Contents/MacOS/tnfs" [--net-port N] [--net-host IP:PORT]...   # the macOS app
./build/native/tnfs [--net-port N] [--net-host IP:PORT]...                                      # a build of your own
```

On Windows, add the options to a shortcut's target, or run them from the game's folder: `"Spirited Drive.exe" --net-host IP:PORT`.

- `--net-port N`: the UDP port this machine uses, 9495 by default (a hosted race uses the **PORT** of the Host a race screen for its type); given, it is the port of every game.
- `--net-host IP:PORT`: also look for games at this address, besides the LAN (up to 8). `IP:PORT#KEY` joins an encrypted
  game (see [Over the internet](#over-the-internet)).
- `--net-key KEY|new`: host an encrypted game with this key, or with a new one printed on the terminal.

The Join screen's **HOST IP** and **PORT** are kept for good; `--net-host` is for a run.

Start the joiner with the host's address, then join from the list.

### Over the internet

> **Experimental and very beta. You play at your own risk.**
> Play only with people you trust, and close the forwarded port when you have finished.

An internet race is always encrypted with an invitation key: only players who have the key can join, or even get an
answer from the host. There is no server to find races: the host sends the joiners an invitation, and the host's router
must let them in. (LAN races, and `--net-host IP:PORT` without a key, are not encrypted.)

#### Hosting

1. Open the port on your router (see [below](#opening-the-port-on-the-hosts-router)). You do this once.
2. Multiplayer, **Host a race**, and **Internet** when the game asks where the race is played. The race opens on UDP
   port 9496 (LAN races use 9495), with a new key. To use another port, type it under **Internet** (1024 to 65535)
   before choosing it: the game keeps it for the next race.
3. The game shows the invitation (port and key) and copies it to the clipboard. Send it to the joiners by a private
   channel, with your public IP address.
4. To see it again, choose **INVITE...** in Control Central. It is in the last free player box, or beside the title
   when all 8 places are taken.

The key lasts while you host. Going back to the main menu or quitting forgets it, and the next time you host on the
internet the key is a new one.

#### Joining

1. The host starts the game with `--net-key new`. The game prints the key on the terminal, for example
   `Invite key for this game: K7QM-2FXD-9RTA-HC4P`. (`--net-key K7QM-2FXD-9RTA-HC4P` reuses a key you already have.)
   Start it from a terminal (on Windows, a Command Prompt): a game started from its icon has no terminal to print to.
2. The host sends each joiner, by any private channel, the line `HOST_PUBLIC_IP:PORT#KEY`, for example
   `203.0.113.7:9495#K7QM-2FXD-9RTA-HC4P`.
3. Each joiner opens **Join a race** and pastes the whole line `HOST_PUBLIC_IP:PORT#KEY` into any field: the screen
   switches to **INTERNET** and fills the IP, the port and the key. Then **CONNECT**. The key is not written to disk,
   and it is wiped from memory when the joiner leaves the Multiplayer screens. (`--net-host HOST_PUBLIC_IP:PORT#KEY`
   does the same from the command line.)

- The key is never written to disk or to the log. Upper or lower case and the dashes do not matter.
- A host with a key does not show up in LAN lists, and talks to no one without the key.
- A joiner with a keyed address talks only to that host: no LAN games and no plain hosting in that run.
- A wrong key joins nothing: the host does not answer.
- On a shared computer, other users can see a key given on the command line (in the list of running programs). Joiners
  should use **Join a race** instead, and hosts **Host a race** with **INTERNET**.
- Someone on the way can still drop or delay your packets, or make a joiner wait, but cannot read them, change them or
  join.
- A new key for every game is best: a key someone else has seen lets them join until you change it.
- **Host a race** with **INTERNET** makes a new key for each race, and the key ends when the race does. The game puts the
  invitation (port and key) on the clipboard, and it stays there after the game closes. A clipboard history, such as
  Windows' (and its sync between devices, when turned on), can keep it longer. Copy something else over it if that
  matters to you.
1. Multiplayer, **Join a race** (or **Watch a race**), connection type **INTERNET**.
2. Fill in **HOST IP**, **PORT** (9496 unless the host says otherwise) and **KEY**. Pasting a whole line
   `IP:PORT#KEY` into any field fills all three.
3. Choose **CONNECT**.

The key is never written to disk, and only its last 4 characters are shown. Type or paste it in this screen, not on a
command line: on a shared computer, other users can see a command line.

#### Opening the port on the host's router

Joiners do not need to change anything on their routers. The host does this once, and undoes it after playing:

1. Find the host computer's local address (it usually starts with `192.168.` or `10.`):
   - Windows: Settings, Network & internet, your connection (Wi-Fi or Ethernet), Properties: **IPv4 address**.
   - macOS: System Settings, Wi-Fi (or Network), Details on your network: **IP address**.
   - Linux: `ip -4 addr` in a terminal.
2. Open the router's page in a browser (often `http://192.168.1.1` or `http://192.168.0.1`). The address and the
   password are usually on a sticker on the router.
3. Find the section called **Port Forwarding**, **Virtual Server**, **NAT** or **Applications**, and add a rule:
   - Protocol: **UDP**
   - External (public) port: **9496**
   - Internal port: **9496**
   - Internal (local) address: the host computer's address from step 1.
4. Let the game through the host's firewall. On Windows, allow Spirited Drive when the firewall asks (Private and
   Public networks). If it was refused, allow it in Windows Security, Firewall & network protection, Allow an app
   through firewall. On macOS, allow incoming connections when asked.
5. Find your public IP address: the router's status page shows it (WAN or Internet address), or search the web for
   "what is my IP". Send it to the joiners with the invitation.

If you changed the port under **Internet**, forward that port instead of 9496, and send it in the invitation. (The
advanced option `--net-port N` sets the port of every race of that run.)

When you have finished, delete the rule on the router.

#### If nobody can join

- Check the rule: UDP (not TCP only), the race's port (9496 unless you changed it), and the host computer's current local address. That address can change
  after a restart; many routers can reserve one address for a computer (often called a "DHCP reservation").
- Some internet providers share one public address between many customers (CGNAT), and then a forwarded port does not
  reach you. This is the case if the public IP on the router's status page differs from the one the web shows, or if it
  starts with `100.64` to `100.127`. Ask your provider for a public IP address, or let a joiner whose router can forward
  the port host.
- A joiner with a wrong key, or the wrong address or port, sees no race: the host does not answer anyone without the
  key. Check the invitation.
- `spirited-drive.log` (Customize Game, page 3, Open the log folder) says on the host whether its port opened, and on
  both sides what was sent and heard (lines starting `net:`).

#### About the key

- The key is never written to disk or to the log. Upper or lower case and the dashes do not matter.
- A host with a key does not show up in LAN lists.
- Someone on the way can drop or delay your packets, or make a joiner wait, but cannot read them, change them or join.
- The invitation stays on the clipboard after the game closes, and a clipboard history (such as Windows', and its sync
  between devices when turned on) can keep it longer. Copy something else over it if that matters to you.
- Command line: `--net-key new` makes one new key, printed on the terminal, for every race of that run, and
  `--net-key KEY` uses that key instead. The menu then shows no invitation and no **INVITE...**. On a shared computer,
  other users can see a key given on the command line.

# The catalogue's index

The catalogue is a list of mods to download. It is two files: `index.txt`, the list, and `index.sig`, its signature. This page is their format; the game's reader is `core/catalogue/`.

## `index.txt`

A UTF-8 text file of up to 1 MB. Each line is `key=value` (spaces round both are trimmed; CR LF or LF), blank, a comment starting with `#`, or the opening of a section.

The header comes first:

| Key | Value |
|---|---|
| `format` | `1`, the format of this page |
| `serial` | a whole number from 1, one more at each publish; a reader that has seen a higher one refuses the file |
| `date` | the day of the publish, `YYYY-MM-DD` |

Then one `[entry]` section per mod, up to 2000, each `id` once:

| Key | Value |
|---|---|
| `id`, `name`, `version`, `author` | as in the zip's `mod.ini` ([mod format](mod-format.md)), with its limits |
| `type` | `tweak`, `car`, `track`, `edition` or `tournament` |
| `format` | the zip's `format=`, 1 when not given. A game that reads less says the mod needs a newer one |
| `licence` | the licence's identifier, up to 32 of `A-Z a-z 0-9 . _ - +`. The catalogue takes `CC0-1.0`, `CC-BY-4.0`, `CC-BY-SA-4.0` and `GPL-3.0-or-later`, and `LicenseRef-third-party` for somebody else's content that came with no licence: the Manager and Studio show it as "no licence from its owner", and such a mod is taken down when its owner asks |
| `description` | optional, up to 400 bytes |
| `requires_cd` | optional, `yes` or `no` (when not given): whether installing needs the files of the original CD |
| `url` | the zip's download |
| `size` | the zip's bytes, from 1 to 256 MB |
| `sha256` | the zip's SHA-256, 64 lower-case hex digits |
| `thumb_url`, `thumb_size`, `thumb_sha256` | optional, all three or none: a picture of up to 256 KB |

And one `[withdrawn]` section per piece taken down, up to 500:

| Key | Value |
|---|---|
| `id` | the mod's |
| `sha256` | of the zip taken down |
| `reason` | why, up to 200 bytes |

The Manager does not have the catalogue's address built in: it asks our API (`GET /spirited-drive/v1/catalogue`, answered `{"url":"..."}`, with nothing about the player in the request) when the catalogue is opened. The address must be exactly `https://github.com/<owner>/<repository>/releases/download/`. The one the last good index came from is kept as `catalogue.address` in the player folder and serves while the API does not answer. The signature, not the address, is what makes the index trusted.

A URL is up to 200 characters, starts with that address and then holds exactly `<release tag>/<file name>`, each of `A-Z a-z 0-9 . _ -` and neither `.` nor `..`.

A value holds no control character and no bidirectional mark. A key the reader does not know is left for a later version. A key given twice, an unknown section or a bad value refuses the whole file.

```
format=1
serial=7
date=2027-01-05

[entry]
id=coastal-plus
name=Coastal Plus
type=track
version=1.0
format=2
author=BytesNRust
licence=CC-BY-4.0
description=The coast road, longer.
requires_cd=yes
url=https://github.com/BytesNRust/spirited-drive-catalogue/releases/download/coastal-plus-1.0/coastal-plus-1.0.zip
size=1234567
sha256=abababababababababababababababababababababababababababababababab
```

## Making `index.txt`

`tools/catalogue_index.c` (built with the game, target `catalogue_index`) writes it from a folder of zips:

```
catalogue_index FOLDER https://github.com/<owner>/<repository>/releases/download/ --previous index.txt --out index.txt --thumbs thumbs
```

Each entry's fields come from the zip's `mod.ini`, its `size` and `sha256` from the file, and its `url` is `<address><id>-<version>/<file name>`: publish each zip in the release of that tag. `--previous` gives the next `serial` and keeps the `[withdrawn]` sections (leave it out for the first index; add a new withdrawal by hand, before signing). A zip with no `author=` or no licence the catalogue takes, or one the game would refuse, is named and nothing is written. An `edition` or a `tournament` is listed only with `--editions`: a game that does not know the two types refuses the whole index for one such entry, so publish one only when the released games read them. A need of its `needs=` that the index does not list is named. The Manager installs what it needs from the same catalogue, and nothing when one is not there. With `--thumbs DIR` (a folder that is there), each piece's picture is written as `DIR/<id>-<version>.png` and listed: publish it in the same release as the zip. The picture is the zip's `card.png`, else its `preview.png`, as a PNG of up to 256 KB and 512 pixels each way; New car's generic card and a photo from the CD are not used. A piece with neither has no thumbnail keys.

### From a Studio workspace

`tools/catalogue_collect.py` makes the next index from the pieces of a workspace, without moving zips by hand:

```
tools/catalogue_collect.py WORKSPACE --out FOLDER [--zip --cd CDFOLDER]
```

`--editions FOLDER` adds the edition and tournament zips of `FOLDER` (the `exports/` of the player folder, where the Manager's "Make a mod..." writes them). From each car, track and tweak it takes the newest zip made to share (`<id>-<version>.zip` in the piece's `build`), asks the game whether it would install it (`--check-mod --no-cd`) and writes `FOLDER/index.txt`, with the zips it lists in `FOLDER/zips` and the next `serial`. A piece that is not ready is named with the reason and the rest go on; a zip that holds a path of this computer is left out. `--zip` makes the missing zips with Studio and no window. `FOLDER` cannot be inside the game's repository, and nothing is signed or uploaded. This index lists only what was ready this time: it is for trying things, not the one to publish.

### Publishing

```
tools/catalogue_collect.py WORKSPACE --out FOLDER --for-publishing ID...
tools/catalogue_collect.py --out FOLDER --withdraw ID "reason"
sh tools/catalogue_sign.sh KEY.pem FOLDER
```

With these, `FOLDER` keeps what is published, and it has to be the same one every time: `published/` (the zips, named `<id>-<version>.zip`), `releases.txt` (every release asked for) and `index.txt`. Every index lists everything in `published/`, not only the pieces named this time. A piece with the same id and version as a release and other content is refused: raise its version. `--withdraw` takes a piece out and adds its `[withdrawn]` section. `publish.txt` has the steps: sign, one release for each zip, and the `index` release last. Each time, `FOLDER/emergency/index.txt` is made too: no pieces, the withdrawals, one `serial` ahead of the index. `catalogue_sign.sh` signs both; keep that pair and upload it to the `index` release only to empty the catalogue at once (the next publish has the same serial, which readers accept). `catalogue_sign.sh` runs the three signing commands below, only with a key the game has built in, and checks the result; it needs an OpenSSL with Ed25519 (macOS's own has none) and looks for one itself; `OPENSSL=/path` says which.

## How the Manager reads it

The index and its signature are the files `index.txt` and `index.sig` of the catalogue's release `index`. The Manager downloads them with the
system's `curl` (https only, redirects included, with a size and a time cap), checks the signature, then the format and the `serial`, and keeps the
pair as `catalogue.cache` in the player folder, so the catalogue can be shown with no network. The serial refused below is that cached file's.
Each zip or thumbnail is downloaded to `mods/.downloads/` and must have the entry's `size` and `sha256`, or it is deleted.

The `sha256` of each mod installed from the catalogue is kept in `catalogue.installed` in the player folder. While that version stays installed:
an entry of the same id with another `sha256` is offered as an update, and a `[withdrawn]` section with the same id and `sha256` shows its reason
and an Uninstall button. Nothing is removed on its own. A mod installed by hand is matched to neither.

## `index.sig`

76 bytes:

| Bytes | What |
|---|---|
| 4 | `SDS1` |
| 8 | the key id: the first 8 bytes of the SHA-256 of the raw 32-byte public key |
| 64 | the Ed25519 signature (RFC 8032, SHA-512) of the exact bytes of `index.txt` |

The public keys are built into the program: the active one and a spare kept offline. A file whose signature does not check is not read.

To sign with an Ed25519 key in `key.pem`:

```
openssl pkey -in key.pem -pubout -outform DER | tail -c 32 > key.pub
openssl pkeyutl -sign -rawin -inkey key.pem -in index.txt -out raw.sig
{ printf SDS1; openssl dgst -sha256 -binary key.pub | head -c 8; cat raw.sig; } > index.sig
```

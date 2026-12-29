# The format of a mod's zip

A mod's zip says which format it is written in with `format=N` in its `mod.ini`. Without the line it is format 1. The game reads the formats from 1 up to its own; a newer one is refused with `This mod uses format N; this game reads up to M. Update the game.` A game older than the `format=` line refuses a format 2 zip by the kind of its new files.

    tnfs --mods-format          the lowest and highest format this game reads, on one line: "1 2"

**This game reads formats 1 and 2.** The Studio writes format 2 for the zip of a kit car or a whole track (Deliver > Zip, `build/<id>-<version>.zip`) and format 1 for the rest.

## What the Studio's zips hold

| Zip | Format | Holds | To share? |
|-----|--------|-------|-----------|
| `build/<id>-<version>.zip`, a kit car's or a whole track's (Deliver > Zip) | 2 | `mod.ini` (with `format=2`, the version and `notes=`), the files you made, `files.ini`, and a patch under `patches/` for each CD file you changed. No file of the CD | yes |
| `build/<id>.zip`, the same kit's (written beside it, for Install and Drive) | 1 | the whole car or track, with the files built from your CD's | no: it holds the CD's bytes |
| another track's or a tweak's `build/<id>.zip` | 1 | what the mod installs, as it is | only if every file in it is your own work |

Before writing a kit's zip, the Studio shows what it will hold, one line per file of the mod:

| From | What the zip carries for that file |
|------|------------------------------------|
| Yours | the file itself |
| The CD's ..., as it is | a `cd` line in `files.ini`: the CD file's name and hash |
| The CD's ..., changed | a `patch` line in `files.ini` and the patch: only the differences |
| ... is not on the CD | nothing: no zip is written until Settings > Sources points at a CD that has the file |

The CD file a car's file is set against is the one of the car the kit was started from (`studio/origin.ini`; a kit without it goes by `sound_from`). A whole track's file is set against the same stage's file of the track it was made from; the port's light, places and masks go in the zip as they are. When two folders hold a changed file of the same name, the patch takes the folder into its name.

## Editions and tournaments

A mod of `type=edition` or `type=tournament` carries no game file: its zip is `mod.ini`, `edition.ini` (the file of `editions/<id>.ini`) or `tournament.ini` (that of `tournaments/<id>.ini`), and optionally `preview.png` and a README or LICENSE. Its card names the mods it is made of, `needs=<id>,<id>`: every car, track and tweak of the recipe that is not the game's own must be there. `made_with=<id>@<version>,...` records the versions they had; it is information only.

This version of the game checks such a zip but does not install it. The catalogue's index lists it only when asked to ([catalogue.md](catalogue.md)).

## Format 1

A zip of the files the mod installs, with `mod.ini` at its root (or in the one folder that holds everything). What it may carry, by kind, and how it is installed are in [modding.md](../modding.md).

## Format 2

Format 2 lets a mod that starts from files of the CD leave the CD's bytes out of its zip: the player's own copy of the CD gives them at install. It is format 1 plus:

* `format=2` in `mod.ini`;
* `files.ini` at the zip's root;
* patch files under `patches/`.

Files that are the mod's own are in the zip as in format 1 and are not listed in `files.ini`. The installer makes each listed file first, then checks the whole mod as it checks a format 1 one: the same kinds, rules and limits (the mod with its files made is at most 256 MB).

### files.ini

One line per file the installed mod must hold that the zip does not carry as such. Lines as `mod.ini`'s: blank lines and lines starting with `#` are left out, CR LF or LF.

    <target> = cd <CD path> <sha256>
    <target> = patch patches/<name>.sdp <CD path> <base sha256>

* `cd`: the CD's file as it is. `<sha256>` is its hash.
* `patch`: the CD's file with the patch applied. `<base sha256>` is the hash of the CD's file.
* `<target>` is the path in the installed mod, under the same rules as a zip entry's name. A target is listed once and is not also in the zip.
* `<CD path>` is relative to the CD's root, with `/`, never absolute and with no `..`.
* Paths hold no spaces. Hashes are 64 lower-case hex digits.

The CD is the copy the game itself runs on (`--data DIR` names another). A CD that lacks a named file, or whose file has another hash, refuses the whole mod and names the file.

### Patch files (.sdp)

Numbers are unsigned 32 bits, little-endian.

| Field | Bytes |
|-------|-------|
| magic `SDP1` | 4 |
| base size | 4 |
| base SHA-256 | 32 |
| target size | 4 |
| target SHA-256 | 32 |
| operations | the rest |

Each operation starts with one byte:

| Byte | Operation |
|------|-----------|
| `1` | COPY: offset (4), length (4): that many bytes of the base, from that offset |
| `2` | ADD: length (4), then that many bytes, as they are |
| `0` | END: the last byte of the file |

The operations write the target from its start, in order. A patch is refused when its base is not of the size and hash it names, when the target size is over the limit of a zip entry (64 MB), when an operation has no length, reads outside the base or writes past the target size, when it ends before END or goes on after it, and when what it wrote is not of the target's size and hash.

### Checking with no CD

`tnfs --check-mod --no-cd FILE.zip` is what the catalogue runs on a submitted zip, on a machine without the CD. It checks everything that needs no byte of the CD against a table of the CD's file names, sizes and SHA-256 built into the game (`core/formats/cd_files.c`, written by `tools/gen_cd_files.py`):

* every `cd` or `patch` line names a file of that table with its hash, and a target the mod's kind of piece may carry;
* every patch is well formed, names that file's size and hash as its base and makes a file within the limit; a file under `patches/` that no line names is refused;
* the zip's own files pass the checks of the install.

It prints `ok-no-cd <id> <version> <type> <format> <n>`, `n` being the files the mod takes from the CD. When `n` is not 0 the check of the whole mod, as `--check-mod` makes it with a CD, is still to come: a car or a track is only checked once its files are made. A format 1 zip gets the whole check.

### The mod's notes

`notes=` in `mod.ini`, one line of text: what is new in this version.

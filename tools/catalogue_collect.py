#!/usr/bin/env python3
"""The mod catalogue's next index from a Studio workspace.

    tools/catalogue_collect.py WORKSPACE --out FOLDER

From every piece of the workspace it takes the newest zip made to share (Deliver), asks the game whether it would install it and makes
FOLDER/index.txt with the next serial, its zips copied into FOLDER/zips and their pictures into FOLDER/thumbs. Pieces that are not ready are listed with the reason and do not stop
the rest. A zip that holds a path of this computer is left out. Nothing is signed or uploaded.

    tools/catalogue_collect.py WORKSPACE --out FOLDER --for-publishing ID...
    tools/catalogue_collect.py --out FOLDER --withdraw ID "reason"

FOLDER then keeps what is published: published/ (the zips, by their release's name), releases.txt (every release ever made), index.txt
(unsigned) and publish.txt (the steps to sign and upload). Every index lists all of published/, not only the pieces named this time.

    --zip          a piece with no zip to share gets one from Studio first, with no window
    --build DIR    where tnfs, catalogue_index and tnfs-track-editor are (default: build/release here)
    --cd DIR       the CD's files, which Studio needs to make a zip (default: Studio's own setting)

Standard library only; macOS and Linux."""
import argparse
import hashlib
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
import zipfile

PREFIX = "https://github.com/spirited-drive-garage/spirited-drive-catalogue/releases/download/"
REPOSITORY = os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
KINDS = ("cars", "tracks", "tweaks")
RECIPES = ("edition", "tournament")
REASONS = {"mod.ini has no author=": "no author", "mod.ini has no licence= the catalogue takes": "no licence"}
TEXT = (".ini", ".txt", ".json", ".md", ".cfg")
ZIP_STEPS = "patience:30,zip-ask,zip-write,patience:10"


class Refused(Exception):
    pass


def in_game_repository(path):
    """The game's repository holds no third-party content: this checkout or any other"""
    path = os.path.realpath(path)
    while True:
        if path == REPOSITORY or os.path.isfile(os.path.join(path, "tools", "catalogue_collect.py")):
            return True
        parent = os.path.dirname(path)
        if parent == path:
            return False
        path = parent


def last_line(text):
    lines = [l.strip() for l in text.splitlines() if l.strip()]
    return lines[-1] if lines else "no reason given"


def pieces(workspace):
    for kind in KINDS:
        folder = os.path.join(workspace, kind)
        for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
            if not name.startswith(".") and os.path.isdir(os.path.join(folder, name)):
                yield kind + "/" + name, os.path.join(folder, name)


def packed_name(piece):
    """The zip to share that Studio last recorded for the piece; "" with none"""
    try:
        with open(os.path.join(piece, "studio", "check.ini"), encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith("packed="):
                    return os.path.basename(line[7:].strip())
    except OSError:
        pass
    return ""


def newest_zip(piece):
    """The newest zip made to share: <id>-<version>.zip, or the one Studio recorded. <id>.zip alone is the package of Install, for this
    computer only, which may hold files of the CD."""
    build, ident = os.path.join(piece, "build"), os.path.basename(piece)
    names = os.listdir(build) if os.path.isdir(build) else []
    packed = packed_name(piece)
    shared = [os.path.join(build, n) for n in names if n.endswith(".zip") and (n.startswith(ident + "-") or n == packed)]
    return max((p for p in shared if os.path.isfile(p)), key=os.path.getmtime, default=None)


def local_marks(workspace):
    """What only a file made on this computer holds"""
    marks = {os.path.expanduser("~"), os.path.realpath(workspace), os.path.abspath(workspace)}
    marks = {m for m in marks if len(m) > 3}
    marks |= {"/Users/", "C:\\Users\\"}
    return marks


def leak(path, marks):
    """The first member of the zip that holds a path of this computer; "" with none"""
    encoded = [m.encode() for m in marks] + [m.replace("\\", "/").encode() for m in marks if "\\" in m]
    try:
        with zipfile.ZipFile(path) as z:
            if any(m in z.comment for m in encoded):
                return "the zip's comment"
            for info in z.infolist():
                if any(m in info.comment or m in info.extra for m in encoded):
                    return info.filename
                if any(m.encode() in info.filename.encode() for m in marks):
                    return info.filename
                data = z.read(info)
                # a picture or a sound may hold any bytes: only this computer's own folders are looked for there
                text = info.filename.lower().endswith(TEXT)
                if any(m in data for m in (encoded if text else [e for e in encoded if len(e) > 9])):
                    return info.filename
    except (OSError, zipfile.BadZipFile, RuntimeError):
        return ""   # the game's own check says what is wrong with it
    return ""


class Tools:
    def __init__(self, a, work):
        def program(given, name):
            path = given or os.path.join(a.build, name)
            if not os.access(path, os.X_OK):
                raise Refused("%s: not there; build the game first, or say where it is with --build" % path)
            return path
        self.tnfs = program(a.tnfs, "tnfs")
        self.index_tool = program(a.index_tool, "catalogue_index")
        self.studio = program(a.studio, "tnfs-track-editor") if a.zip else None
        self.cd = a.cd
        self.player = os.path.join(work, "player")   # an empty player folder: the person's own is not touched

    def index(self, folder, out, previous=None, thumbs=None):
        """`thumbs`: a folder for the pieces' pictures; without one the index lists none"""
        args = [self.index_tool, folder, PREFIX, "--out", out, "--editions"] + (["--previous", previous] if previous else []) + (["--thumbs", thumbs] if thumbs else [])
        return subprocess.run(args, capture_output=True, text=True, errors="replace")

    def make_zip(self, piece):
        """Studio's Deliver > Zip with no window; "" when it ran"""
        env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", TNFS_NO_SEND="1")
        args = [self.studio, piece, "--user", self.player, "--port-data", os.path.join(REPOSITORY, "data"), "--frames", "6", "--steps", ZIP_STEPS] + (["--cd", self.cd] if self.cd else [])
        try:
            p = subprocess.run(args, capture_output=True, text=True, errors="replace", env=env, timeout=600)
        except subprocess.TimeoutExpired:
            return "Studio took more than 600 s"
        said = [l for l in (p.stdout + p.stderr).splitlines() if l.startswith("zip")]
        return "" if p.returncode == 0 else (said[-1] if said else last_line(p.stderr))

    def why_not(self, folder, name):
        """Why the zip, alone in `folder`, cannot be listed; "" when it can. And the id and version the index gives it."""
        out = folder + ".txt"
        p = self.index(folder, out, thumbs=folder)   # so that a picture it will not show is said
        if p.returncode != 0:
            why = last_line(p.stderr)
            if why.startswith(name + ": "):
                why = why[len(name) + 2:]
            return REASONS.get(why, why), None
        env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", TNFS_NO_SEND="1")
        c = subprocess.run([self.tnfs, "--user", self.player, "--check-mod", "--no-cd", os.path.join(folder, name)], capture_output=True, text=True,
                           errors="replace", env=env)
        if c.returncode != 0:
            why = last_line(c.stderr)
            return why[6:] if why.startswith("tnfs: ") else why, None
        with open(out, encoding="utf-8") as f:
            entry = dict(line.split("=", 1) for line in f.read().split("[entry]\n", 1)[1].splitlines() if "=" in line)
        for line in p.stderr.splitlines():
            if line.startswith("warning: "):
                print(line)
        return "", entry


def exported(folder):
    """The zips the Manager's "Make a mod..." wrote, in the folder given with --editions"""
    for name in sorted(os.listdir(folder)):
        if name.endswith(".zip") and not name.startswith("."):
            yield "editions/" + name, os.path.join(folder, name)


def collect(workspace, tools, work, editions=None):
    """The zips that can be listed, copied into work/zips, and {id: (file, version)}; every piece is said, listed or not"""
    zips = os.path.join(work, "zips")
    os.makedirs(zips)
    marks = local_marks(workspace)
    taken = {}
    ready = {}
    left = []
    every = [(label, piece, None) for label, piece in pieces(workspace)]
    every += [(label, None, path) for label, path in exported(editions)] if editions else []
    for number, (label, piece, made) in enumerate(every):
        source = made or newest_zip(piece)
        why = ""
        if source is None and tools.studio:
            why = tools.make_zip(piece)
            source = newest_zip(piece)
        if source is None:
            left.append((label, "no zip" + (" (%s)" % why if why else "")))
            continue
        name = os.path.basename(source)
        alone = os.path.join(work, "piece%d" % number)
        os.makedirs(alone)
        copy = shutil.copy2(source, alone)   # what is checked is what is kept, whatever Studio writes meanwhile
        member = leak(copy, marks)
        why, found = ("it holds a path of this computer, in %s" % member, None) if member else tools.why_not(alone, name)
        if not why and made is None and found["type"] in RECIPES:
            why = "an edition or a tournament is listed only from --editions"
        if not why:
            if found["id"] in taken:
                why = "%s has the same id, %s" % (taken[found["id"]], found["id"])
            elif os.path.exists(os.path.join(zips, name)):
                why = "another piece's zip is called %s too" % name
        if why:
            left.append((label, why))
        else:
            taken[found["id"]] = label
            ready[found["id"]] = (os.path.join(zips, name), found["version"])
            os.replace(copy, os.path.join(zips, name))
            print("listed: %s %s" % (found["id"], found["version"]))
        shutil.rmtree(alone)
    for label, why in left:
        print("not ready: %s: %s" % (label, why))
    return zips, ready


def say_needs(p):
    """The needs no entry of the index just made answers: said, so the piece can be published too"""
    for line in p.stderr.splitlines():
        if line.startswith("needs: "):
            print(line)


def not_ours(out):
    """What FOLDER/zips and FOLDER/thumbs hold that no index of ours lists: they are replaced whole, so nothing else may be in them"""
    try:
        with open(os.path.join(out, "index.txt"), encoding="utf-8") as f:
            listed = [l.strip().split("=", 1) for l in f if l.startswith(("url=" + PREFIX, "thumb_url=" + PREFIX))]
    except OSError:
        listed = []
    found = []
    for folder, key in (("zips", "url"), ("thumbs", "thumb_url")):
        kept = os.path.join(out, folder)
        if os.path.exists(kept):
            ours = {value.rsplit("/", 1)[1] for k, value in listed if k == key}
            found += [folder + "/" + n for n in sorted(set(os.listdir(kept)) - ours - {".DS_Store"})] if os.path.isdir(kept) else [folder]
    return found


def prepare(a, out, work):
    if not_ours(out):
        raise Refused("%s holds %s, which this tool did not put there: give another folder" % (out, ", ".join(not_ours(out)[:3])))
    tools = Tools(a, work)
    last = os.path.join(out, "index.txt")
    previous = last if os.path.exists(last) else None
    zips = collect(a.workspace, tools, work, a.editions)[0]
    index, thumbs = os.path.join(work, "index.txt"), os.path.join(work, "thumbs")
    os.makedirs(thumbs)
    p = tools.index(zips, index, previous, thumbs)
    if p.returncode != 0:
        raise Refused("the index could not be made: " + last_line(p.stderr))
    say_needs(p)
    for made, name in ((zips, "zips"), (thumbs, "thumbs")):
        kept = os.path.join(out, name)
        shutil.rmtree(kept, ignore_errors=True)
        os.replace(made, kept)
    os.replace(index, last)   # last: a run cut short leaves the old index, and its serial


def digest(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def releases(out):
    """{release's name: sha256 of its zip} of every release ever asked for: a release is never made twice with other content"""
    try:
        with open(os.path.join(out, "releases.txt"), encoding="utf-8") as f:
            return dict(line.split() for line in f if line.strip())
    except OSError:
        return {}


def published(tools, out, work):
    """{file name in published/: the id it holds}, as the game reads each zip (catalogue_index on the folder): one reader, not two"""
    kept, listing = os.path.join(out, "published"), os.path.join(work, "published.txt")
    if not os.path.isdir(kept):
        return {}
    p = tools.index(kept, listing)
    if p.returncode != 0:
        raise Refused("published/ cannot be read: " + last_line(p.stderr))
    held = {}
    with open(listing, encoding="utf-8") as f:
        for block in f.read().split("[entry]\n")[1:]:
            entry = dict(line.split("=", 1) for line in block.splitlines() if "=" in line)
            held[entry["url"].rsplit("/", 1)[1]] = entry["id"]
    return held


def emergency_index(tools, work, index):
    """The index with no piece, one serial ahead of `index` and with its withdrawals, made in the work folder: to sign now and keep as
    emergency/index.txt; publishing it empties the catalogue"""
    none, made = os.path.join(work, "none"), os.path.join(work, "emergency.txt")
    os.makedirs(none, exist_ok=True)
    p = tools.index(none, made, index)
    if p.returncode != 0:
        raise Refused("the emergency index could not be made: " + last_line(p.stderr))
    return made


def next_index(tools, out, work, staged, withdrawn=None):
    """The index of the staged zips, with the last one's serial and withdrawals; then the folder takes them both"""
    last = os.path.join(out, "index.txt")
    previous = None
    if os.path.exists(last):
        previous = os.path.join(work, "previous.txt")
        shutil.copyfile(last, previous)
        if withdrawn:
            with open(previous, "a", encoding="utf-8") as f:
                f.write("\n[withdrawn]\nid=%s\nsha256=%s\nreason=%s\n" % withdrawn)
    index, thumbs = os.path.join(work, "index.txt"), os.path.join(work, "thumbs")
    os.makedirs(thumbs)
    p = tools.index(staged, index, previous, thumbs)
    if p.returncode != 0:
        raise Refused("the index could not be made: " + last_line(p.stderr))
    say_needs(p)
    emergency = emergency_index(tools, work, index)   # both indexes are made before the folder is touched
    kept, was = os.path.join(out, "published"), os.path.join(work, "was")
    if os.path.isdir(kept):
        os.replace(kept, was)
    try:
        os.replace(staged, kept)
        shown = os.path.join(out, "thumbs")   # a release's picture comes from its zip: a failure below leaves nothing to undo here
        shutil.rmtree(shown, ignore_errors=True)
        os.replace(thumbs, shown)
        spare = os.path.join(out, "emergency")
        os.makedirs(spare, exist_ok=True)
        for signature in (os.path.join(spare, "index.sig"), os.path.join(out, "index.sig")):
            if os.path.exists(signature):
                os.remove(signature)   # it signs the index that is going
        os.replace(emergency, os.path.join(spare, "index.txt"))
        os.replace(index, last)   # the last step that can fail
    except OSError:
        if os.path.isdir(was):   # the published set is not lost with the work folder
            shutil.rmtree(kept, ignore_errors=True)
            os.replace(was, kept)
        raise
    write_sheet(out)


def stage(tools, out, work, without=()):
    """A copy of what is published, less the releases of the ids in `without`"""
    staged, kept = os.path.join(work, "staged"), os.path.join(out, "published")
    os.makedirs(staged)
    for name, ident in published(tools, out, work).items():
        if ident not in without:
            shutil.copy2(os.path.join(kept, name), staged)
    return staged


def publish(a, out, work):
    tools = Tools(a, work)
    zips, ready = collect(a.workspace, tools, work, a.editions)
    missing = [ident for ident in a.for_publishing if ident not in ready]
    if missing:
        raise Refused("not ready to publish: %s (see the reasons above; an id is mod.ini's)" % ", ".join(missing))
    made = releases(out)
    try:
        with open(os.path.join(out, "index.txt"), encoding="utf-8") as f:
            gone = [l[7:] for block in f.read().split("[withdrawn]\n")[1:] for l in block.split("[entry]")[0].splitlines() if l.startswith("sha256=")]
    except OSError:
        gone = []
    staged = stage(tools, out, work, a.for_publishing)
    for ident in a.for_publishing:
        source, version = ready[ident]
        release = "%s-%s" % (ident, version)
        sha = digest(source)
        there = os.path.join(out, "published", release + ".zip")
        if made.get(release, sha) != sha or (os.path.exists(there) and digest(there) != sha):
            raise Refused("%s: there is a release %s with other content: raise the piece's version" % (ident, release))
        if sha in gone:
            raise Refused("%s: that zip was withdrawn: raise the piece's version" % ident)
        made[release] = sha
        shutil.copy2(source, os.path.join(staged, release + ".zip"))
    record = os.path.join(work, "releases.txt")
    with open(record, "w", encoding="utf-8") as f:
        f.writelines("%s %s\n" % item for item in sorted(made.items()))
    os.replace(record, os.path.join(out, "releases.txt"))   # first: a run cut short must not leave a release with no record
    next_index(tools, out, work, staged)


def withdraw(a, out, work):
    ident, reason = a.withdraw[0], a.withdraw[1].strip()
    if not reason or any(ord(c) < 32 for c in reason) or len(reason.encode()) > 200:
        raise Refused("--withdraw: the reason is one line of up to 200 bytes")
    kept = os.path.join(out, "published")
    tools = Tools(a, work)
    listed = [n for n, held in published(tools, out, work).items() if held == ident]
    if not listed:
        raise Refused("--withdraw: %s is not published" % ident)
    next_index(tools, out, work, stage(tools, out, work, [ident]), (ident, digest(os.path.join(kept, listed[0])), reason))


def write_sheet(out):
    """publish.txt: what the owner of the key runs, in order; uploading again skips what is already there"""
    repository = PREFIX.split("github.com/")[1].split("/releases")[0]
    here = os.path.dirname(os.path.realpath(__file__))
    lines = ["# 1. Sign (KEY is the catalogue's private key file; it stays on your computer). It signs emergency/index.txt too: keep that pair, and",
             "#    upload it to the index release only to empty the catalogue at once.",
             "sh %s/catalogue_sign.sh KEY %s" % (shlex.quote(here), shlex.quote(out)), "",
             "# 2. One release for each piece, with the catalogue's account (one already there is left as it is):", "cd %s" % shlex.quote(out)]
    for name in sorted(n for n in os.listdir(os.path.join(out, "published")) if n.endswith(".zip") and not n.startswith(".")):
        tag = shlex.quote(name[:-4])
        lines.append("gh release view %s -R %s >/dev/null 2>&1 || gh release create %s published/%s -R %s --title %s --notes ''"
                     % (tag, repository, tag, shlex.quote(name), repository, tag))
        picture = name[:-4] + ".png"
        if os.path.exists(os.path.join(out, "thumbs", picture)):
            lines.append("gh release upload %s thumbs/%s --clobber -R %s" % (tag, shlex.quote(picture), repository))
    lines += ["", "# 3. Last, the index:",
              "gh release view index -R %s >/dev/null 2>&1 || gh release create index -R %s --title index --notes ''" % (repository, repository),
              "gh release upload index index.txt index.sig --clobber -R %s" % repository, ""]
    with open(os.path.join(out, "publish.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("workspace", nargs="?")
    parser.add_argument("--out", required=True)
    parser.add_argument("--for-publishing", nargs="+", metavar="ID")
    parser.add_argument("--withdraw", nargs=2, metavar=("ID", "REASON"))
    parser.add_argument("--zip", action="store_true")
    parser.add_argument("--editions", metavar="FOLDER", help="also list the edition and tournament zips of FOLDER (the player folder's exports/)")
    parser.add_argument("--build", default=os.path.join(REPOSITORY, "build", "release"))
    parser.add_argument("--cd")
    for name in ("--tnfs", "--index-tool", "--studio"):
        parser.add_argument(name, help="that program, when it is not in the build folder")
    a = parser.parse_args()
    sys.stdout.reconfigure(line_buffering=True, errors="replace")
    try:
        if not a.withdraw and not (a.workspace and any(os.path.isdir(os.path.join(a.workspace, k)) for k in KINDS)):
            raise Refused("%s: not a Studio workspace (no cars, tracks or tweaks folder)" % a.workspace)
        out = os.path.realpath(a.out)
        if in_game_repository(out):
            raise Refused("%s is inside the game's repository: the catalogue's zips never go there" % out)
        if not (a.for_publishing or a.withdraw) and os.path.isdir(os.path.join(out, "published")):
            raise Refused("%s holds what is published: add to it with --for-publishing, or give another folder" % out)
        os.makedirs(out, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=out, prefix="work-") as work:
            (withdraw if a.withdraw else publish if a.for_publishing else prepare)(a, out, work)
    except (Refused, OSError, subprocess.SubprocessError) as e:
        print("catalogue_collect: %s" % e, file=sys.stderr)
        return 1
    print("index: %s (not signed)" % os.path.join(out, "index.txt"))
    if a.for_publishing or a.withdraw:
        print("steps: %s" % os.path.join(out, "publish.txt"))
    return 0


if __name__ == "__main__":
    sys.exit(main())

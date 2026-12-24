#!/usr/bin/env python3
"""The mod catalogue's next index from a Studio workspace.

    tools/catalogue_collect.py WORKSPACE --out FOLDER

From every piece of the workspace it takes the newest zip made to share (Deliver), asks the game whether it would install it and makes
FOLDER/index.txt with the next serial, its zips copied into FOLDER/zips. Pieces that are not ready are listed with the reason and do not stop
the rest. A zip that holds a path of this computer is left out. Nothing is signed or uploaded.

    --zip          a piece with no zip to share gets one from Studio first, with no window
    --build DIR    where tnfs, catalogue_index and tnfs-track-editor are (default: build/release here)
    --cd DIR       the CD's files, which Studio needs to make a zip (default: Studio's own setting)

Standard library only; macOS and Linux."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile

PREFIX = "https://github.com/spirited-drive-garage/spirited-drive-catalogue/releases/download/"
REPOSITORY = os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
KINDS = ("cars", "tracks", "tweaks")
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

    def index(self, folder, out, previous=None):
        args = [self.index_tool, folder, PREFIX, "--out", out] + (["--previous", previous] if previous else [])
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
        p = self.index(folder, out)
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


def collect(workspace, tools, work):
    """The zips that can be listed, copied into work/zips; every piece is said, listed or not"""
    zips = os.path.join(work, "zips")
    os.makedirs(zips)
    marks = local_marks(workspace)
    taken = {}
    left = []
    for number, (label, piece) in enumerate(pieces(workspace)):
        source = newest_zip(piece)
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
        if not why:
            if found["id"] in taken:
                why = "%s has the same id, %s" % (taken[found["id"]], found["id"])
            elif os.path.exists(os.path.join(zips, name)):
                why = "another piece's zip is called %s too" % name
        if why:
            left.append((label, why))
        else:
            taken[found["id"]] = label
            os.replace(copy, os.path.join(zips, name))
            print("listed: %s %s" % (found["id"], found["version"]))
        shutil.rmtree(alone)
    for label, why in left:
        print("not ready: %s: %s" % (label, why))
    return zips


def not_ours(out):
    """What FOLDER/zips holds that no index of ours lists: it is replaced whole, so nothing else may be in it"""
    kept = os.path.join(out, "zips")
    if not os.path.exists(kept):
        return []
    try:
        with open(os.path.join(out, "index.txt"), encoding="utf-8") as f:
            listed = {l.strip().rsplit("/", 1)[1] for l in f if l.startswith("url=" + PREFIX)}
    except OSError:
        listed = set()
    return sorted(set(os.listdir(kept)) - listed - {".DS_Store"}) if os.path.isdir(kept) else ["zips"]


def prepare(a, out, work):
    if not_ours(out):
        raise Refused("%s holds %s, which this tool did not put there: give another folder" % (os.path.join(out, "zips"), ", ".join(not_ours(out)[:3])))
    tools = Tools(a, work)
    last = os.path.join(out, "index.txt")
    previous = last if os.path.exists(last) else None
    zips = collect(a.workspace, tools, work)
    index = os.path.join(work, "index.txt")
    p = tools.index(zips, index, previous)
    if p.returncode != 0:
        raise Refused("the index could not be made: " + last_line(p.stderr))
    kept = os.path.join(out, "zips")
    shutil.rmtree(kept, ignore_errors=True)
    os.replace(zips, kept)
    os.replace(index, last)   # last: a run cut short leaves the old index, and its serial


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("workspace")
    parser.add_argument("--out", required=True)
    parser.add_argument("--zip", action="store_true")
    parser.add_argument("--build", default=os.path.join(REPOSITORY, "build", "release"))
    parser.add_argument("--cd")
    for name in ("--tnfs", "--index-tool", "--studio"):
        parser.add_argument(name, help="that program, when it is not in the build folder")
    a = parser.parse_args()
    sys.stdout.reconfigure(line_buffering=True, errors="replace")
    try:
        if not any(os.path.isdir(os.path.join(a.workspace, k)) for k in KINDS):
            raise Refused("%s: not a Studio workspace (no cars, tracks or tweaks folder)" % a.workspace)
        out = os.path.realpath(a.out)
        if in_game_repository(out):
            raise Refused("%s is inside the game's repository: the catalogue's zips never go there" % out)
        os.makedirs(out, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=out, prefix="work-") as work:
            prepare(a, out, work)
    except (Refused, OSError, subprocess.SubprocessError) as e:
        print("catalogue_collect: %s" % e, file=sys.stderr)
        return 1
    print("index: %s (not signed)" % os.path.join(out, "index.txt"))
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""A car from the catalogue, the whole way a player takes it, headless: made in the Studio (New car, Deliver > Zip: the format 2 zip to share, which
holds nothing of the CD), listed by catalogue_index, signed with a throwaway key and served from 127.0.0.1; installed on the Manager's Catalogue page,
put in an edition and raced by the game; updated, and the new version raced; withdrawn, which removes nothing; uninstalled, and the game still races.

usage: manager_catalogue_drive.py TNFS_LAUNCHER_CATALOGUE CATALOGUE_SIGN CATALOGUE_INDEX TNFS TNFS_TRACK_EDITOR REPOSITORY
Needs the game's files (original/): exit 77 without them. Standard library only. Nothing leaves this machine."""
import functools
import hashlib
import http.server
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import zipfile
import zlib

ADDRESS = "https://github.com/BytesNRust/spirited-drive-catalogue/releases/download/"
failures = []


def check(ok, what, out=""):
    if not ok:
        failures.append(what)
        print("FAIL: " + what + "\n" + out[-3000:], file=sys.stderr)


class Server(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


def write(path, text):
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def set_keys(path, **values):
    kept = [l for l in read(path).splitlines() if l.split("=")[0].strip() not in values]
    write(path, "\n".join(kept + ["%s=%s" % v for v in values.items()]) + "\n")


def repaint(path):
    """the PNG at `path`, its size kept, in one grey"""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    with open(path, "rb") as f:
        width, height = struct.unpack(">II", f.read()[16:24])
    rows = (b"\0" + b"\x80" * 3 * width) * height
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def lines(out, head):
    return [l[len(head):] for l in out.splitlines() if l.startswith(head)]


def main(manager, sign, indexer, game, editor, repo):
    original = os.path.join(repo, "original")
    if not os.path.isfile(os.path.join(original, "SIMDATA", "CARFAMS", "TSUPRA.CFM")):
        print("skip: no game files in " + original)
        return 77
    with tempfile.TemporaryDirectory() as root:
        serve, player, workspace, zips = (os.path.join(root, d) for d in ("serve", "player", "workspace", "zips"))
        for d in (os.path.join(serve, "index"), os.path.join(serve, "api"), player, workspace, zips):
            os.makedirs(d)
        write(os.path.join(serve, "api", "catalogue"), '{"url":"%s"}' % ADDRESS)
        write(os.path.join(player, "port.cfg"), "profile=restomod\n")
        os.symlink(original, os.path.join(player, "gamedata"))   # the player's own copy of the CD, where Easy Setup leaves it
        env = {k: v for k, v in os.environ.items() if k.lower() not in ("http_proxy", "https_proxy", "all_proxy")}
        env.update(SDL_VIDEO_DRIVER="dummy", SDL_RENDER_DRIVER="software", SDL_AUDIO_DRIVER="dummy", TNFS_NO_SEND="1", TNFS_VERBOSE="1")

        def run(args, **more):
            p = subprocess.run(args, env=dict(env, **more), capture_output=True, text=True, errors="replace", timeout=240, cwd=root)
            return p.returncode, p.stdout + p.stderr

        def studio(*args):
            code, out = run([editor, "--workspace", workspace, "--user", os.path.join(root, "studio"), "--cd", original,
                             "--port-data", os.path.join(repo, "data"), "--frames", "10", *args])
            check(code == 0, "Studio ended with %d: %s" % (code, args), out)
            return out

        def publish(version, previous):
            """the kit's zip of `version` published and the next index, signed: the zip's path"""
            out = studio(kit, "--steps", "zip-ask,zip-write")
            name = "car-supra-%s.zip" % version
            made = os.path.join(kit, "build", name)
            if not os.path.isfile(made):
                check(False, "no %s to share" % name, out)
                return None
            for old in os.listdir(zips):
                os.remove(os.path.join(zips, old))
            shutil.copy(made, zips)
            os.makedirs(os.path.join(serve, "car-supra-" + version))
            shutil.copy(made, os.path.join(serve, "car-supra-" + version))
            code, out = run([indexer, zips, ADDRESS, "--out", index] + (["--previous", index] if previous else []))
            check(code == 0, "catalogue_index of %s" % version, out)
            return made

        def signed():
            p = subprocess.run([sign, index, index[:-3] + "sig"], check=True, capture_output=True, text=True)
            return p.stdout.strip()

        def page(name, *clicks):
            args = [manager, "--user", player, "--game", game, "--frames", "3", "--click", name]
            for c in clicks:
                args += ["--click", c]
            code, out = run(args, TNFS_CATALOGUE_BASE=base, TNFS_CATALOGUE_KEY=key, TNFS_STATS_DRYRUN="0.19.0")
            check(code == 0, "the Manager ended with %d (%s %s)" % (code, name, clicks), out)
            return out

        def race(what, car):
            """a race with `car` as the player's: the game's log"""
            log, shot = os.path.join(player, "logs", "spirited-drive.log"), os.path.join(root, what + ".ppm")
            if os.path.exists(log):
                os.remove(log)
            code, out = run([game, "--data", original, "--user", player, "--drive", "CY1", "--car", car, "--node", "60", "--screenshot", shot])
            check(code == 0 and os.path.isfile(shot), "%s: the game did not race (%d)" % (what, code), out)
            return read(log) if os.path.exists(log) else out

        # the author: a car made in the Studio, its card filled in
        studio("--steps", "new-car:0")
        kit = os.path.join(workspace, "cars", "car-supra")
        card = os.path.join(kit, "mod.ini")
        set_keys(card, author="Ann", licence="CC-BY-4.0", version="1.0")
        index = os.path.join(serve, "index", "index.txt")
        first = publish("1.0", False)
        if first is None:
            return 1
        with zipfile.ZipFile(first) as z:
            check(not [n for n in z.namelist() if re.search(r"\.(CFM|PDN|PBS)$", n)], "the shared zip holds a file of the CD: %s" % z.namelist())
        key = signed()
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Server, directory=serve))
        server.daemon_threads = True
        threading.Thread(target=server.serve_forever, daemon=True).start()
        base = "http://127.0.0.1:%d/" % server.server_address[1]

        # install, put it in an edition, race it
        out = page("page_catalogue", "install_car-supra")
        check("Installed" in "".join(lines(out, "catalogue install: ")), "install", out)
        mod = os.path.join(player, "mods", "car-supra")
        check(os.path.isfile(os.path.join(mod, "SIMDATA", "CARFAMS", "CARSUPRA.CFM")), "the car's file was not made from the CD", out)
        edition = os.path.join(player, "editions", "edition.ini")
        page("page_editions", "ed_new")
        out = page("page_editions", "edition1", "row9")   # after the eight cars and the Warrior
        check("car-supra" in "".join(lines(read(edition), "cars=")).split(","), "the car is not in the edition: " + read(edition), out)
        out = page("page_play", "edition", "edition_edition")
        check("edition=edition" in read(os.path.join(player, "restomod.cfg")).split(), "the edition is not chosen", out)
        log = race("installed", "car-supra")
        check("race car: slot 0 is CARSUPRA" in log, "the installed car did not race", log)

        # the next version, with a texture repainted: offered, installed over the first, raced
        def car_file():
            with open(os.path.join(mod, "SIMDATA", "CARFAMS", "CARSUPRA.CFM"), "rb") as f:
                return f.read()
        before = car_file()
        bank = os.path.join(kit, "model", "near", "bank")
        repaint(os.path.join(bank, sorted(n for n in os.listdir(bank) if n.endswith("_rsid.png"))[0]))
        set_keys(card, version="1.1")
        second = publish("1.1", True)
        if second is None:
            return 1
        signed()
        out = page("page_catalogue")
        check("car-supra|update|" in lines(out, "entry: "), "the new version is not offered: %s" % lines(out, "entry: "), out)
        out = page("page_catalogue", "update_car-supra")
        check(any(l.startswith("Installed ") and l.endswith(" 1.1.") for l in lines(out, "catalogue install: ")), "update", out)
        check(car_file() != before, "the update left the first version's car file", out)
        check("version=1.1" in read(os.path.join(mod, "mod.ini")).split(), "the updated card", out)
        log = race("updated", "car-supra")
        check("race car: slot 0 is CARSUPRA" in log, "the updated car did not race", log)

        # taken down: said with its reason, still there and still raced until the player uninstalls it
        with open(second, "rb") as f:
            digest = hashlib.sha256(f.read()).hexdigest()
        write(index, read(index) + "\n[withdrawn]\nid=car-supra\nsha256=%s\nreason=asked by its author\n" % digest)
        os.remove(os.path.join(zips, "car-supra-1.1.zip"))
        code, out = run([indexer, zips, ADDRESS, "--out", index, "--previous", index])
        check(code == 0, "catalogue_index of a catalogue with nothing left", out)
        signed()
        out = page("page_catalogue")
        check(lines(out, "entry: ") == [] and lines(out, "withdrawn: ") == ["car-supra|asked by its author"], "the withdrawal is said", out)
        log = race("withdrawn", "car-supra")
        check("race car: slot 0 is CARSUPRA" in log, "a withdrawn car that is installed did not race", log)
        out = page("page_installed", "remove_car-supra", "remove_yes")
        check(not os.path.exists(mod), "uninstall", out)
        log = race("uninstalled", "0")   # the edition still names it
        check("CARSUPRA" not in "".join(l for l in log.splitlines() if "race car:" in l), "an uninstalled car raced", log)
        check("race car: slot 0 is" in log, "no race after the uninstall", log)
        server.shutdown()
    if failures:
        print("manager_catalogue_drive FAILED: " + "; ".join(failures), file=sys.stderr)
        return 1
    print("manager_catalogue_drive: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:7])))

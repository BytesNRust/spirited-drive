#!/usr/bin/env python3
"""Install a development APK and copy the player's local CD files using run-as."""
import argparse
from pathlib import Path
import subprocess
import sys

PACKAGE = "com.bytesnrust.spiriteddrive.android"


def game_entries(folder):
    required = {"nfs_win.exe", "frontend", "gamedata", "simdata"}
    found = {p.name.lower(): p for p in folder.iterdir()}
    missing = required - found.keys()
    if missing:
        raise ValueError("Select the PC Special Edition CD folder; missing: " + ", ".join(sorted(missing)))
    return [found[name].name for name in sorted(required)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    parser.add_argument("--data", type=Path, required=True, help="local, extracted PC Special Edition CD folder")
    parser.add_argument("--serial", help="adb device serial (required when multiple devices are connected)")
    args = parser.parse_args()
    entries = game_entries(args.data)
    adb = ["adb"] + (["-s", args.serial] if args.serial else [])

    def shell(*command):
        return subprocess.run(adb + ["shell", *command], check=True)

    subprocess.run(adb + ["install", "--no-incremental", "-r", str(args.apk)], check=True)
    # run-as gives the extracted files the app's UID and SELinux label. A root
    # adb push into app storage can give them a label the app cannot read.
    shell("run-as", PACKAGE, "mkdir", "-p", "files/gamedata")
    shell("am", "force-stop", PACKAGE)
    tar = subprocess.Popen(["tar", "-C", str(args.data.resolve()), "-cf", "-", *entries], stdout=subprocess.PIPE)
    try:
        subprocess.run(adb + ["shell", "-T", "run-as", PACKAGE, "tar", "-xf", "-", "-C", "files/gamedata"], stdin=tar.stdout, check=True)
    finally:
        tar.stdout.close()
        status = tar.wait()
    if status != 0:
        raise RuntimeError("Unable to archive the local game files")
    shell("am", "start", "-n", PACKAGE + "/.GameActivity")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        print("Android installation failed:", error, file=sys.stderr)
        sys.exit(1)

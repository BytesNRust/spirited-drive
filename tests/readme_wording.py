"""README.md, RELEASE_NOTES.md the README.txt that tools/package_windows.sh writes into the Windows zip and the one tools/package_appimage.sh ships with the AppImage: wording from the announcement texts: the phrases the analyst's notes say never to use (a claim about the palette or the filter that is not true of
Restomod), and the lines that must be there (per-mode text, network, Lunar Springs, the 8-bit palette). Stdlib only; usage: readme_wording.py REPO"""
import re
import sys

NEVER = ("the original 256 colours", "the original 256 colors", "keeps the original palette", "not one extra colour", "nothing is smoothed over", "no filtering",
         "no smoothing of textures", "256-colour palette",
         "no look back", "no look-back", "no lookback", "never had a look back", "without a look back", "had no way to look back")   # the exe has a look-back: say what Restomod adds, not that the original lacked it
MUST = ("Factory spec, recalls done.", "Original paint, new bearings.", "Original block, modern running gear.", "All of it in 8-bit colour.", "they never leave it",
        "very beta", "on macOS, Windows and Linux", "ran out of time", "Always in the workshop.", "not available to download yet", "Turn around: the world is all there.", "Look back", "A mirror where you need it",
        "the only way to see behind you was the mirror of the cockpit view",
        "local network (LAN)", "The Multiplayer screen has three tiles: host, join or watch a race.", "There is no way to join an internet game from the menus yet.",
        "What the game sends and how to ask for deletion: [privacy](https://bytesnrust.com/spirited-drive/privacy/).")   # network play as players are told it (owner, 2026-11-30); the privacy page (owner, 2026-12-02)


NOTES_MUST = ("very beta", "Always in the workshop", "on macOS, Windows and Linux", "local network (LAN)",
              "There is no way to join an internet game from the menus yet.")   # the release's notes: no DRAFT mark, the release guard refuses one


NOT_ANNOUNCED = ("--net-host", "over the internet", "port forward", "forwarded port")   # advanced: docs/online.md only, never the README or the notes


ONLINE_MUST = ("--net-host", "not encrypted", "at your own risk", "only with people you trust", "close the forwarded port")   # internet play is never described without its warning


WINDOWS_MUST = ("unknown publisher", "More info", "Run anyway", "Bring your own CD", "Network races are very beta", "Windows firewall", "%APPDATA%",
                "spirited-drive.log", "Open the log folder", "Do not unzip over the old one", "Restored '96", "Windows 10 version 1803")


LINUX_MUST = ("Bring your own CD", "chmod +x", "--appimage-extract-and-run", "libfuse2t64", "fuse3", "~/.local/share/Spirited Drive", "spirited-drive.log", "Open the log folder", "Restored '96", "first test build", "sudo apt install zenity", "sudo dnf install zenity")


def package_readme(script, target):
    """the text between cat > "<target>" <<EOF and the closing EOF"""
    m = re.search(r'cat > "' + re.escape(target) + r'" <<EOF\n(.*?)\nEOF\n', script, re.S)
    return m.group(1) if m else ""


def problems(text, must=MUST, draft=True):
    low = re.sub(r"\s+", " ", text).lower()
    flat = re.sub(r"\s+", " ", text.replace("*", ""))
    out = [f"never write: {p}" for p in NEVER if p in low]
    out += [f"missing: {m}" for m in must if m.replace("*", "") not in flat]
    if draft and "DRAFT" not in text:
        out.append("no DRAFT mark: the announcement text waits for the owner's approval")
    return out


def main(repo):
    found = problems(open(f"{repo}/README.md", encoding="utf-8").read(), draft=False)   # the owner approved the announcement text (2026-11-29)
    found += [f"RELEASE_NOTES.md: {p}" for p in problems(open(f"{repo}/RELEASE_NOTES.md", encoding="utf-8").read(), NOTES_MUST, draft=False)]
    for name in ("README.md", "RELEASE_NOTES.md"):
        text = open(f"{repo}/{name}", encoding="utf-8").read().lower()
        found += [f"{name}: not announced here: {p}" for p in NOT_ANNOUNCED if p in text]
    online = open(f"{repo}/docs/online.md", encoding="utf-8").read()
    found += [f"docs/online.md: {p}" for p in problems(online, ONLINE_MUST, draft=False)]
    head, sep, tail = online.partition("\n## Advanced")
    if not sep or "\n## " in tail or "--net-host IP" in head or "port forward" in head.lower():
        found.append("docs/online.md: --net-host and the internet belong in the last section, ## Advanced")
    win = package_readme(open(f"{repo}/tools/package_windows.sh", encoding="utf-8").read(), "$DIR/README.txt")
    if not win:
        found.append("package_windows.sh: no README.txt text found")
    found += [f"package_windows.sh README.txt: {p}" for p in problems(win, WINDOWS_MUST, draft=False)] if win else []
    if "DRAFT" in win:
        found.append("package_windows.sh README.txt: a DRAFT mark would ship in the zip")
    linux = package_readme(open(f"{repo}/tools/package_appimage.sh", encoding="utf-8").read(), "$README")
    if not linux:
        found.append("package_appimage.sh: no README text found")
    found += [f"package_appimage.sh README: {p}" for p in problems(linux, LINUX_MUST, draft=False)] if linux else []
    for p in found:
        print("FAIL:", p)
    planted = problems("Nothing is smoothed over. In the original 256 colours. DRAFT")
    if not any("smoothed over" in p for p in planted) or not any("original 256 colours" in p for p in planted):
        print("FAIL: the check does not see a planted phrase")
        found.append("sabotage")
    print("ok" if not found else f"{len(found)} problems")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))

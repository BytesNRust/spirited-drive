#!/bin/sh
# The tunnel light's knobs, each over its whole range, on City 2's first tunnel (592..767) on the shipped rows, seen from inside (the mean light of the wall, the ceiling and the road of the frame):
#   - Light raises all three and never darkens;
#   - Lamps raises them or leaves them, never darkens, and has no step at 0 -> 1 nor at 99 -> 100 -> 101;
#   - the same look on the default line and on the tunnel's own is the same picture;
#   - an empty Lamps is Lamps 100;
#   - Walls moves the walls and nothing else.
# usage: tests/tunnel_light_knobs_game.sh <tnfs binary> <original/ dir> [time: dawn day dusk night]   (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
times=${3:-${PART:-day}}
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_knobs.XXXXXX")
python3 -I - "$bin" "$original" "$work" $times << 'PY' || exit 1
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

binary, original, work = sys.argv[1:4]
shipped = open("data/track_light/CY2.txt").read().split("\n")
BLOCK = {"dawn": "A", "day": "B", "dusk": "C", "night": "N"}


def track_file(time, default, own):
    block, current, out = BLOCK[time], None, []
    for line in shipped:
        words = line.split()
        if words[:1] == ["time"]:
            current = words[1]
        if current == block and words[:1] == ["tunnel_look"]:
            continue
        out.append(line)
        if words == ["time", block]:
            out.append("  tunnel_look " + default)
            if own:
                out.append("  tunnel_look 592 767 " + own)
    return "\n".join(out)


def shot(job):
    time, default, own = job
    name = "%s_%s_%s" % (time, default, own or "-")
    name = "".join(c if c.isalnum() else "_" for c in name)
    user, mods = "%s/u_%s" % (work, name), "%s/m_%s" % (work, name)
    os.makedirs(user)
    os.makedirs(mods + "/track_light")
    open(user + "/port.cfg", "w").write("profile=restomod\npsx_dir=\n")
    open(mods + "/track_light/CY2.txt", "w").write(track_file(time, default, own))
    picture = "%s/%s.ppm" % (work, name)
    env = dict(os.environ, TNFS_LIGHT_TIME=time, TNFS_WEATHER="clear", TNFS_AUTOPILOT="1", TNFS_MIDDAY="1", TNFS_FRAMES="1", TNFS_VIEW="1",
               TNFS_NO_HUD="1", TNFS_HEADLIGHTS_OFF="1", TNFS_NO_SEND="1", TNFS_START_NODE="632", SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", TNFS_PREF_DIR="%s/p_%s" % (work, name))
    subprocess.run([binary, "--data", original, "--user", user, "--mods", mods, "--drive", "CY2", "--racers", "1", "--node", "4", "--screenshot", picture],
                   env=env, stdin=subprocess.DEVNULL, stdout=open("%s/%s.log" % (work, name), "w"), stderr=subprocess.STDOUT, timeout=300)
    try:
        data = open(picture, "rb").read()
    except OSError:
        print("FAIL: no picture for %s / %s / %s" % job)
        sys.exit(1)
    width, height = (int(v) for v in data.split(None, 4)[1:3])
    pixels = data[len(data) - width * height * 3:]
    boxes = {}
    for box, (x0, y0, x1, y1) in (("wall", (.02, .25, .25, .5)), ("ceiling", (.35, .05, .65, .25)), ("road", (.4, .5, .6, .6))):
        values = [sum(pixels[(y * width + x) * 3:(y * width + x) * 3 + 3]) / 3 for y in range(int(y0 * height), int(y1 * height), 2) for x in range(int(x0 * width), int(x1 * width), 2)]
        boxes[box] = sum(values) / len(values)
    return boxes, pixels


LIGHTS, LAMPS = (10, 30, 49, 50, 100, 150), (0, 1, 50, 99, 100, 101, 150, 200)
STEP = 8.0   # the most a box may move between neighbouring values: one entry of the track's 256 colours is some 6
SLACK = 3.0   # how much lower a box may read at a higher value: the lamp's colour taken to the nearest palette entry
CLEARLY = 8.0   # the least Light 10 -> 100 raises a box
failures = []
for time in sys.argv[4:]:
    jobs = {}
    for light in LIGHTS:
        jobs["light", light] = (time, "%d ffffff lamps 100 reach 2" % light, "")
    for lamps in LAMPS:
        jobs["lamps", lamps] = (time, "50 ffffff lamps %d reach 2" % lamps, "")
    jobs["own", 50] = (time, "90 ffffff lamps 100 reach 2", "50 ffffff lamps 100 reach 2")
    jobs["empty", 0] = (time, "50 ffffff reach 2", "")
    jobs["walls", 100] = (time, "50 ffffff lamps 100 reach 2 walls 100", "")
    jobs["walls", 300] = (time, "50 ffffff lamps 100 reach 2 walls 300", "")
    jobs["ownwalls", 100] = (time, "90 ffffff lamps 100 reach 2 walls 100", "50 ffffff lamps 100 reach 2 walls 100")
    jobs["ownwalls", 300] = (time, "90 ffffff lamps 100 reach 2 walls 100", "50 ffffff lamps 100 reach 2 walls 300")
    with ThreadPoolExecutor(4) as pool:
        unique = list(dict.fromkeys(jobs.values()))
        shots = dict(zip(unique, pool.map(shot, unique)))
    got = {key: shots[job] for key, job in jobs.items()}

    def mean(key, box):
        return got[key][0][box]

    for box in ("wall", "ceiling", "road"):
        for knob, values in (("light", LIGHTS), ("lamps", LAMPS)):
            seen = " ".join("%d:%.0f" % (v, mean((knob, v), box)) for v in values)
            print("%s %s %s %s" % (time, knob, box, seen))
            for low, high in zip(values, values[1:]):
                if mean((knob, high), box) < mean((knob, low), box) - SLACK:
                    failures.append("%s: %s %d -> %d darkens the %s" % (time, knob, low, high, box))
        if mean(("light", 100), box) - mean(("light", 10), box) < CLEARLY:
            failures.append("%s: light 10 -> 100 does not raise the %s" % (time, box))
        for knob, low, high in (("light", 49, 50), ("lamps", 0, 1), ("lamps", 99, 100), ("lamps", 100, 101)):
            if abs(mean((knob, high), box) - mean((knob, low), box)) > STEP:
                failures.append("%s: a step of %s %d -> %d on the %s" % (time, knob, low, high, box))
    for key, other, what in ((("own", 50), ("light", 50), "the same look on the tunnel's own line is another picture"),
                             (("empty", 0), ("light", 50), "an empty Lamps is not Lamps 100")):
        if got[key][1] != got[other][1]:
            failures.append("%s: %s" % (time, what))
    for knob in ("walls", "ownwalls"):
        print("%s %s wall %.0f %.0f ceiling %.0f %.0f road %.0f %.0f" % (time, knob, mean((knob, 100), "wall"), mean((knob, 300), "wall"), mean((knob, 100), "ceiling"),
                                                                         mean((knob, 300), "ceiling"), mean((knob, 100), "road"), mean((knob, 300), "road")))
        if mean((knob, 300), "wall") - mean((knob, 100), "wall") < CLEARLY:
            failures.append("%s: %s 100 -> 300 does not raise the walls" % (time, knob))
        if abs(mean((knob, 300), "road") - mean((knob, 100), "road")) > 2.0:
            failures.append("%s: %s moves the road" % (time, knob))
for failure in failures:
    print("FAIL: " + failure)
sys.exit(1 if failures else 0)
PY
echo "tunnel_light_knobs_game: ok" && rm -rf "${work:?}"

"""The shipped light files' tunnels without lamps (data/track_light; no CD data needed).

A range a file switches the lamps off in is off at all four times, and at night its colour is neutral: no time may leave
it to the lit tunnel's default look (the orange of the lamps). The places below are known: the unlit ones must say so, and
the ones that are open road must not be declared as a tunnel. The second light engine's files (*.engine2.txt) follow the same rules.
usage: track_light_unlit.py SOURCE_DIR
"""
import pathlib
import re
import sys

UNLIT = {
    'CY1': [(500, 503), (508, 511), (1460, 1463), (1468, 1471)],
    'CY2': [(336, 347), (364, 371), (988, 995), (1012, 1023), (1244, 1247), (1340, 1343), (1364, 1367), (1476, 1479),
            (1540, 1543), (1548, 1551), (1572, 1575)],
    'TR3': [(525, 540)],
    'TR7': [(465, 470), (571, 609), (682, 695)],
}
OPEN = {'TR2': [(88, 102)], 'AL2': [(724, 812)]}
TIMES = ('A', 'B', 'C', 'N')


def colour_of(words):
    """the colour of a tunnel_look's words (the lamps' own, after `lamps`, is not it), None with none"""
    return next((w for w in words[:words.index('lamps') if 'lamps' in words else len(words)]
                 if '/' in w or re.fullmatch('[0-9a-fA-F]{6}', w)), None)


def looks(text):
    """{(from, to): {time: (colour or None, lamps or None)}} of the ranged tunnel_look lines; a range with no colour has the time's default one"""
    out, time, default = {}, None, {}
    for line in text.splitlines():
        words = line.split()
        if words[:1] == ['time']:
            time = words[1]
        if words[:1] != ['tunnel_look']:
            continue
        if len(words) < 3 or not (words[1].isdigit() and words[2].isdigit()):
            default[time] = colour_of(words[1:])
            continue
        rest = words[3:]
        lamps = float(rest[rest.index('lamps') + 1]) if 'lamps' in rest else None
        out.setdefault((int(words[1]), int(words[2])), {})[time] = (colour_of(rest), lamps)
    for by in out.values():
        for t, (colour, lamps) in by.items():
            by[t] = (colour or default.get(t) or 'ffffff', lamps)   # with no colour anywhere the game casts none (AL1)
    return out


def neutral(colour):
    if colour is None:
        return False
    if '/' not in colour:
        r, g, b = (int(colour[i:i + 2], 16) / 255 for i in (0, 2, 4))
    else:
        r, g, b = (float(c) for c in colour.split('/'))
    return max(r, g, b) - min(r, g, b) < 0.05


def main(source):
    bad = []
    for path in sorted(pathlib.Path(source, 'data', 'track_light').glob('*.txt')):
        track, text = path.name.split('.')[0], path.read_text()
        found = looks(text)
        unlit = set(UNLIT.get(track, [])) | {r for r, by in found.items() if any(lamps == 0 for _, lamps in by.values())}
        for r in sorted(unlit):
            by = found.get(r, {})
            bad += [f'{path.stem} {r[0]}-{r[1]}: no `lamps 0` at time {t}' for t in TIMES if by.get(t, (None, None))[1] != 0]
            if not neutral(by.get('N', (None, None))[0]):
                bad.append(f'{path.stem} {r[0]}-{r[1]}: the night colour is not neutral')
        for a, b in OPEN.get(track, []):
            if re.search(rf'^\s*tunnel(_look)? {a} {b}\b', text, re.M):
                bad.append(f'{path.stem} {a}-{b}: open road declared as a tunnel')
    print('\n'.join(bad) or 'ok')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))

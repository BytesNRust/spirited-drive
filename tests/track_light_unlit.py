"""The shipped light files' tunnels without lamps (data/track_light; no CD data needed).

A range a file switches the lamps off in is off at all four times, and at night its colour is neutral: no time may leave
it to the lit tunnel's default look (the orange of the lamps). The places below are known: the unlit ones must say so, and
the ones that are open road must not be declared as a tunnel. The second light engine's files (*.engine2.txt) follow the same rules.
With that engine CY1's short underpasses have at dawn the colour the generated sky gives the road outside (gen_sky.c): another one
reads as an olive road. Their wall is as bright as with the old light.
Under each of City's sign portals the road has a straight shadow at all four times, from barrier to barrier, as the portal stands.
Under Rusty Springs' two stone arches and the two metal ones of its start straight the road has a shadow at all four times, straight across it.
City's dark walls along the open road stay between the old light and their lit twins.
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
CY1_WALL = 'texture_gain 18 1.754 open'
OPEN_WALLS = {
    'CY1': ['texture_gain 39 2.5 open', 'texture_gain 45 2.29 open'],
    'CY2': ['texture_gain 18 1.52 open', 'texture_gain 39 1.7 open', 'texture_gain 40 1.88 open'],
}
PORTALS = {'CY1': (21, 368, 704, 923, 1185, 1519, 1740), 'CY2': (1581, 1584, 1587), 'CY3': (229, 779, 2021)}
TIMES = ('A', 'B', 'C', 'N')
ARCHES = ((56, 56, 71), (362, 365, 60), (407, 410, 60), (497, 497, 71))   # TR1: first and last node, percent of the light left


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


def rgb(colour):
    return tuple(round(float(c), 2) for c in colour.split('/')) if '/' in colour else None


def underpasses(source):
    """what is wrong in CY1's short underpasses with the second light engine"""
    dawn = re.search(r'int gen_sky_tint\([^{]*\{[^}]*?DAWN\[3\] = \{ ([\d.]+)f, ([\d.]+)f, ([\d.]+)f \}', pathlib.Path(source, 'game', 'viewer', 'gen_sky.c').read_text())
    sky = tuple(float(c) for c in dawn.groups())
    text = pathlib.Path(source, 'data', 'track_light', 'CY1.engine2.txt').read_text()
    found = looks(text)
    bad = [f'CY1.engine2 {a}-{b}: the dawn colour is not the sky\'s {sky}' for a, b in UNLIT['CY1'] if rgb(found[(a, b)]['A'][0]) != sky]
    night = text[text.index('\ntime N'):].splitlines()   # by night as dark as CY2's, and their walls less lit than the road
    for a, b in UNLIT['CY1']:
        line = next((l.split() for l in night if l.startswith(f'  tunnel_look {a} {b} ')), [])
        if line[3:4] != ['15.25'] or line[-2:] != ['walls', '70']:
            bad.append(f'CY1.engine2 {a}-{b}: the night is not 15.25 with walls 70')
    return bad + ([] if CY1_WALL in text.splitlines() else [f'CY1.engine2: no line `{CY1_WALL}`'])


def open_walls(source):
    """what is wrong in the gains of City's dark walls along the open road with the second light engine"""
    lines = {track: pathlib.Path(source, 'data', 'track_light', f'{track}.engine2.txt').read_text().splitlines() for track in OPEN_WALLS}
    bad = [f'{track}.engine2: no line `{wall}`' for track, walls in OPEN_WALLS.items() for wall in walls if wall not in lines[track]]
    low = pathlib.Path(source, 'data', 'track_light', 'CY3.engine2.txt').read_text()   # CY3's low wall with pillars is as dark as the plain one beside it
    return bad + (['CY3.engine2: the low wall (texture 30) is lightened'] if re.search(r'^\s*texture_gain 30 ', low, re.M) else [])


def portals(source):
    """what is wrong in the shadows under City's sign portals with the second light engine: one line a portal and time, and no old slanted one"""
    bad = []
    for track, nodes in PORTALS.items():
        blocks = re.split(r'^time ([ABCN])$', pathlib.Path(source, 'data', 'track_light', f'{track}.engine2.txt').read_text(), flags=re.M)
        by = dict(zip(blocks[1::2], blocks[2::2]))
        bad += [f'{track}.engine2 {n}: no straight shadow under the portal at time {t}' for t in TIMES for n in nodes
                if by.get(t, '').splitlines().count(f'  brightness {n} {n} 71 p0,p1,p2,p6,p7') != 1]
    if re.search(r'^\s*rows 70[45] ', pathlib.Path(source, 'data', 'track_light', 'CY1.engine2.txt').read_text(), re.M):
        bad.append('CY1.engine2 704-705: the slanted shadow is still there')
    return bad


def arches(source):
    """what is wrong in the shadows under Rusty Springs' arches with the second light engine: one line an arch and time"""
    blocks = re.split(r'^time ([ABCN])$', pathlib.Path(source, 'data', 'track_light', 'TR1.engine2.txt').read_text(), flags=re.M)
    by = dict(zip(blocks[1::2], blocks[2::2]))
    return [f'TR1.engine2 {a}-{b}: no shadow under the arch at time {t}' for t in TIMES for a, b, percent in ARCHES
            if by.get(t, '').splitlines().count(f'  brightness {a} {b} {percent} p0,p1,p2,p6,p7') != 1]


def nights(source):
    """what is wrong in the second light engine's look of TR6's cave (not black at any time, its road's textures lightened at night only) and in CL2's tunnels at night (near the open road)"""
    tr6, cl2 = (pathlib.Path(source, 'data', 'track_light', f'{t}.engine2.txt').read_text() for t in ('TR6', 'CL2'))
    want = [('TR6', tr6.split('time A')[0], f'texture_gain {slot} 2.4 night') for slot in (9, 10, 21, 27, 28, 29, 30, 31)]
    want += [('TR6', tr6.split(f'time {t}')[1].split('\ntime ')[0], f'  tunnel_look 199 546 {light} lamps 22') for t, light in (('A', 27), ('B', 40), ('C', 25), ('N', 36))]
    want += [('CL2', cl2.split('time N')[1], f'  tunnel_look {nodes} 23 lamps 90') for nodes in ('1144 1175', '1464 1575')]
    return [f'{track}.engine2: no line `{line}`' for track, text, line in want if line not in text.splitlines()]


def main(source):
    bad = nights(source) + underpasses(source) + open_walls(source) + portals(source)
    bad += arches(source)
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

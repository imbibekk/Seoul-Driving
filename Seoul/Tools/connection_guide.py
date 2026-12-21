"""Build the offline route comparison from VerifyConnections --views output."""
import csv
import json
from pathlib import Path
import shutil
import sys
from itertools import groupby

import numpy as np
from connection_build import XYZ, EDGE, FROM, S, land
from connection_source import DX, ORIGIN as CITY

# The game uses metres east and south. Project uniformly onto a north-up map.
ORIGIN = np.array([-4750., -630.])
SCALE = 5.30
SHOTS = [[0, 4, 8, 11, 15, 19], [20, 21, 22, 23, 24, 25], [2, 4, 8, 11, 15, 19]]


def screen(points):
    return (np.array(points) - ORIGIN) / SCALE


def line(points):
    q = np.round(screen(points), 1)
    return 'M' + ' '.join('%g,%g' % tuple(p) for p in q)


def streets():
    # Draw each physical segment once. Keep both arcs of a divided road.
    xy = screen(XYZ[:, :2])
    a, b = xy.T
    inside = (-10 < a) & (a < 1010) & (-10 < b) & (b < 600)
    selected = np.where(inside[FROM] | inside[EDGE['f0']])[0]
    seen = set()
    output = [[], [], []]
    pts = np.rint(xy).astype(int)
    for i in selected:
        frm, to = FROM[i], EDGE['f0'][i]
        key = min(frm, to), max(frm, to)
        if key in seen:
            continue
        seen.add(key)
        p, q = pts[frm], pts[to]
        if np.array_equal(p, q):
            continue
        width = EDGE['f1'][i]
        band = 2 if width >= 9.3 else 1 if width >= 6 else 0
        output[band].append('M%d,%dL%d,%d' % (*p, *q))
    return [''.join(row) for row in output]


def relief():
    # Bilinear samples from the same 50 m terrain as the game.
    u, v = np.meshgrid(np.linspace(0, 1000, 250), np.linspace(0, 590, 148))
    z = land(np.column_stack((u.ravel(), v.ravel())) * SCALE + ORIGIN).reshape(u.shape)
    return np.rint(z).astype(int).tolist()


def trip(rows, k):
    old, new = [[r for r in rows if int(r['trip']) == k and int(r['patched']) == i] for i in (0, 1)]
    def xy(row):
        return [float(row['x']), float(row['y'])]
    def point(row):
        return [round(v, 2) for v in screen(xy(row))]
    def shape(t):
        return line([xy(r) for r in t])
    sections = []
    markers = [point(new[0])]
    stations = [0]
    for kind, fragment in groupby(new, key=lambda r: int(r['flags']) & 34):
        part = list(fragment)
        if kind in (2, 32) and len(part) > 5:
            sections.append([kind, shape(part)])
            mid = part[len(part) // 2]
            markers.append(point(mid))
            stations.append(round(float(mid['m'])))
    markers.append(point(new[-1]))
    metres = round(float(new[-1]['m']), 2)
    stations.append(round(metres))
    assert len(markers) == 6
    return dict(earlier=round(float(old[-1]['m']), 2), metres=metres, former=shape(old),
                path=shape(new), spans=sections, where=markers, stations=stations, shots=SHOTS[k])


def export_paths(rows, field):
    # Invert the local game projection. Store only horizontal coordinates.
    # The game's vertical datum is not a surveyed geographic elevation.
    features = []
    for i, title in enumerate(['광화문 → 연세대 정문', '연세대 정문 → 광화문', '사직로 → 연세대 정문']):
        for version in (0, 1):
            samples = [r for r in rows if int(r['trip']) == i and int(r['patched']) == version]
            path = [[round(CITY[0] + float(r['x']) / DX, 7), round(CITY[1] - float(r['y']) / 111320, 7)]
                    for r in samples]
            properties = dict(name=title, version='current' if version else 'previous',
                              game_metres=round(float(samples[-1]['m']), 2),
                              description='Simulated game GPS path. For game development only.',
                              attribution='© OpenStreetMap contributors, Seoul T-Data, MOLIT, National ITS',
                              license='https://opendatacommons.org/licenses/odbl/1-0/')
            features.append(dict(type='Feature', properties=properties,
                                 geometry=dict(type='LineString', coordinates=path)))
    geo = dict(type='FeatureCollection', features=features)
    (field / 'Yonsei.geojson').write_text(json.dumps(geo, ensure_ascii=False, separators=(',', ':')) + '\n')


def build(checks, field):
    field.mkdir(exist_ok=True, parents=True)
    with (checks / 'compare.csv').open() as f:
        rows = list(csv.DictReader(f))
    export_paths(rows, field)
    data = dict(roads=streets(), relief=relief(), routes=[trip(rows, i) for i in range(3)])
    for i in sorted({i for group in SHOTS for i in group} | {5, 12, 27, 29, 31}):
        shot, = checks.glob('Drive_%02d_*.png' % i)
        shutil.copyfile(shot, field / ('Drive_%02d.png' % i))
    template = Path(__file__).with_name('connection_guide.html').read_text()
    for code in ('3458', '3665'):
        name, pos = S['junctions'][code]
        x, y = screen(pos)
        template = template.replace('@@SITE_' + code + '@@',
            f'<g transform="translate({x:.2f},{y:.2f})"><circle r="5" stroke="#10222c" stroke-width="3" fill="#aec5cf"/>'
            f'<text class="town" x="58" y="5">{name}</text></g>')
    (field / 'Connections.html').write_text(template.replace(
        '@@DATA@@', json.dumps(data, separators=(',', ':'))))
    index = field / 'index.html'
    if index.exists() and 'href="Connections.html"' not in index.read_text():
        index.write_text(index.read_text().replace('<nav>', '<nav><a href="Connections.html">Yonsei drive</a>', 1))
    print('Wrote three route comparisons and 18 in-game views to', field)


if __name__ == '__main__':
    build(Path(sys.argv[1]), Path(sys.argv[2]))

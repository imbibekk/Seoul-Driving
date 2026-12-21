"""Recover public feeder streets removed by the old two-way-reachability filter.
Only use the original tile's ordered vertices. A one-way start need only reach the city.
"""
import argparse
import collections
import json
import math
from pathlib import Path
import struct
import zlib

import numpy as np
import shapely as g

from pilot_rules import METRO, OUTPUT, graph, digest, classify, EXCLUDED, UNCERTAIN


def boundary():
    data = (METRO/'world.bin').read_bytes()
    pos = 4+20*struct.unpack_from('<i', data)[0]
    pos += 4+24*struct.unpack_from('<i', data, pos)[0]
    count = struct.unpack_from('<i', data, pos)[0]
    return g.Polygon(np.frombuffer(data, '<f4', 2*count, pos+4).reshape((-1, 2))).buffer(-1.)


def tile_roads(cells):
    for file in sorted(METRO.glob('*[0-9]_*[0-9].bin')):
        tile = file.stem
        if not cells.get(tile):
            continue
        data = zlib.decompress(file.read_bytes()[4:])
        _, tx, ty = struct.unpack_from('<Iii', data)
        heights = np.frombuffer(data, '<f4', 10201, 12).reshape(101, 101).tolist()
        def terrain(x, y):
            x = min(99.999999, max(0., (x-tx*1000)/10))
            y = min(99.999999, max(0., (y-ty*1000)/10))
            i, j = int(x), int(y)
            a, b = x-i, y-j
            return ((1-b)*((1-a)*heights[j][i]+a*heights[j][i+1])+
                    b*((1-a)*heights[j+1][i]+a*heights[j+1][i+1]))
        pos = 50816
        count = struct.unpack_from('<i', data, pos)[0]
        pos += 4
        for _ in range(count):
            size, vertices, indices = struct.unpack_from('<iii', data, pos+8)
            pos += 20+size*4+vertices*8+indices*4
        roads = struct.unpack_from('<i', data, pos)[0]
        pos += 4
        for j in range(roads):
            width, flags, lanes, size = struct.unpack_from('<fiii', data, pos)
            pos += 16
            start = pos
            pos += 12*size
            if j not in cells[tile] or flags & 1 or width < 3.15 or width > 36 or not 1 <= lanes <= 8:
                continue
            way, kph = cells[tile][j]
            if 5 <= kph <= 120:
                flags |= 16
            else:
                kph = 50 if flags & 4 else 30
            speed = min(21, max(3.5, kph/3.6))
            yield tile, j, way, width, speed, flags, lanes, [
                (x, y, max(z,terrain(x,y)) if flags & 2 else terrain(x,y))
                for x,y,z in struct.iter_unpack('<fff',data[start:pos])
            ]


def compile_links(cache, atlas):
    source = (cache/'ways.jsonl').open()
    highway = {k: t for k, t, _ in map(json.loads, source)}
    nodes, edges = graph(cache)
    base_nodes, base_edges = len(nodes), len(edges)
    existing = set(int(i) for i in edges['way'])
    borders = boundary()
    g.prepare(borders)
    cells = collections.defaultdict(dict)
    for line in atlas.open():
        tile, index, way, _, _, kph, _, kind, name, *_ = json.loads(line)
        if way in highway and not (classify(highway[way]) & (EXCLUDED|UNCERTAIN)):
            cells[tile][index] = (way, kph)
    coords = [(*p, z) for p, z in zip(nodes['p'].tolist(), nodes['z'].tolist())]
    seen = collections.defaultdict(list)
    def key(x, y):
        return round(10*x), round(10*y)
    for i, (x, y, z) in enumerate(coords):
        seen[key(x, y)].append(i)
    def vertex(x, y, z):
        pool = seen[key(x, y)]
        for i in pool:
            old_x, old_y, old_z = coords[i]
            if abs(old_z-z) < 1.4 and math.hypot(old_x-x, old_y-y) < .098:
                return i
        if not g.contains_xy(borders, x, y):
            return -1
        pool.append(len(coords))
        coords.append((x, y, z))
        return len(coords)-1
    candidates = {}
    skipped = collections.Counter()
    for _, _, way, width, speed, flags, lanes, path in tile_roads(cells):
        prev = -1
        for x, y, z in path:
            idx = vertex(x, y, z)
            if idx >= 0 and prev >= 0 and prev != idx and max(idx, prev) >= base_nodes:
                a, b = coords[prev], coords[idx]
                distance = math.dist(a[:2], b[:2])
                if .1 <= distance <= 1500 and abs(a[2]-b[2]) <= max(1.45, .32*distance):
                    props = (width, speed, flags, lanes, way)
                    candidates[(prev, idx)] = props
                    if not (flags & 8):
                        candidates[(idx, prev)] = props
            prev = idx
    # Reverse reachability from shared, existing vertices. No XY-only joins at flyovers.
    rev = collections.defaultdict(list)
    reachable = set()
    for a, b in candidates:
        rev[b].append(a)
        if b < base_nodes:
            reachable.add(b)
    queue = list(reachable)
    while queue:
        for a in rev[queue.pop()]:
            if a not in reachable:
                reachable.add(a)
                queue.append(a)
    added = sorted(k for k in reachable if k >= base_nodes)
    labels = {v: base_nodes+i for i, v in enumerate(added)}
    links = [(labels.get(a, a), labels.get(b, b), *props) for (a, b), props in candidates.items()
             if (a < base_nodes or a in labels) and (b < base_nodes or b in labels)]
    raw = bytearray(struct.pack('<5I', 0x3158504c, base_nodes, base_edges, len(added), len(links)))
    for k in added:
        raw.extend(struct.pack('<fff', *coords[k]))
    for link in sorted(links):
        raw.extend(struct.pack('<iiffiiQ', *link))
    (METRO/'PilotLinks.bin').write_bytes(raw)
    report = dict(source_sha256=digest(atlas), graph_sha256=digest(cache/'graph.bin'),
                  sha256=digest(METRO/'PilotLinks.bin'), new_nodes=len(added), directed_edges=len(links),
                  ways=len(set(a[-1] for a in links)), new_ways=len(set(a[-1] for a in links)-existing),
                  one_way=sum(bool(a[4]&8) for a in links))
    (OUTPUT/'Links.json').write_text(json.dumps(report, indent=2)+'\n')
    print(report)


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('cache', type=Path)
    p.add_argument('atlas', type=Path)
    args = p.parse_args()
    compile_links(args.cache, args.atlas)

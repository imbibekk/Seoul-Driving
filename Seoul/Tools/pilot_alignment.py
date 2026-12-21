"""Independent same-way alignment of every used lane against unsimplified OSM."""
import json

import numpy as np
import shapely as g


def check_shape(cache, nodes, arcs, selected):
    """Independent point-to-polyline checks at both ends and every four metres, including curved roads."""
    keys = set(map(int, arcs['way'][selected]))
    shapes = {}
    for row in (cache/'ways.jsonl').open():
        way, _, geom = json.loads(row)
        if way in keys:
            shapes[way] = g.LineString(geom)
    if set(shapes) != keys:
        raise ValueError('A selected drive contains unknown map geometry')
    gaps = {}
    points = nodes['p']
    for start in range(0, len(selected), 10000):
        subset = selected[start:start+10000]
        records = arcs[subset]
        a, b = points[records['a']], points[records['b']]
        samples = np.ceil(np.linalg.norm(a-b, axis=1) / 4.).astype(int)+1
        offset = np.cumsum(samples)-samples
        idx = np.repeat(np.arange(len(subset)), samples)
        fraction = ((np.arange(len(idx))-offset[idx])/(samples[idx]-1))[:, None]
        p = g.points(a[idx]+fraction*(b-a)[idx])
        geometries = np.array([shapes[w] for w in records['way']])
        maximum = np.maximum.reduceat(g.distance(p, geometries[idx]), offset)
        gaps.update(zip(subset, np.round(maximum, 3)))
    return gaps

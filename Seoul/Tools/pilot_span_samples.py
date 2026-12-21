"""Measure passes under elevated structures on the full-resolution Unreal traces.

A planned road can pass under a hall while a driver turns off before reaching
it. Conversely the driven path can run under its edge even when the road
centreline does not. Search all traces spatially, without filtering by road id.
A segment hit without a recorded point inside is explicitly interpolated.
"""
import argparse
import json
from pathlib import Path

import numpy as np
import shapely as g

from connection_build import land
from pilot_records import WHEEL_DATUM_M
from pilot_positions import read_measurements, DATA, sha, load, signature
from pilot_span_records import verify_spans, verify_passes, summarise_passes


def measure(data, span, extent):
    shape = g.Polygon(span['outline'])
    if not shape.is_valid or shape.area < 20:
        raise ValueError('Invalid overhead footprint')
    lo, hi = np.reshape(span['bounds'], (2, 2))
    bottom = float(land(.5*(lo+hi))) + span['floor_m']
    x, y = data['xy'].T
    # The extent is the largest step verified in Positions.json plus padding.
    # Every segment crossing the box must start inside this enlarged window.
    near = np.flatnonzero((x >= lo[0]-extent) & (x <= hi[0]+extent)
                          & (y >= lo[1]-extent) & (y <= hi[1]+extent))
    if not len(near):
        return []
    g.prepare(shape)
    inside = near[g.contains_xy(shape, x[near], y[near])]
    ids = data['index']
    a = near[near+1 < len(data)]
    a = a[ids[a] == ids[a+1]]
    # Positive length in the polygon interior. Exclude stops and mere tangency.
    lines = g.linestrings(np.stack([data['xy'][a], data['xy'][a+1]], axis=1))
    active = (g.length(lines) > 1e-5) & g.relate_pattern(lines, shape, '1********')
    a = a[active]
    lengths = g.length(g.intersection(lines[active], shape))
    result = []
    for i in np.union1d(ids[a], ids[inside]):
        select = ids[a] == i
        segment = a[select]
        points = inside[ids[inside] == i]
        ends = np.union1d(points, np.union1d(segment, segment+1))
        # Adjacent Z samples bound the linearly interpolated surface. This
        # measures modelled road-to-underside distance, not vehicle headroom.
        result.append(dict(index=int(i), tile=span['tile'], block=span['block'],
            way=span['way'], samples=len(points), intervals=len(segment),
            edges=sorted(set(map(int, data['edge'][ends]))),
            path_m=round(float(np.sum(lengths[select])), 2),
            minimum_m=round(bottom-(float(data['z'][ends].max())-WHEEL_DATUM_M), 2)))
    return result


def build(dirs, out):
    manifest = load(out/'Positions.json')
    sources = signature()
    if manifest['partial'] or manifest['inputs'] != sources:
        raise ValueError('Need a complete position survey matching the game')
    verify_spans(DATA, sources)
    spans = load(DATA/'Spans.json')['structures']
    passes = []
    consumed = []
    for d in dirs:
        run = load(d/'Run.json')
        consumed.append(dict(count=run['count'], sha256=run['samples_sha256']))
        data, _ = read_measurements(d, sources)
        for span in spans:
            passes.extend(measure(data, span, manifest['max_step_m']+1.))
    if consumed != manifest['measurements']:
        raise ValueError('Use the same survey folders and order as pilot_positions')
    summary = summarise_passes(passes)
    info = dict(positions=sha(out/'Positions.json'), structures=sha(DATA/'Spans.json'),
        summary=summary, passes=sorted(passes, key=lambda p:(p['index'],p['tile'],p['block'])),
        note='Underpasses on the static-world drives. Samples count vehicle centres inside the '
             'outline. Path length interpolates between samples. Minimum is game underside minus '
             'the highest adjacent road elevation after removing the 137 mm wheel offset. This is a game estimate.')
    (out/'OverheadPasses.json').write_text(json.dumps(info, ensure_ascii=False, indent=1)+'\n')
    verify_passes(DATA, out, manifest)
    print(summary)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('surveys', nargs='+', type=Path)
    cli.add_argument('--out', type=Path, default=DATA)
    args = cli.parse_args()
    build(args.surveys, args.out)

"""Check actual vehicle traces below bridge centre lines in the game.

Every recorded interval belongs to one trip. Either end may be on a
neighbouring road at a seam. Interpolate only on the recorded interval,
never between trips. Compare the driven Z to the estimated upper road
surface at the point of crossing, not the nearest point in the graph.
"""
import argparse
import numpy as np
from pathlib import Path

from pilot_deck_records import matches, route_geometry
from pilot_layer_records import verify
from pilot_levels import Profiles, land
from pilot_positions import read_measurements, DATA, signature
from pilot_records import load, WHEEL_DATUM_M


def intersections(start, end, p, v):
    """Return indices, fractions along vehicle path, and XY. Include terminal
    points once. A stationary or parallel interval is not a crossing."""
    d = end - start
    den = d[:,0]*v[1] - d[:,1]*v[0]
    rel = p - start
    valid = np.flatnonzero(np.abs(den) > 1.e-8)
    r, d = rel[valid], d[valid]
    t = (r[:,0]*v[1] - r[:,1]*v[0]) / den[valid]
    u = (r[:,0]*d[:,1] - r[:,1]*d[:,0]) / den[valid]
    select = (t > 0.) & (t <= 1.) & (u >= 0.) & (u <= 1.)
    return valid[select], t[select], start[valid[select]] + d[select]*t[select,None]


def grouped(data, wanted):
    # Group intervals by occurrence of an approach at *either* endpoint.
    # Avoid a complete memory-mapped trace scan for every crossing.
    e = data['edge']
    if e.min() < 0 or e.max() >= len(wanted):
        raise ValueError('Invalid route edge')
    hit = np.flatnonzero(wanted[e])
    order = np.argsort(e[hit], kind='stable')
    hit = hit[order]
    keys, start = np.unique(e[hit], return_index=True)
    return dict(zip(map(int,keys),np.split(hit,start[1:])))


def measure(data, index, row, roads):
    keys = row['lower_edges']
    hits = [index[k] for k in keys if k in index]
    if not hits:
        return []
    x = np.concatenate(hits)
    step = np.union1d(x, x-1)
    step = step[(step >= 0) & (step+1 < len(data))]
    step = step[data['index'][step] == data['index'][step+1]]
    high = row['upper']
    low = row['lower']
    ids, t, xy = intersections(data['xy'][step].astype(float), data['xy'][step+1].astype(float),
                               roads.x[high].astype(float), roads.v[high].astype(float))
    step = step[ids]
    if not len(step):
        return []
    # Keep only passes in the lower road corridor. A turn at the far
    # end of an approach can cross another part of the same long bridge.
    p = roads.x[low]
    f = np.clip(np.sum((xy-p)*roads.norm[low],axis=1),0.,1.)
    off = np.linalg.norm(xy-p-f[:,None]*roads.v[low],axis=1)
    use = off <= roads.w[low]+1.
    step, xy, t = step[use], xy[use], t[use]
    if not len(step):
        return []
    z = data['z'][step]*(1.-t)+data['z'][step+1]*t-WHEEL_DATUM_M
    top, _ = roads.predict(np.full(len(t),high,dtype=int), xy, land(xy))
    result = []
    for s, p, h in zip(step, xy, top-z):
        k = int(data['edge'][s]) if data['edge'][s] in keys else int(data['edge'][s+1])
        result.append((int(data['index'][s]),high,low,k,*map(float,p),float(h)))
    return result

def build(cache, dirs, out):
    from pilot_surface_records import publish
    info = load(out/'Positions.json')
    inputs = signature()
    if info['partial'] or info['inputs'] != inputs:
        raise ValueError('Complete matching vehicle measurements required')
    roads = Profiles(cache)
    items = list(matches(DATA, verify(DATA, inputs), route_geometry(DATA)))
    wanted = np.zeros(len(roads.x),dtype=bool)
    for row in items:
        wanted[row['lower_edges']] = True
    passes = []
    consumed = []
    for d in dirs:
        run = load(d/'Run.json')
        consumed.append(dict(count=run['count'], sha256=run['samples_sha256']))
        data, _ = read_measurements(d, inputs)
        hits = grouped(data,wanted)
        for row in items:
            passes.extend(measure(data,hits,row,roads))
        print('Measured',d.name,len(data),'samples',flush=True)
    if consumed != info['measurements']:
        raise ValueError('Use the same inputs and order as pilot_positions')
    print(publish(DATA,out,items,info,passes))


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('cache', type=Path)
    cli.add_argument('surveys', nargs='+', type=Path)
    cli.add_argument('--out', type=Path, default=DATA)
    args = cli.parse_args()
    build(args.cache,args.surveys,args.out)


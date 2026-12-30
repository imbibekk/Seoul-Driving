"""Screen parcel-scale building solids against neighbouring towers and roads.

This is a review queue. A retail podium, roof, through road or service
tunnel can quite legitimately lie under an apartment or a different road.
Never suppress a building because it appears on this list.
"""
from pathlib import Path
import argparse
import csv
import struct

import numpy as np
import shapely as g
from connection_build import DB, raw
from pilot_samil import meshes


def footprints(tile, *, all_sizes=False):
    data = raw(DB / (tile + '.bin'))
    n = 50816
    count, = struct.unpack_from('<i', data, n)
    n += 4
    for block in range(count):
        height, kind, rings, points, indices = struct.unpack_from('<f4i', data, n)
        n += 20
        start = n
        n += 4*rings + 8*points + 4*indices
        ends = np.frombuffer(data, '<i4', rings, start)
        coords = np.frombuffer(data, '<f4', 2*points, start+4*rings).reshape(-1, 2)
        if not all_sizes and height < 15 and np.ptp(coords, axis=0).prod() < 2200:
            continue
        shape = g.Polygon(coords[:ends[0]], [coords[a:b] for a,b in zip(ends, ends[1:])])
        if not shape.is_valid:
            shape = g.make_valid(shape)
        yield (tile, block, kind, round(height,2), points, rings), shape


def inventory():
    tiles = sorted(p.stem for p in DB.glob('*_*.bin') if
                   len(p.stem.split('_')) == 2 and all(i.lstrip('-').isdigit() for i in p.stem.split('_')))
    assert len(tiles) == 762
    solids, sites, roads, arterial = [], [], [], []
    for tile in tiles:
        for tag, shape in footprints(tile):
            if shape.area >= 2200:
                sites.append((tag, shape))
            if tag[3] >= 15 and shape.area >= 58:
                solids.append((tag, shape))
        for width, flags, lanes, pts in meshes(tile):
            if flags & 1 or width < 2.2 or len(pts)<2:
                continue
            roads.append(g.LineString(pts[:, :2]))
            arterial.append(width >= 6.25 and lanes >= 2)
    index = g.STRtree([s for _,s in solids])
    streets = g.STRtree(roads)
    arterial = np.asarray(arterial)
    for tag, shape in sites:
        ids = index.query(shape, predicate='intersects')
        polygons = index.geometries[ids]
        ok = g.area(g.intersection(polygons, shape)) > .89*g.area(polygons)
        interior = [solids[i][0] for i in ids[ok] if solids[i][0][:2] != tag[:2]]
        towers = [v for v in interior if v[2]==3]
        if len(interior)<2:
            continue
        ids = streets.query(shape, predicate='intersects')
        distances = g.length(g.intersection(streets.geometries[ids], shape))
        through = distances[arterial[ids]].sum()
        if through < 5 and len(towers)<2:
            continue
        yield (*tag, round(shape.area,1), len(interior), len(towers), round(distances.sum(),1),
               round(through,1), round(shape.centroid.x,2), round(shape.centroid.y,2),
               ' '.join(f'{v[0]}/{v[1]}' for v in sorted(interior)))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    args = p.parse_args()
    rows = sorted(inventory(),key=lambda r:(-r[10],r[:2]))
    with args.output.open('w',encoding='utf-8',newline='') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow('tile index type height_m vertices rings area_m2 buildings residences roads_m wide_m east south contained'.split())
        w.writerows(rows)
    print('762 tiles,',len(rows),'overlapping envelopes,',sum(t[10]>5 for t in rows),'with wide road overlap')


if __name__=='__main__':
    main()

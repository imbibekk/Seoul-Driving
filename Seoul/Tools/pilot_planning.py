"""Check the OSM graph against Seoul's UQ151 road planning polygons (OA-21134).

These delineate planning rights of way. They are supporting evidence, never
permission to open a street, cross a barrier, or assume a lane count.
"""
from __future__ import annotations

import argparse
import io
import json
from pathlib import Path
import zipfile

import numpy as np
import shapefile
import shapely as g
from shapely.geometry import shape
from pyproj import Transformer

from pilot_rules import OUTPUT, graph, digest


def load_shapes(source: Path, cache: Path):
    stamp = digest(source)
    prepared = cache / 'road-zones.jsonl'
    if prepared.exists():
        with prepared.open() as f:
            if f.readline().strip()==stamp:
                records = [json.loads(line) for line in f]
                return records, g.from_wkb([r[-1] for r in records])
    with zipfile.ZipFile(source) as zf:
        files = {Path(p).suffix.lower(): p for p in zf.namelist() if 'UQ151' in p}
        reader = shapefile.Reader(**{k: io.BytesIO(zf.read(files['.'+k])) for k in ['shp','shx','dbf']}, encoding='cp949')
    # The Seoul portal specifies EPSG:5174, Korean 1985 / Modified Central Belt.
    tr = Transformer.from_crs(5174,4326,always_xy=True)
    def project(coords):
        x,y = tr.transform(*coords.T)
        return np.column_stack(((x-126.977)*111320*np.cos(np.radians(37.574)),(37.574-y)*111320.))
    records = []
    for sr in reader.iterShapeRecords():
        if not sr.shape.points:
            continue
        geo = g.transform(shape(sr.shape.__geo_interface__),project)
        if not geo.is_valid:
            geo = g.make_valid(geo)
        if geo.area < 1.:
            continue
        item = sr.record.as_dict()
        records.append([item['PRESENT_SN'],item['LCLAS_CL'],item['DGM_NM'],item['EXCUT_SE'],
                        item['NTFC_SN'], g.to_wkb(geo,hex=True)])
    with prepared.open('w') as f:
        print(stamp,file=f)
        for rec in records:
            print(json.dumps(rec,separators=(',',':'),ensure_ascii=False),file=f)
    return records, g.from_wkb([r[-1] for r in records])


def compare(source, cache):
    records, regions = load_shapes(source,cache)
    tree = g.STRtree(regions)
    nodes, arcs = graph(cache)
    a, b = nodes['p'][arcs['a']],nodes['p'][arcs['b']]
    found = {}
    # Require a common polygon at the quarter points and midpoint, without
    # dilating the project boundary to obtain a match.
    for j in range(0,len(a),40000):
        idx = np.arange(j,min(j+40000,len(a)))
        x,y = tree.query(g.points((a[idx]+b[idx])*.5),predicate='covered_by')
        edges = idx[x]
        left = .75*a[edges]+.25*b[edges]
        right = .25*a[edges]+.75*b[edges]
        ok = g.intersects_xy(regions[y],*left.T) & g.intersects_xy(regions[y],*right.T)
        for edge,k in zip(edges[ok].tolist(),y[ok].tolist()):
            found.setdefault(edge, []).append(k)
    out = cache/'zones.json'
    out.write_text(json.dumps(dict(source=digest(source),graph=digest(cache/'graph.bin'),
                                   info=[r[:-1] for r in records],edges=found),separators=(',',':'),ensure_ascii=False))
    print(len(found),'directed road segments match',len(records),'planning polygons')


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('cache',type=Path)
    args=p.parse_args()
    compare(args.source,args.cache)

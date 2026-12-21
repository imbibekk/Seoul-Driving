"""Reconnect the west bank of Doksan via existing approaches and Geumha Bridge.

The city boundary clips the real junction at the west end. Only the mapped
asphalt of this approach may leave the polygon. The old city polygon is
unaltered and remains the sole criterion for reporting administrative coverage.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import struct

import numpy as np
import shapely as g

from pilot_links import boundary, tile_roads
from pilot_rules import METRO, OUTPUT, graph, digest, classify, EXCLUDED, UNCERTAIN

# Individual approach halves and the two existing one-way bridge spans.
# No unsurveyed road across the river or generic expansion of the city line.
CROSSING = {429690110,1572088797,554872982,1572088794,548685607,
            1030953472,1030953473,1030953471,1431610882,1433544828,
            429690112,1433544827}
BOUNDS = (-8240, 12375, -6800, 13628)


def build(cache, atlas, scratch):
    nodes, arcs = graph(cache)
    n, m = len(nodes), len(arcs)
    ids = {int(k): data for k,data in json.loads((cache/'boundary-nodes.json').read_bytes()).items()}
    source = {way:tags for way,tags,_ in map(json.loads,(cache/'ways.jsonl').open()) if way in ids}
    outline = boundary()
    g.prepare(outline)
    barred = {i for _,_,_,roads in json.loads((cache/'tags.json').read_bytes())['barriers'].values() for i in roads}
    cells = defaultdict(dict)
    for row in atlas.open():
        tile, j, way, _, _, kph, flags, kind, street, *_ = json.loads(row)
        if way not in source or way in barred or flags&1 or tile not in ('-9_12','-8_12','-7_12','-9_13','-8_13','-7_13'):
            continue
        t = source[way]
        if (classify(t)&(EXCLUDED|UNCERTAIN) or t.get('tunnel','no') != 'no'
                or kind not in {'primary','secondary','tertiary','residential','unclassified','living_street'}):
            continue
        if way in CROSSING and t.get('name') not in ('금하로','안양천로',''):
            raise ValueError('Changed OSM approach, review area')
        cells[tile][j] = way, kph

    # A node is a real shared OSM identity or a cut within a single OSM
    # way at a tile boundary. A plan-view crossing is not a junction.
    def identity(way,point):
        x,y = point[:2]
        for node,a,b in ids.get(way,()):
            if (x-a)**2+(y-b)**2<.035**2:
                return node
        return (way, round(x,2),round(y,2))

    anchors = defaultdict(list)
    coords = {}
    for k in np.flatnonzero(np.isin(arcs['way'],list(ids))):
        for side in ['a','b']:
            j = int(arcs[k][side])
            if j not in coords:
                coords[j] = (*nodes['p'][j].tolist(),float(nodes['z'][j]))
            ref = identity(int(arcs['way'][k]),coords[j])
            if j not in anchors[ref]:
                anchors[ref].append(j)
    slots = defaultdict(list)
    added, candidates = [], {}
    def vertex(way,p):
        x,y,z = p
        if not (BOUNDS[0]<x<BOUNDS[2] and BOUNDS[1]<y<BOUNDS[3]):
            return -1
        if not g.contains_xy(outline,x,y) and way not in CROSSING:
            return -1
        ref = identity(way,p)
        for pool in (anchors[ref],slots[ref]):
            for k in pool:
                old = coords[k]
                if abs(z-old[2])<1.4 and math.dist((x,y),old[:2])<.08:
                    return k
        k = n+len(added)
        slots[ref].append(k)
        added.append(p)
        coords[k]=p
        return k

    for tile,j,way,width,speed,flags,lanes,path in tile_roads(cells):
        prev = -1
        for p in path:
            idx = vertex(way,p)
            if prev>=0 and idx>=0 and idx!=prev and max(idx,prev)>=n:
                a,b = coords[prev],coords[idx]
                span = math.dist(a[:2],b[:2])
                cover = g.LineString([a[:2],b[:2]])
                if (.1<=span<=1500 and abs(a[2]-b[2])<=max(1.45,.32*span) and
                        (way in CROSSING or outline.covers(cover))):
                    candidates[prev,idx] = width,speed,flags,lanes,way
                    if not flags&8:
                        candidates[idx,prev] = width,speed,flags,lanes,way
            prev = idx
    incoming = defaultdict(list)
    exits = set()
    for a,b in candidates:
        incoming[b].append(a)
        if b<n:
            exits.add(b)
    keep = set(exits)
    queue = list(keep)
    while queue:
        for j in incoming[queue.pop()]:
            if j not in keep:
                keep.add(j)
                queue.append(j)
    used = sorted(k for k in keep if k>=n)
    remap = {j:n+i for i,j in enumerate(used)}
    links = sorted((remap.get(a,a),remap.get(b,b),*v) for (a,b),v in candidates.items()
                   if (a<n or a in keep) and (b<n or b in keep))
    raw = bytearray(struct.pack('<5I',0x3158504c,n,m,len(used),len(links)))
    for j in used:
        raw.extend(struct.pack('<fff',*coords[j]))
    for link in links:
        raw.extend(struct.pack('<iiffiiQ',*link))
    dest = (cache if scratch else METRO)/'PilotBoundary.bin'
    dest.write_bytes(raw)
    ways = Counter(r[-1] for r in links)
    outside = []
    for j,r in enumerate(links):
        if r[-1] not in CROSSING:
            continue
        a,b = [coords[k if k<n else used[k-n]] for k in r[:2]]
        span = g.LineString([a[:2],b[:2]])
        beyond = span.difference(outline).length
        if beyond:
            outside.append(dict(edge=m+j,way=r[-1],street=source[r[-1]].get('name'),metres=round(beyond,2)))
    report = dict(base_graph=digest(cache/'graph.bin'),source_sha256=digest(atlas),
                  node_sha256=digest(cache/'boundary-nodes.json'),binary_sha256=digest(dest),
                  new_nodes=len(used), directed_edges=len(links), ways=len(ways),
                  departures=sorted(exits),boundary_sections=outside)
    (cache if scratch else OUTPUT).joinpath('Boundary.json').write_text(json.dumps(report,indent=1,ensure_ascii=False)+'\n')
    print(n,m,len(used),len(links),len(ways),len(exits),'sections',len(outside))
    print(Counter(source[k].get('name','') for k in ways).most_common(22))
    if not links or not outside:
        raise ValueError('No surveyed crossing to reconnect')


if __name__=='__main__':
    p = argparse.ArgumentParser()
    p.add_argument('cache',type=Path)
    p.add_argument('atlas',type=Path)
    p.add_argument('--scratch',action='store_true')
    args = p.parse_args()
    build(args.cache,args.atlas,args.scratch)

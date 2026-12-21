"""Resolve overlaps of *inferred solid walls* with documented surface carriageways.

The source footprints remain intact. A small overlay supplies the conservative
residual shape in the shipped renderer and its collision tests. Never carve the
path of a car or remove a surveyed/addressed/multistorey building to pass a drive.
Uses the graph, matched OSM tags, national ITS matches and planning overlay from
the earlier preparation stages. Requires Shapely 2.1 with constrained triangulation.
"""
from __future__ import annotations

import argparse
import hashlib
from collections import Counter
import csv
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from pilot_rules import METRO, OUTPUT, digest, graph
from pilot_planning import load_shapes


def attached(tile):
    data = (METRO/'Real'/(tile+'.bin')).read_bytes()
    magic, n = struct.unpack_from('<ii', data)
    assert magic == 0x52454732
    pos = 8
    protected = set()
    for _ in range(n):
        j, _, h, cut, faces, cover, floors, road, number = struct.unpack_from('<iiffi4B', data, pos)
        pos += 24 + faces*36 + ((road+number)*2+8 if road else 0)
        if h or cut or cover or faces or road or floors:
            protected.add(j)
    assert pos == len(data)
    data = (METRO/'Heights'/(tile+'.bin')).read_bytes()
    for k in range(8, len(data), 36):
        protected.add(struct.unpack_from('<i', data, k)[0])
    return protected


def corridors(cache, source, national):
    nodes, edges = graph(cache)
    points = nodes['p']
    tags = json.loads((cache/'matched.json').read_bytes())
    flags = np.fromfile(METRO/'PilotRules.bin', dtype='u1', offset=20, count=len(edges))
    zones = json.loads((cache/'zones.json').read_bytes())['edges']
    its = json.loads((cache/'its.json').read_bytes())
    regions, sites = load_shapes(source, cache)
    records, shapes = [], []
    for k, match in its.items():
        if k not in zones or match[4] > 8.5 or match[5] < .965:
            continue
        j = int(k)
        arc = edges[j]
        if (arc['flags'] & (2|64|32)) or flags[j] & 35:
            continue
        tag = tags[str(arc['way'])]
        if tag.get('bridge','no') != 'no' or tag.get('tunnel','no') != 'no' or tag.get('layer','0') != '0':
            continue
        # On narrow streets the opposite pavement can be just a few metres
        # away. Require a tighter, same-name national centreline match.
        major = tag['highway'] in {'primary','secondary'} and flags[j] & 4
        if not major and (tag['highway'] not in {'residential','tertiary'} or
                          match[4] > min(2.4, .5*float(arc['width'])) or match[5] < .994):
            continue
        if not tag.get('name') or match[2] != tag['name']:
            continue
        axis = g.LineString([points[arc['a']], points[arc['b']]])
        # Surveyed public roads only. Planning boundaries can shrink a mask
        # but can never extend it or establish public access in isolation.
        half = min(7. if major else 3.2, float(arc['width'])/2.)
        core = axis.buffer(half, quad_segs=4).intersection(g.union_all(sites[zones[k]]))
        if core.is_empty:
            continue
        records.append(dict(edge=j, way=int(arc['way']), road=tag['name'], its=match[0],
                            gap=match[4], alignment=match[5], width_m=round(2*half,2),
                            uq151=[regions[z][0] for z in zones[k]]))
        shapes.append(core)
    from pilot_memorial import reviewed_corridors
    for row, mask in reviewed_corridors(national,nodes,edges,regions,sites):
        records.append(row)
        shapes.append(mask)
    # The mapped Segok access road lacks an OSM name. Preserve the strict
    # general matching criteria and handle this field review separately.
    from pilot_memorial import official
    zone='11680UQ151PS202607220001'
    lot=g.Polygon([[10956.02,12307.18],[10946.67,12319.08],
                   [10941.13,12314.21],[10950.47,12302.34]])
    site,=[sites[j] for j,row in enumerate(regions) if row[0]==zone]
    arc=edges[319491]
    road=g.LineString([points[arc['a']],points[arc['b']]])
    if int(arc['way'])!=431777033 or arc['flags']&(2|32|64) or flags[319491]&35 or \
       not site.covers(lot) or road.intersection(lot).length<6.:
        raise ValueError('Segok access road needs a new review')
    links=official(national,{'1220340900','1220341000'})
    proof=[]
    for key, (meta, line) in sorted(links.items()):
        if meta[2]!='헌릉로590길' or not line.crosses(lot):
            raise ValueError('Recheck both directions through the Segok parcel')
        proof.append(dict(edge=319491 if key=='1220340900' else 319493,way=431777033,
                          road=meta[2],its=key,dated=meta[6],uq151=[zone],
                          crossing_m=round(line.intersection(lot).length,2)))
    surveys = json.loads((OUTPUT/'ParcelPlan.json').read_bytes())
    by_zone = {r[0]:z for r,z in zip(regions,sites,strict=True)}
    lots = {}
    for item in surveys['items']:
        key = item['tag']
        if key in lots or not item['boxes'] or any(k not in surveys['images'] for k in item['boxes']):
            raise ValueError('Missing independent review for '+key)
        if not 0<=item['review']<len(surveys['notes']):
            raise ValueError('Missing survey notes')
        evidence = []
        for edge in item['edges']:
            arc=edges[edge]
            way=int(arc['way'])
            tag=tags[str(way)]
            match=its[str(edge)]
            if (flags[edge]&35 or arc['flags']&(2|32|64|128) or
                    tag.get('bridge','no')!='no' or tag.get('tunnel','no')!='no' or
                    tag.get('layer','0')!='0' or not tag.get('name') or
                    match[2]!=tag['name'] or match[4]>8.5 or match[5]<.965):
                raise ValueError('Review the ground level street at '+key)
            evidence.append(dict(edge=edge,way=way,road=tag['name'],its=match[0],
                gap=match[4],alignment=match[5],dated=match[6],uq151=item['zones']))
        lots[key]=(item,evidence,g.union_all([by_zone[z] for z in item['zones']]),
            g.union_all([g.LineString([points[edges[j]['a']],points[edges[j]['b']]]) for j in item['edges']]))
    from pilot_rechecks import read
    checked=read(national,points,edges,flags,tags,regions,sites)
    if lots.keys() & checked.keys():
        raise ValueError('Conflicting sources for the same footprint')
    return records, shapes, (lot,proof), lots, checked


def review_intersection(record,tile,i,ring,b):
    # Two independent street sources, planning coverage, visual review and
    # unchanged source geometry are necessary together. Protect height,
    # registration, labels and floor records as for every other candidate.
    item,proof,site,streets=record
    key=item['tag']
    raw=hashlib.sha256(json.dumps(ring,separators=(',',':')).encode()).hexdigest()
    coverage=b.intersection(site).area/b.area
    overlap=b.intersection(streets).length
    if (item['tile']!=tile or item['slot']!=i or item['raw_sha256']!=raw or
            not 8.<=b.area<600. or coverage<.90 or overlap<.20):
        raise ValueError('Recheck the inferred footprint '+key)
    evidence=dict(tag=key,plan='ParcelPlan.json',zone_fraction=round(coverage,5),
        axis_intersection_m=round(overlap,3),survey=item['review'])
    return proof,evidence


def surface(parts):
    points, ends, indices = [], [], []
    # Allow multiple separate pieces, each with its own outward facing walls.
    # This cache has no interior holes on the candidate buildings.
    for part in sorted(parts, key=lambda p:-p.area):
        if part.interiors:
            return None
        shell = list(part.exterior.coords)[:-1]
        vertices = {xy: j+len(points) for j,xy in enumerate(shell)}
        triangles = g.get_parts(g.constrained_delaunay_triangles(part))
        if abs(sum(x.area for x in triangles)-part.area) > .001:
            return None
        points.extend(shell)
        ends.append(len(points))
        for tri in triangles:
            ring = list(g.orient_polygons(tri).exterior.coords)
            indices.extend(vertices[v] for v in ring[:3])
    return ends, points, indices


def build(cache, source, blocks, national, scratch=None):
    from pilot_rechecks import limit
    rows, areas, (lot, proof), lots, checked = corridors(cache, source, national)
    reviewed = False
    tree = g.STRtree(areas)
    protected, checks, tally = {}, [], Counter()
    with (OUTPUT/'Origins.csv').open(encoding='utf-8-sig', newline='') as f:
        stops = [r for r in csv.DictReader(f) if r['type']=='bus']
    bus = g.STRtree([g.Point(float(r['x']),float(r['y'])) for r in stops])
    data = bytearray(struct.pack('<II', 0x31545046, 0))
    for line in blocks.open():
        tile, i, tag, h, kind, floors, known, name, typ, ring, holes = json.loads(line)
        if (not tag.startswith('g') or known or name or floors or abs(h-3.2)>.01 or
                typ!='yes' or kind or holes):
            continue
        b = g.Polygon(ring)
        if b.is_empty or not b.is_valid or (b.area < 5 and tag not in checked):
            continue
        hit = sorted(int(k) for k in tree.query(b, predicate='intersects') if b.intersection(areas[k]).area > .1)
        segok = (tile,i,tag)==('10_12',195,'g4478-18')
        parcel=tag in lots
        street=tag in checked
        if not hit and not segok and not parcel and not street:
            continue
        if tile not in protected:
            protected[tile] = attached(tile)
        if i in protected[tile]:
            tally['protected'] += 1
            continue
        if segok:
            if not b.equals_exact(lot,.001):
                raise ValueError('The reviewed source footprint changed')
            mask = lot
            reviewed = True
        elif street:
            mask,support,note=limit(checked[tag],tile,i,ring,b)
            # Keep earlier verified clipping at adjacent turns and tile edges.
            if hit:
                mask=mask.union(g.union_all([areas[k] for k in hit]))
                support.extend(rows[k] for k in hit)
        elif parcel:
            support,note=review_intersection(lots.pop(tag),tile,i,ring,b)
            mask=b
        else:
            mask = g.union_all([areas[k] for k in hit])
        result = b.difference(mask)
        if b.area-result.area < .8:
            tally['minor'] += 1
            continue
        # Keep all usable residual components. Avoid making artificial metre-wide
        # sliver buildings. Leave large unresolved conflicts in the obstacle map.
        parts = [p for p in g.get_parts(g.set_precision(result,.01))
                 if p.geom_type=='Polygon' and p.area>=3. and not p.buffer(-.37).is_empty]
        remaining = sum(p.area for p in parts)
        nearby = sorted(stops[int(k)]['id'] for k in bus.query(b, predicate='dwithin', distance=13.))
        if street and remaining>0. and result.area-remaining<=max(5.,b.area*.12):
            action='trim'
        elif street and ((result.is_empty and b.area<=22.) or 'residual_sliver_m2' in note):
            parts,remaining,action=[],0.,'withhold_solid'
        elif remaining >= max(.18*b.area,8.) and result.area-remaining <= max(5., b.area*.12):
            action = 'trim'
        elif (segok or parcel) and result.is_empty:
            # VWorld aerial check shows road pavement at centroid and
            # across the disputed instance. No inference for neighbours.
            parts, remaining, action = [], 0., 'withhold_solid'
        elif b.area<=18 and result.area<=b.area*.16:
            # Fallback polygons fully inside an operating road are insufficient
            # evidence for a solid house. Keep transit furniture independent.
            parts, remaining, action = [], 0., 'withhold_solid'
        else:
            tally['ambiguous'] += 1
            continue
        geometry = surface(parts)
        if geometry is None:
            tally['ambiguous'] += 1
            continue
        ends, points, indices = geometry
        x, y = map(int, tile.split('_'))
        data.extend(struct.pack('<iiii4fiii', x,y,i,len(ring),*b.bounds,len(ends),len(points),len(indices)))
        data.extend(np.array(ends,dtype='<i4').tobytes())
        data.extend(np.array(points,dtype='<f4').tobytes())
        data.extend(np.array(indices,dtype='<i4').tobytes())
        tally[action] += 1
        checks.append(dict(tile=tile, index=i, source=tag, action=action, area_m2=round(b.area,2),
                           remaining_m2=round(remaining,2), pieces=len(ends), nearby_bus=nearby,
                           roads=proof if segok else support if (parcel or street) else [rows[j] for j in hit]))
        if street:
            del checked[tag]
        if parcel or street:
            checks[-1]["review"]=note
        if segok:
            checks[-1]['review']=dict(
                source='MOLIT GIS building file AL_D010 20261109, Gangnam Segok-dong 258, 2011-02-07 source field A28. No building register attributes.',
                evidence='Cached VWorld aerial, z17 x111812 y50805, near pixel (24,64). Visible through road east of the roundabout. Capture date unknown.',
                aerial_sha256='bb7e9586ba483df76fda4a25b5c38180a7ae232a683516549e48897a968d5dbf',
                site_coverage=1.,coordinate=[127.1010896,37.4634115])
    if checked:
        raise ValueError('Unresolved street checks '+str(sorted(checked)))
    if lots:
        raise ValueError('Protected or missing source footprints: '+str(sorted(lots)))
    if not reviewed:
        raise ValueError('No longer an unprotected, unclassified Segok footprint')
    struct.pack_into('<I',data,4,len(checks))
    if scratch is not None:
        scratch.mkdir(exist_ok=True,parents=True)
    out = (scratch or METRO)/'PilotFootprints.bin'
    out.write_bytes(data)
    report = dict(national_sha256=digest(national/'roads.jsonl'), blocks_sha256=digest(blocks), planning_sha256=digest(source),
                  overlay_sha256=digest(out), summary=dict(tally), changes=checks,
                  parcel_sha256=digest(OUTPUT/'ParcelPlan.json'))
    if (OUTPUT/'StreetReview.json').is_file():
        report['street_sha256']=digest(OUTPUT/'StreetReview.json')
    ((scratch or OUTPUT)/'Footprints.json').write_text(json.dumps(report,ensure_ascii=False,indent=1)+'\n')
    print(tally, len(checks), len(rows), Counter(d['roads'][0]['road'] for d in checks).most_common(10))


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache',type=Path)
    parser.add_argument('source',type=Path,help='The UQ151 zip used by pilot_planning.py')
    parser.add_argument('blocks',type=Path,help='Source blocks.jsonl from the atlas import')
    parser.add_argument("--its",type=Path,required=True)
    parser.add_argument("--scratch",type=Path)
    args = parser.parse_args()
    build(args.cache,args.source,args.blocks,args.its,args.scratch)

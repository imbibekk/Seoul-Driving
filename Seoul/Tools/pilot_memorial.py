"""Reconstruct the public Heonhwa Tunnel between Yangjae-daero 12-gil and the memorial park.

Use an --approaches graph in cache/graph.bin. Only the existing node at
the portal is joined. Original tile roads are retired where their grade is
replaced. Never cut the hillside above the covered span.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from pilot_rules import METRO, OUTPUT, digest, graph

INBOUND, TUNNEL, ENTRY = 375713525, 375713526, 375713527
CIRCLE, EXIT = 522807296, 522807293
ITS_EXIT = ['1210174901','1210121201','1210033604','1210033705','1210120600']
ITS_PORTAL = ['1210174900','1210175000','1210175100','1210175200','1210175300','1210175400']


def official(its, required):
    lines = {}
    for line in (its/'roads.jsonl').open():
        _, meta, geom = json.loads(line)
        if meta[0] in required:
            if meta[0] in lines or meta[1]!=1 or meta[5]!='0':
                raise ValueError('Review ITS class before rebuilding the road')
            lines[meta[0]] = (meta, g.from_wkb(geom))
    if set(lines)!=set(required):
        raise ValueError('Unrecognized national node-link release')
    return lines


def reviewed_corridors(its, nodes, edges, regions, sites):
    """Independently mapped single-lane exit, with no OSM street name.
    The national chain corroborates the counterclockwise direction
    through the roundabout with shared endpoints. Its simplified circle has a smaller
    radius than OSM. This check is kept separate from same-name matches.
    """
    national = official(its, ITS_EXIT)
    chain = [national[key][1] for key in ITS_EXIT]
    for i,key in enumerate(ITS_EXIT):
        meta = national[key][0]
        if meta[2]!='양재대로12길' or meta[4]!='000':
            raise ValueError('Unverified exit')
        if i and g.Point(chain[i-1].coords[-1]).distance(g.Point(chain[i].coords[0]))>.15:
            raise ValueError('Disconnected exit')
    path = g.union_all(chain)
    tree = g.STRtree(sites)
    for k in np.where(np.isin(edges['way'],[CIRCLE,EXIT]))[0]:
        e = edges[k]
        if not e['flags']&8 or e['flags']&(2|32|64|128):
            raise ValueError('Changed rotary')
        axis = g.LineString(nodes['p'][[e['a'],e['b']]])
        # The final part of the exit diverges from this chain. Do not extend
        # the correction beyond the independently evidenced portion.
        gap = max(path.distance(p) for p in g.points(g.get_coordinates(g.segmentize(axis,1.))))
        if gap>8.5:
            continue
        full = axis.buffer(min(3.2,float(e['width'])/2.),quad_segs=6)
        selection = sorted(tree.query(full,predicate='intersects'))
        mask = full.intersection(g.union_all(sites[selection]))
        if mask.is_empty:
            continue
        ids = [key for key,v in zip(ITS_EXIT,chain) if v.distance(axis)<8.6]
        row = dict(edge=int(k), way=int(e['way']), road='양재대로12길',
                   its=ids, gap=round(gap,3), width_m=round(float(e['width']),2),
                   method='reviewed one-way rotary chain, OSM surface inside UQ151',
                   uq151=[regions[z][0] for z in selection])
        yield row, mask

def build(cache, atlas, its, scratch):
    from connection_build import (OPEN, BORE, packed_roads, land, smooth, unit,
                                  right, opening_mesh, write_surfaces)
    from pilot_links import boundary
    nodes, edges = graph(cache)
    if np.any(edges['way']==TUNNEL) or np.any(edges['way']==ENTRY):
        raise ValueError('Start with the graph through --approaches')
    targets = {INBOUND, TUNNEL, ENTRY}
    def chosen(path):
        keys = tuple('['+str(k)+',' for k in targets)
        return [json.loads(s) for s in path.open() if s.startswith(keys)]
    ids = dict(chosen(cache/'refs.jsonl'))
    raw = {k:(tag,g.LineString(p)) for k,tag,p in chosen(cache/'ways.jsonl')}
    if set(raw)!=targets or ids[INBOUND][-1]!=ids[TUNNEL][0] or ids[TUNNEL][-1]!=ids[ENTRY][0]:
        raise ValueError('Portal joins must share OSM node IDs')
    for tag, line in raw.values():
        if (tag['highway']!='service' or tag.get('oneway','no')!='no' or tag['car'] not in ('yes','') or
                not boundary().covers(line)):
            raise ValueError('Recheck access')
    if raw[TUNNEL][0].get('tunnel')!='yes' or not 350<raw[TUNNEL][1].length<367:
        raise ValueError('Check tunnel survey')
    # Both government directions must agree with the existence, location,
    # length and orientation of the bore. Keep the original OSM axis.
    authority = official(its, ITS_PORTAL)
    checks = []
    for j,key in enumerate(ITS_PORTAL):
        meta, curve = authority[key]
        way = (INBOUND,TUNNEL,ENTRY)[j//2]
        geom = raw[way][1]
        rev = geom.project(g.Point(curve.coords[-1])) < geom.project(g.Point(curve.coords[0]))
        gap = float(g.hausdorff_distance(curve, geom, densify=.12))
        ends = np.array(curve.coords)[[0,-1]]
        if rev:
            ends=ends[::-1]
        osm_ends=np.array(geom.coords)[[0,-1]]
        endpoint_error=float(np.max(np.linalg.norm(ends-osm_ends,axis=1)))
        if way==TUNNEL:
            # ITS supplies straight two-point chords here, one per direction.
            # They establish portal location and direction, not the bends.
            # Preserve the six OSM vertices and report the interior discrepancy.
            if (meta[4]!='004' or not 350<curve.length<370 or len(curve.coords)!=2 or
                    endpoint_error>13. or np.dot(unit(ends[1]-ends[0]),unit(osm_ends[1]-osm_ends[0]))<.998 or meta[3]!=40):
                raise ValueError('Tunnel not corroborated')
        checks.append(dict(id=key,way=way,reverse=bool(rev),class_code=meta[4],lanes=meta[1],
                           speed_kmh=meta[3],updated=meta[6],length_m=round(curve.length,2),
                           max_endpoint_gap_m=round(endpoint_error,2),vertices=len(curve.coords),hausdorff_m=round(gap,2)))
    if any(checks[i]['reverse']==checks[i+1]['reverse'] for i in [0,2,4]):
        raise ValueError('Missing opposing lane')
    fragments = []
    for line in (atlas/'roads.jsonl').open():
        if not any(str(i) in line for i in [INBOUND,ENTRY]):
            continue
        tile,j,way,width,lanes,limit,flags,kind,name,*_ = json.loads(line)
        if way not in targets:
            continue
        points = packed_roads(tile)[j]
        assert way!=TUNNEL and lanes==2 and width==6.4 and flags&10==0
        assert max(raw[way][1].distance(g.Point(p)) for p in points)<.035
        fragments.append((way,tile,j,points))
    if len(fragments)!=3:
        raise ValueError('Unexpected tile splits')
    front, back, retired = [], [], []
    for way,tile,j,points in sorted(fragments,key=lambda q:q[:2]):
        if way==INBOUND:
            last = len(points)-1
            if front:
                assert np.linalg.norm(front[-1]-points[0])<.01
            front.extend(points[1 if front else 0:])
        else:
            last = 3
            back = points[:last+1]
            tail = points[last:]
        retired.append((*map(int,tile.split('_')),j,1,last,*points[0],*points[last],way))
    front = np.array(front)
    chain = np.array(raw[TUNNEL][1].coords)
    chain[0], chain[-1] = front[-1], back[0]
    approach = np.flatnonzero(edges['way']==INBOUND)
    verts = np.unique(np.r_[edges['a'][approach],edges['b'][approach]])
    portal = [int(j) for j in verts if np.linalg.norm(nodes['p'][j]-front[-1])<.04]
    if len(portal)!=1 or len(verts)!=len(front):
        raise ValueError('Unverified entrance')
    # This is an inferred vertical profile. The terrain DEM represents the
    # hill, not pavement. Keep cover over the vault and tie both approaches
    # into the tile road at their original elevation.
    mouth = np.minimum(land(np.array([chain[0],chain[-1]]))-6.40, [14.15,15.05])
    heights = [land(front[[0]])[0], *mouth, land(back[[-1]])[0]]
    spans = []
    for j, (way,p) in enumerate([(INBOUND,front),(TUNNEL,chain),(ENTRY,back)]):
        q = np.array(g.segmentize(g.LineString(p),2.85).coords)
        d = smooth(q)
        z = np.interp(d, [0.,d[-1]], heights[j:j+2])
        if np.abs(np.diff(z)/np.diff(d)).max()>.098:
            raise ValueError('Profile requires survey')
        spans.append(dict(way=way,kind=(BORE if j==1 else OPEN),q=q,d=d,z=z,normal=right(unit(np.gradient(q,axis=0))),
                          one=False,limit=40,width=6.4,lanes=2,edge=3.91,facility=''))
    for a,b in zip(spans,spans[1:]):
        normal=unit(a['normal'][-1]+b['normal'][0])
        a['normal'][-1]=b['normal'][0]=normal
    bore=spans[1]
    cover=min(np.min(land(bore['q']+side*bore['normal'])-bore['z']) for side in [-3.91,0.,3.91])
    if cover<5.1:
        raise ValueError('Insufficient terrain cover')
    tiles,holes = opening_mesh(spans)
    if holes.intersects(g.Point(chain[2])):
        raise ValueError('Unexpected terrain cut over tunnel')
    mesh=write_surfaces(spans,retired,tiles)
    added, links = [], []
    start=portal[0]
    for way,xy,alt,flag in ((TUNNEL,bore['q'],bore['z'],64|32|16),(ENTRY,spans[2]['q'],spans[2]['z'],64|16),
                            (ENTRY,tail,land(tail),16)):
        for point,h in zip(xy[1:],alt[1:]):
            j=len(nodes)+len(added)
            added.append((*point,h))
            for a,b in [(start,j),(j,start)]:
                links.append((a,b,6.4,40./3.6,flag,2,way))
            start=j
    data=bytearray(struct.pack('<5I',0x3158504c,len(nodes),len(edges),len(added),len(links)))
    for row in added:
        data.extend(struct.pack('<fff',*row))
    for row in sorted(links):
        data.extend(struct.pack('<iiffiiQ',*row))
    if scratch:
        scratch.mkdir(exist_ok=True,parents=True)
    dest=scratch or METRO
    (dest/'PilotMemorial.bin').write_bytes(data)
    (dest/'PilotBore.bin').write_bytes(mesh)
    report=dict(road='서울추모공원 진입도로 · 헌화터널', city='https://news.seoul.go.kr/citybuild/archives/200725',
                design_m=360, osm_length_m=round(raw[TUNNEL][1].length,2), lanes=2,
                method='OSM centreline and shared nodes. 6.4 m carriageway from adjoining tile roads. Inferred grade, lining and portal geometry.',
                portal_nodes=[ids[TUNNEL][0],ids[TUNNEL][-1]], elevation_m=[round(v,3) for v in heights],
                min_surface_to_lane_m=round(cover,3),national=checks,model_headroom_m=4.67,
                new_nodes=len(added),directed_edges=len(links),cut_cells=sum(len(v['cells']) for v in tiles.values()),
                input_sha256={'graph':digest(cache/'graph.bin'),'its':digest(its/'roads.jsonl'),'nodes':digest(cache/'refs.jsonl')},
                files={name:digest(dest/name) for name in ('PilotMemorial.bin','PilotBore.bin')})
    ((scratch or OUTPUT)/'Memorial.json').write_text(json.dumps(report,ensure_ascii=False,indent=1)+'\n')
    print(report['road'],report['osm_length_m'],report['elevation_m'],report['min_surface_to_lane_m'],len(links))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ['cache','atlas','its']:
        parser.add_argument(name,type=Path)
    parser.add_argument('--scratch',type=Path)
    values=parser.parse_args()
    build(values.cache,values.atlas,values.its,values.scratch)

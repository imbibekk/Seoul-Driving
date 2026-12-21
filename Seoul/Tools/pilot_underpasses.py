"""Recover short public road bores missing from the tile renderer and its lane graph.
Endpoints must be the same OSM *nodes* as roads already present. Do not snap across gaps.
"""
import argparse
import collections
import json
import math
from pathlib import Path
import struct

import numpy as np
import shapely as g

from connection_build import OPEN, RAIL, smooth, unit, right, land, opening_mesh, write_surfaces
from pilot_links import boundary
from pilot_rules import METRO, OUTPUT, graph, digest, classify, EXCLUDED, UNCERTAIN


def buildings(footprint, tiles):
    x, y, u, v = footprint.bounds
    for i in range(math.floor(x/1000), math.floor(u/1000)+1):
        for j in range(math.floor(y/1000), math.floor(v/1000)+1):
            path = tiles/f'{i}_{j}.json'
            if not path.exists():
                return True
            for item in json.loads(path.read_bytes())['buildings']:
                ring = np.asarray(item['ring'])
                if (np.min(ring[:,0]) > u or np.max(ring[:,0]) < x or
                    np.min(ring[:,1]) > v or np.max(ring[:,1]) < y):
                    continue
                parcel = g.Polygon(ring, item.get('holes') or [])
                if parcel.intersects(footprint):
                    return True
    return False


def compile_roads(cache, tiles):
    nodes, edges = graph(cache)
    pts, z = nodes['p'], nodes['z']
    sources = set(edges['way'].tolist())
    by_way = collections.defaultdict(dict)
    for node, coord, hits in json.loads((cache/'portals.json').read_bytes()):
        for way, k in hits:
            by_way[way][k] = (node, coord, {a for a, _ in hits if a != way and a in sources})
    blocked = {a for _, _, _, ways in json.loads((cache/'tags.json').read_bytes())['barriers'].values() for a in ways}
    lines = g.linestrings(np.stack([pts[edges['a']],pts[edges['b']]],axis=1))
    index = g.STRtree(lines)
    border = boundary()
    # Keep the original point IDs and a direction for each leg.
    accepted, rejected, extra, links, spans, occupied = [], [], [], [], [], []
    def anchor(way, k, loc, pointing):
        if k not in by_way[way]:
            return None
        ref, mapped, adjacent = by_way[way][k]
        if math.dist(mapped,loc) > .01:
            return None
        options = []
        for edge in index.query(g.Point(loc), predicate='dwithin', distance=.03):
            row = edges[edge]
            if row['way'] not in adjacent or row['flags'] & (1|32|64):
                continue
            for a,b in ((row['a'],row['b']),(row['b'],row['a'])):
                if math.dist(pts[a],loc) < .03:
                    dot = float(unit(pts[b]-pts[a]) @ pointing)
                    if dot > .68:
                        options.append((-dot, int(a), int(edge)))
        if not options or len(set(op[1] for op in options)) != 1:
            return None
        _, vertex, arc = min(options)
        return ref, vertex, arc

    for raw in (cache/'ways.jsonl').open():
        way, t, shape = json.loads(raw)
        if way in sources or t.get('tunnel') != 'yes' or not t.get('name'):
            continue
        if (classify(t) & (EXCLUDED|UNCERTAIN) or way in blocked or
                t['highway'] not in {'secondary','primary','tertiary','residential','unclassified'} or
                t.get('oneway:motorcar', t.get('oneway:motor_vehicle', t.get('oneway','no'))) not in ('no','0','false')):
            continue
        line = g.LineString(shape)
        if not 8. < line.length < 96. or not border.contains(line):
            continue
        def skip(why):
            rejected.append(dict(way=way,name=t['name'],reason=why))
        p = np.asarray(shape)
        start = anchor(way,0,p[0],unit(p[0]-p[1]))
        end = anchor(way,len(p)-1,p[-1],unit(p[-1]-p[-2]))
        if start is None or end is None or start[1] == end[1]:
            skip('unverified or ambiguous portal')
            continue
        a,b = start[1],end[1]
        approach = edges[[start[2],end[2]]]
        if np.any(approach['flags'] & 8):
            skip('incompatible direction')
            continue
        # Preserve every original interior vertex. Interpolate only grade and tessellation.
        p[0],p[-1] = pts[a],pts[b]
        if min(np.linalg.norm(np.diff(p,axis=0),axis=1)) < .2:
            skip('duplicate vertex')
            continue
        q = np.asarray(g.segmentize(g.LineString(p), 2.9).coords)
        d = smooth(q)
        h = np.interp(d,[0,d[-1]],z[[a,b]])
        if abs(z[a]-z[b]) > d[-1]*.115 or np.max(abs(land(q)-h))>1.65:
            skip('grade needs an independent vertical profile')
            continue
        lane_tag = t.get('lanes','')
        count = int(lane_tag) if lane_tag.isdigit() else int(min(approach['lanes']))
        if not 2 <= count <= 8:
            skip('unverified lane group')
            continue
        width = round(min(float(min(approach['width'])),count*3.55),2)
        if width < 2.65*count:
            skip('approach too narrow for lane count')
            continue
        edge = width*.5+.62
        normal = right(unit(np.gradient(q,axis=0)))
        footprint = g.Polygon(np.vstack((q-normal*edge,(q+normal*edge)[::-1])))
        if not footprint.is_valid or any(other.intersects(footprint) for other in occupied):
            skip('overlapping structures')
            continue
        crossing = None
        for k in index.query(footprint,predicate='intersects'):
            src,dst = int(edges['a'][k]),int(edges['b'][k])
            if a in (src,dst) or b in (src,dst):
                if lines[k].intersection(footprint).length < 1.:
                    continue
            crossing = int(edges['way'][k])
            break
        if crossing or buildings(footprint,tiles):
            skip(f'check existing road {crossing}' if crossing else 'structure within portal envelope')
            continue
        speed = min(50,round(float(min(approach['speed']))*3.6))
        if t.get('maxspeed','').isdigit():
            speed = min(speed,int(t['maxspeed']))
        if not 13 <= speed <= 50:
            skip('check speed limit')
            continue
        mid = len(nodes)+len(extra)
        extra.extend([(*p,zz) for p,zz in zip(q[1:-1],h[1:-1])])
        ids = [a,*range(mid,mid+len(q)-2),b]
        flags = 64|32|16|(4 if t['highway'] in {'secondary','primary'} else 0)
        for src,dst in zip(ids,ids[1:]):
            for u,v in ((src,dst),(dst,src)):
                links.append((u,v,width,speed/3.6,flags,count,way))
        occupied.append(footprint)
        spans.append(dict(way=way,kind=RAIL,facility='',q=q,normal=normal,z=h,d=d,one=False,
                          limit=speed,lanes=count,width=width,edge=edge))
        accepted.append(dict(way=way,name=t['name'],osm_nodes=[start[0],end[0]],vertices=[a,b],
                             attached_ways=list(map(int,approach['way'])),length_m=round(d[-1],3),
                             model_width_m=width,lanes=count,lanes_source='OSM' if lane_tag.isdigit() else 'approaches',
                             speed_cap_kmh=speed,source=t,vertices_xy=shape))
    if not spans:
        raise ValueError('No verifiable public underpasses')
    # Shallow cut-and-cover portals. Clip the terrain cells under these modeled
    # shells only, leaving streets outside the cut intact.
    cuts,_ = opening_mesh([dict(v,kind=OPEN) for v in spans])
    (METRO/'PilotSurfaces.bin').write_bytes(write_surfaces(spans,[],cuts))
    buf = bytearray(struct.pack('<5I',0x3158504c,len(nodes),len(edges),len(extra),len(links)))
    for row in extra:
        buf.extend(struct.pack('<fff',*row))
    for row in sorted(links):
        buf.extend(struct.pack('<iiffiiQ',*row))
    (METRO/'PilotCrossings.bin').write_bytes(buf)
    result = dict(accepted=accepted,rejected=rejected,added_nodes=len(extra),directed_edges=len(links),
                  note='Geometry and shared nodes from OpenStreetMap. Heights interpolate the game terrain. Shells, clearance, widths and lighting are modeled.',
                  digests={v:digest(METRO/v) for v in ('PilotSurfaces.bin','PilotCrossings.bin')})
    (OUTPUT/'Underpasses.json').write_text(json.dumps(result,ensure_ascii=False,indent=1)+'\n')
    print(len(accepted),'accepted',len(rejected),'withheld',len(links),'links')
    print(', '.join(v['name'] for v in accepted))
    for row in rejected:
        if row['way'] in (370736544,590233055,590233099,311725630):
            print(row)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache',type=Path,help='Graph after public feeders, before supplemental bores')
    parser.add_argument('tiles',type=Path,help='Source building tile directory')
    opt = parser.parse_args()
    compile_roads(opt.cache,opt.tiles)

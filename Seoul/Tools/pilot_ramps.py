"""Join one-way ramp segments drawn in the city tiles but lost to the importer's
0.7-lane fallback. Never overwrite tagged widths. Derive a one-lane model only when
the mapped topology, access, elevation and contiguous rendered surface all agree.
"""
import argparse
import collections
import json
import math
from pathlib import Path
import struct

import numpy as np
import shapely as g

from connection_build import land
from pilot_links import boundary
from pilot_rules import METRO, OUTPUT, graph, digest, classify, EXCLUDED, UNCERTAIN
from pilot_underpasses import buildings


def join(cache, atlas, tiles):
    nodes, arcs = graph(cache)
    pts = nodes['p']
    border = boundary()
    known = set(arcs['way'].tolist())
    all_refs = json.loads((cache/'ramp_nodes.json').read_bytes())
    portals = {node:(p, set(v[0] for v in entries)) for node,p,entries in
               json.loads((cache/'portals.json').read_bytes())}
    barred = {way for _,_,_,values in json.loads((cache/'tags.json').read_bytes())['barriers'].values()
              for way in values}
    raw = {}
    for row in (cache/'ways.jsonl').open():
        way,t,xy = json.loads(row)
        if way in known or way in barred or t.get('oneway') != 'yes' or t.get('bridge','no') != 'no':
            continue
        if t.get('tunnel','no') != 'no' or t.get('layer','0') != '0' or classify(t)&(EXCLUDED|UNCERTAIN):
            continue
        if t['highway'] not in {'primary_link','secondary_link','tertiary_link','motorway_link','trunk_link'}:
            continue
        refs, attrs = all_refs[str(way)]
        if any(k in attrs for k in ('width','width:carriageway','maxwidth','maxwidth:physical','lanes','lanes:forward','maxheight')):
            continue
        if len(refs) == len(xy) and len(set(refs)) == len(refs):
            raw[way] = (t,xy,refs)
    pieces = collections.defaultdict(list)
    for row in atlas.open():
        tile,idx,way,width,lanes,_,flags,_,_,p,*_ = json.loads(row)
        if way in raw and abs(width-2.24)<.001 and lanes==1 and flags&8 and not flags&3:
            pieces[way].append((tile,idx,g.LineString(p)))
    local = g.STRtree(g.points(pts))
    candidate_ids = set()
    for way in pieces:
        for ref in raw[way][2]:
            candidate_ids.update(portals[ref][1])
    attached = collections.defaultdict(set)
    for i in np.flatnonzero(np.isin(arcs['way'],list(candidate_ids))):
        for k in ('a','b'):
            attached[int(arcs[k][i])].add(int(arcs['way'][i]))
    def node_at(ref):
        point, near = portals[ref]
        choices = [int(j) for j in local.query(g.Point(point),predicate='dwithin',distance=.03)
                   if near.intersection(attached[j]) and abs(nodes['z'][j]-float(land(np.array(point))))<.24]
        return choices[0] if len(choices)==1 else -1
    added, links, paints, info = [], [], [], []
    reasons = {}
    def select(way, parts):
        t,xy,refs = raw[way]
        shape = g.LineString(xy)
        if not border.contains(shape) or not 2. < shape.length < 800.:
            return 'bounds'
        if g.hausdorff_distance(shape,g.union_all([part for _,_,part in parts]),densify=.2) > .035:
            return 'incomplete tile coverage'
        anchors = [node_at(ref) for ref in refs]
        if min(anchors[0],anchors[-1]) < 0:
            return 'unconnected or ambiguous endpoint'
        if any(j < 0 and portals[ref][1].intersection(known) for j,ref in zip(anchors,refs)):
            return 'ambiguous intermediate junction'
        if buildings(shape.buffer(1.62,cap_style='flat'),tiles):
            return 'building footprint'
        local_ids, xyz = [anchors[0]], []
        for a,b,j in zip(xy,xy[1:],anchors[1:]):
            length = math.dist(a,b)
            if length < .31:
                return 'duplicate point'
            count = max(2,math.ceil(length/15.))
            for i in range(1,count+1):
                if i==count and j>=0:
                    local_ids.append(j)
                else:
                    q = np.array(a)+(np.array(b)-a)*i/count
                    local_ids.append(len(nodes)+len(added)+len(xyz))
                    xyz.append((*q,float(land(q))))
        def height(j):
            return nodes['z'][j] if j<len(nodes) else xyz[j-len(nodes)-len(added)][2]
        def planar(j):
            return pts[j] if j<len(nodes) else xyz[j-len(nodes)-len(added)][:2]
        if any(abs(height(a)-height(b))>.16*math.dist(planar(a),planar(b))
               for a,b in zip(local_ids,local_ids[1:])):
            return 'grade'
        tagged = t.get('maxspeed','')
        cap = int(tagged) if tagged.isdigit() else 30
        if cap < 13:
            return 'speed'
        bits = 8 | (16 if tagged.isdigit() else 0)
        added.extend(xyz)
        links.extend((a,b,3.2,min(40,cap)/3.6,bits,1,way) for a,b in zip(local_ids,local_ids[1:]))
        for tile,j,_ in parts:
            x,y = map(int,tile.split('_'))
            paints.append((x,y,j))
        info.append(dict(way=way,street=t.get('name',''),class_osm=t['highway'],node_ids=refs,
                         anchors=anchors,xy=xy,tiles=[[tile,j] for tile,j,_ in parts],
                         max_kmh=min(cap,40),width_m=3.2))
        return None

    for way,parts in sorted(pieces.items()):
        reason = select(way,parts)
        if reason:
            reasons[way] = reason
    assert links and len(paints)==len(set(paints))
    buf = bytearray(struct.pack('<5I',0x3158504c,len(nodes),len(arcs),len(added),len(links)))
    for a in added:
        buf.extend(struct.pack('<fff',*a))
    for a in sorted(links):
        buf.extend(struct.pack('<iiffiiQ',*a))
    (METRO/'PilotRamps.bin').write_bytes(buf)
    mesh = bytearray(struct.pack('<2I',0x31575052,len(paints)))
    for row in sorted(paints):
        mesh.extend(struct.pack('<iii',*row))
    (METRO/'PilotWidths.bin').write_bytes(mesh)
    report = dict(note='The original importer uses 0.7 x 3.2 m if both lanes and width are missing. Use the standard game estimate for one lane on verified one-way connectors. Width is modeled.',
                  accepted=info,rejected=reasons,vertices=len(added),directed=len(links),
                  files={key:digest(METRO/key) for key in ('PilotRamps.bin','PilotWidths.bin')})
    (OUTPUT/'Ramps.json').write_text(json.dumps(report,ensure_ascii=False,separators=(',',':'))+'\n')
    print(len(info),'ways',len(links),'arcs',len(paints),'tiles.',collections.Counter(reasons.values()))
    print('Central-ro ramp:',reasons.get(472042755,'included' if any(r['way']==472042755 for r in info) else 'absent'))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('atlas',type=Path)
    p.add_argument('tiles',type=Path)
    args = p.parse_args()
    join(args.cache,args.atlas,args.tiles)

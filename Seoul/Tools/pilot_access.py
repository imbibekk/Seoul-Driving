"""Find missing approaches on public streets already present in rendered tiles.

Start with the graph after PilotBoundary. Only shared OSM node IDs or a
tile break within one way can join edges. A bridge can connect only at a
compatible elevation. Candidate exits still have to pass the turn planner,
source comparison, drivable clearance and independent Unreal collision run.
"""
from __future__ import annotations
import argparse
from collections import defaultdict,Counter
import csv
import heapq
import json
import math
from pathlib import Path
import struct
import numpy as np
import shapely as g
from pilot_rules import digest, graph, classify, EXCLUDED, UNCERTAIN, NO_START, REVERSE, HAZARD, METRO, OUTPUT
from pilot_links import tile_roads, boundary


def read(path):
    return list(csv.DictReader(path.open(encoding='utf-8-sig')))


def load_raw(cache):
    ways, index = {}, defaultdict(list)
    with (cache/'refs.jsonl').open() as stream, (cache/'ways.jsonl').open() as src:
        for source,ref in zip(src,stream,strict=True):
            way,tags,pts = json.loads(source)
            actual,refs = json.loads(ref)
            if way!=actual or len(pts)!=len(refs):
                raise ValueError('Original junction identity mismatch')
            ways[way]=tags
            for (x,y),node in zip(pts,refs):
                index[way].append((x,y,node))
    def identify(way,x,y):
        for a,b,k in index[way]:
            if abs(x-a)<.035 and (x-a)**2+(y-b)**2<.035**2:
                return k
        # An artificial tile break is internal to this OSM way.
        return (way,round(x,2),round(y,2))
    return ways,identify


def assemble(cache, atlas):
    nodes, edges = graph(cache)
    n,m = len(nodes),len(edges)
    seen = set(map(int,edges['way']))
    src,identify = load_raw(cache)
    outline = boundary()
    g.prepare(outline)
    barred = {i for _,_,_,links in json.loads((cache/'tags.json').read_bytes())['barriers'].values() for i in links}
    anchors,slots = defaultdict(list),defaultdict(list)
    coords = [(*p,z) for p,z in zip(nodes['p'].tolist(),nodes['z'].tolist())]
    old = set()
    # Use real endpoints of the same named OSM member in the reference
    # network. Projected road crossings do not supply identity.
    variants = set()
    for j,(a,b,way) in enumerate(zip(edges['a'].tolist(),edges['b'].tolist(),edges['way'].tolist())):
        old.add((a,b))
        for i in (a,b):
            if (i,way) in variants:
                continue
            variants.add((i,way))
            ref=identify(way,*coords[i][:2])
            if i not in anchors[ref]:
                anchors[ref].append(i)
    del variants
    info = defaultdict(dict)
    allowed = {'primary','secondary','tertiary','unclassified','residential','service','living_street',
               'primary_link','secondary_link','tertiary_link','trunk_link','trunk'}
    for tile,j,way,_,_,kph,flags,kind,name,pts in map(json.loads,atlas.open()):
        t=src.get(way)
        if not t or kind not in allowed or flags&1 or way in barred:
            continue
        if classify(t)&(EXCLUDED|UNCERTAIN) or t.get('tunnel','no')!='no':
            continue
        # Some long border ways survive on just one side of a tile. Keep
        # their continuation only when it starts at a missing vertex.
        if way in seen and all(identify(way,x,y) in anchors for x,y in pts):
            continue
        info[tile][j] = (way,kph)

    def vertex(way,p):
        key=identify(way,*p[:2])
        for pool in (anchors.get(key,()),slots[key]):
            for i in pool:
                q=coords[i]
                if abs(p[2]-q[2])<1.4 and math.dist(p[:2],q[:2])<.08:
                    return i
        i=len(coords)
        slots[key].append(i)
        coords.append(p)
        return i

    links={}
    near = outline.buffer(1350)
    g.prepare(near)
    for tile,slot,way,width,speed,flags,lanes,path in tile_roads(info):
        a=-1
        for p in path:
            b=vertex(way,p)
            if a>=0 and a!=b and (a,b) not in old and (b,a) not in old:
                x,y=coords[a],coords[b]
                length=math.dist(x[:2],y[:2])
                if (.25<=length<1400 and abs(x[2]-y[2])<=max(1.4,.31*length)
                        and g.contains_xy(near,*x[:2]) and g.contains_xy(near,*y[:2])):
                    t=src[way]
                    context=g.LineString([x[:2],y[:2]])
                    beyond=0. if outline.covers(context) else context.difference(outline).length
                    attrs=width,speed,flags,lanes,way,length,beyond
                    links[a,b]=attrs
                    if not flags&8:
                        links[b,a]=attrs
            a=b
    print('Assembled',n,m,'graph vertices and edges.',len(links),'candidates',flush=True)
    return n,m,coords,links,src


def reach(n, links, available):
    incoming = defaultdict(list)
    for a,b in links:
        incoming[b].append(a)
    dist = {k:0. for k in incoming if k<n and k in available}
    queue = [(0.,k) for k in sorted(dist)]
    follow = {}
    while queue:
        length,i = heapq.heappop(queue)
        if length!=dist[i]:
            continue
        for a in incoming.get(i,()):
            edge=links[a,i]
            proposed=length+edge[5]+edge[6]*3.
            if proposed<dist.get(a,11500.):
                dist[a]=proposed
                follow[a]=i
                heapq.heappush(queue,(proposed,a))
    return dist,follow


def routes(cache, starts, result, inputs):
    n,m,coords,links,src=inputs
    # Require an ordinary legal exit in the baseline network. This
    # discovery pass does not bypass the stricter downstream turn rules.
    _,edges=graph(cache)
    props=np.fromfile(cache/'PilotRules.bin',dtype='u1',offset=20,count=m)
    available=set(map(int,edges['a'][(props&(EXCLUDED|UNCERTAIN|HAZARD|REVERSE))==0]))
    dist,nextnode=reach(n,links,available)
    keys=[(a,b) for (a,b),edge in links.items() if b in dist and
          not (classify(src[edge[4]])&NO_START) and not edge[2]&2]
    paths=[g.LineString([coords[a][:2],coords[b][:2]]) for a,b in keys]
    index=g.STRtree(paths)
    pins=read(OUTPUT/'Origins.csv')
    baseline=read(starts)
    selected=set()
    report=[]
    for i,(pin,plan) in enumerate(zip(pins,baseline,strict=True)):
        if pin['id']!=plan['id']:
            raise ValueError('Mismatched starting catalogue')
        gap=float(plan['gap'])
        if gap<70. or int(pin['outside']):
            continue
        p=g.Point(float(pin['x']),float(pin['y']))
        options=[]
        for idx in index.query(p,predicate='dwithin',distance=min(160.,gap-18.)):
            a,b=keys[idx]
            length=paths[idx].distance(p)
            score=length+.006*dist[b]
            options.append((score,a,b,length))
        if not options:
            continue
        _,a,b,new=min(options)
        u,v=a,b
        via=[]
        outside=0.
        while True:
            edge=links[u,v]
            selected.add((u,v))
            outside+=edge[-1]
            if not via or via[-1]!=edge[4]:
                via.append(edge[4])
            if v not in nextnode:
                break
            u,v=v,nextnode[v]
        report.append(dict(index=i,id=pin['id'],name=pin['name'],before=gap,near_m=round(new,2),
                    beyond=round(outside,2),ways=via,streets=[src[k].get('name','') for k in via]))
    result.mkdir(exist_ok=True,parents=True)
    (result/'AccessCandidates.json').write_text(json.dumps(report,ensure_ascii=False,indent=1)+'\n')
    print('Potential improvements',len(report),'selected links',len(selected),Counter(r['id'].split('-')[0] for r in report),flush=True)
    outside = Counter(links[p][4] for p in selected if links[p][-1]>.01)
    print('External approaches',len(outside),[(k,src[k].get('name','')) for k in sorted(outside)][:20],flush=True)
    return selected


def description(cache,atlas,inputs,pairs):
    n,m,coords,links,src=inputs
    return dict(graph_sha256=digest(cache/'graph.bin'),tiles_sha256=digest(atlas),
                refs_sha256=digest(cache/'refs.jsonl'),source_sha256=digest(cache/'ways.jsonl'),
                selected=[[a,b,links[a,b][4],round(links[a,b][-1],3)] for a,b in sorted(pairs)])


def emit(cache,atlas,inputs,selected,result):
    n,m,coords,links,src=inputs
    use=set(selected)
    for a,b in selected:
        if (b,a) in links and links[b,a][4]==links[a,b][4]:
            use.add((b,a))
    # If both real endpoints already belong to the graph, retain their
    # identities and add one sample exactly on the original asphalt.
    pieces={}
    midpoint={}
    for a,b in sorted(use):
        key=tuple(sorted((a,b)))
        record=links[a,b][:5]
        if a<n and b<n:
            if key not in midpoint:
                midpoint[key]=len(coords)
                coords.append(tuple((u+v)*.5 for u,v in zip(coords[a],coords[b])))
            c=midpoint[key]
            pieces[a,c]=record
            pieces[c,b]=record
        else:
            pieces[a,b]=record
    interior=sorted({v for pair in pieces for v in pair if v>=n})
    if any(k not in {a for a,b in pieces} for k in interior):
        raise ValueError('Disconnected access road')
    remap={k:n+j for j,k in enumerate(interior)}
    data=bytearray(struct.pack('<5I',0x3158504c,n,m,len(interior),len(pieces)))
    for i in interior:
        data.extend(struct.pack('<fff',*coords[i]))
    for (a,b),edge in sorted(pieces.items()):
        data.extend(struct.pack('<iiffiiQ',remap.get(a,a),remap.get(b,b),*edge))
    result.mkdir(exist_ok=True,parents=True)
    file=result/'PilotAccess.bin'
    file.write_bytes(data)
    ways={links[k][4] for k in use}
    record=description(cache,atlas,inputs,selected)
    record.update(binary_sha256=digest(file),directed_edges=len(pieces),new_nodes=len(interior),
                  ways=[dict(id=k,street=src[k].get('name',''),highway=src[k]['highway'],
                             bridge=src[k].get('bridge','no'),oneway=src[k].get('oneway',''))
                        for k in sorted(ways)])
    (result/'Access.json').write_text(json.dumps(record,ensure_ascii=False,indent=1)+'\n')
    print(len(interior),'new vertices',len(pieces),'directed segments',len(ways),'ways')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('atlas',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--baseline',type=Path,help='Discovery only. Provide pre-access Starts.csv and cache/PilotRules.bin')
    p.add_argument('--explore',action='store_true')
    a=p.parse_args()
    layer=assemble(a.cache,a.atlas)
    if a.explore:
        if not a.baseline:
            p.error('--explore requires --baseline')
        selected=routes(a.cache,a.baseline,a.out,layer)
    else:
        record=json.loads((OUTPUT/'Access.json').read_bytes())
        selected={(i,j) for i,j,way,length in record['selected']}
        for k,v in description(a.cache,a.atlas,layer,selected).items():
            if record[k]!=v:
                raise ValueError('Re-examine changed approaches')
    emit(a.cache,a.atlas,layer,selected,a.out)

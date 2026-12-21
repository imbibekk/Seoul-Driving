"""Apply selected OSM vertex updates to already connected surface streets.

Each junction must have a single, common OSM node on every incident way.
A seam can be interpolated only on one way and retains its old grid axis.
The base lane graph and the surface meshes receive the same coordinates.
Keep link IDs, traffic rules, stop IDs and the original binary files intact.
"""
from __future__ import annotations
import argparse
from collections import defaultdict
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from connection_build import DB, M, N, land, raw
from pilot_rules import graph, digest, OUTPUT, METRO


def tile_road_offsets(data):
    # Byte addresses in the uncompressed Seoul metre grid. Building and
    # furniture buffers are never considered editable road vertices.
    cursor=50816
    def read(fmt):
        nonlocal cursor
        row=struct.unpack_from('<'+fmt,data,cursor)
        cursor+=struct.calcsize('<'+fmt)
        return row
    for _ in range(read('i')[0]):
        _,_,r,c,t=read('fiiii')
        cursor+=4*r+8*c+4*t
    result=[]
    for _ in range(read('i')[0]):
        _,_,_,count=read('fiii')
        result.append((cursor,count))
        cursor+=12*count
    return result


def source(cache,wanted):
    geometry,identity,names={}, {}, {}
    with (cache/'ways.jsonl').open() as shapes,(cache/'refs.jsonl').open() as refs:
        for s,t in zip(shapes,refs,strict=True):
            code,props,points=json.loads(s)
            if code not in wanted:
                continue
            key,nodes=json.loads(t)
            if key!=code or len(nodes)!=len(points) or len(points)<2 or key in geometry:
                raise ValueError('Check OSM source version')
            geometry[key]=np.array(points)
            identity[key]=nodes
            names[key]=props.get('name','')
    if not wanted.issubset(geometry):
        raise ValueError('Missing source way')
    return geometry,identity,names


def relocate(item,q,geometry,identity):
    keys=item['refs']
    positions=[]
    for way in item['ways']:
        ids=identity[way]
        if any(ids.count(k)!=1 for k in keys):
            raise ValueError('An incident road does not share this OSM node')
        ref=geometry[way][[ids.index(k) for k in keys]]
        if len(keys)==1:
            pt=ref[0]
        else:
            a,b=ref
            if len(item['ways'])!=1 or abs(ids.index(keys[1])-ids.index(keys[0]))!=1:
                raise ValueError('This is not a unique seam segment')
            axis=int(np.argmin(abs(q-np.round(q/1000)*1000)))
            if abs(q[axis]-round(q[axis]/1000)*1000)>.40:
                raise ValueError('Expected a vertex on the 1 km tile seam')
            t=(q[axis]-a[axis])/(b[axis]-a[axis])
            if not 0<t<1:
                raise ValueError('Cannot extrapolate from a seam')
            pt=a+(b-a)*t
        positions.append(pt)
    if np.max(np.ptp(positions,axis=0))>.01:
        raise ValueError('Conflicting coordinates for a shared node')
    dst=np.asarray(positions[0],dtype='<f4').astype(float)
    if not .1<np.linalg.norm(dst-q)<8.0 or np.any((q//1000)!=(dst//1000)):
        raise ValueError(f'Unexpected movement at {q} to {dst}')
    return dst


def inspect(cache,plan,buildings,its):
    nodes,edges=graph(cache)
    picks={int(k):v for k,v in plan.items()}
    at=nodes['p'].copy()
    selected=np.array(sorted(picks))
    adj=np.flatnonzero(np.isin(edges['a'],selected)|np.isin(edges['b'],selected))
    if (not len(adj) or min(selected)<0 or max(selected)>=N or max(adj)>=M or
            np.any((edges['flags'][adj]&(2|32|64|128))!=0)):
        raise ValueError('Surface survey includes a graded or supplementary road')
    ways=set(map(int,edges['way'][adj]))
    geometry,identity,names=source(cache,ways)
    touched=defaultdict(set)
    for k in adj:
        for i in ('a','b'):
            touched[int(edges[i][k])].add(int(edges['way'][k]))
    points=[]
    for i,item in picks.items():
        if touched[i]!=set(item['ways']):
            raise ValueError(f'Incomplete junction {i}')
        q=at[i].copy()
        if np.max(abs(q-item['old']))>.003 or abs(land(q)-nodes['z'][i])>.01:
            raise ValueError(f'Unexpected base position {i}')
        new=relocate(item,q,geometry,identity)
        at[i]=new
        points.append(dict(index=i,**item,to=new.round(4).tolist(),shift_m=round(float(np.linalg.norm(q-new)),3),
                           z_m=round(float(land(new)),4),old_z_m=round(float(nodes['z'][i]),4)))
    # Buildings serve as a geometric veto, never as a reason to move walls.
    bounds=set()
    for q in at[selected]:
        for x in range(int((q[0]-240)//1000),int((q[0]+240)//1000)+1):
            for y in range(int((q[1]-240)//1000),int((q[1]+240)//1000)+1):
                bounds.add((x,y))
    polys=[]
    tiles={}
    for x,y in sorted(bounds):
        f=buildings/f'{x}_{y}.json'
        if not f.exists():
            continue
        tiles[f.name]=digest(f)
        for b in json.loads(f.read_bytes())['buildings']:
            polys.append(g.Polygon(b['ring'],b.get('holes') or []))
    tree=g.STRtree(polys)
    # National links are independent observations. Keep both unsigned
    # deviations for the nearest name- and direction-compatible road.
    records,lines=[],[]
    for t in map(json.loads,(its/'roads.jsonl').open()):
        if t[1][5]=='0' and t[1][2] and t[1][4]=='000':
            records.append(t[1])
            lines.append(t[2])
    street=g.STRtree(g.from_wkb(lines))
    checks=[]
    for k in adj.tolist():
        e=edges[k]
        a,b,way=map(int,(e['a'],e['b'],e['way']))
        original=g.LineString(nodes['p'][[a,b]])
        new=g.LineString(at[[a,b]])
        osm=g.LineString(geometry[way])
        def marks(line):
            points=g.line_interpolate_point(line,np.linspace(0.,1.,int(np.ceil(line.length))+1),normalized=True)
            return np.round(g.distance(points,osm).max(),4)
        before,after=map(marks,[original,new])
        u=(at[b]-at[a])/new.length
        dot=float(u@(nodes['p'][b]-nodes['p'][a])/original.length)
        if not .1<new.length<230 or dot<.68 or abs(land(at[a])-land(at[b]))>max(.7,new.length*.285):
            raise ValueError(f'Degenerate link or excessive grade {k}, {a}, {b}, {dot}')
        def clearance(line):
            return round(float(g.distance(line,polys[tree.nearest(line)])),3)
        name=names[way]
        mid=new.interpolate(.5,normalized=True)
        matches=[]
        for j in street.query(mid,predicate='dwithin',distance=14.):
            if name and name!=records[j][2]:
                continue
            line=street.geometries[j]
            d=line.project(mid)
            v=np.diff(np.array([line.interpolate(max(d-2.,0.)).coords[0],line.interpolate(d+2.).coords[0]]),axis=0)[0]
            if v@u<.958*np.linalg.norm(v):
                continue
            matches.append((round(mid.distance(line),3),records[j][0],records[j][2],
                            round(original.interpolate(.5,normalized=True).distance(line),3)))
        entry=dict(edge=k,way=way,a=a,b=b,road=name,osm_before_m=float(before),osm_after_m=float(after),
                   solids_before_m=clearance(original),solids_after_m=clearance(new),national=sorted(matches)[:1])
        checks.append(entry)
    return nodes,edges,at,points,checks,tiles


def encode(cache,atlas,buildings,its,dest):
    config=OUTPUT/'RegistrationPlan.json'
    plan=json.loads(config.read_bytes())
    nodes,edges,at,points,checks,tiles=inspect(cache,plan,buildings,its)
    files=defaultdict(dict)
    have=defaultdict(set)
    wants=defaultdict(dict)
    def add(name,offset,before,after):
        old,new=map(lambda v:struct.pack('<f',v),(before,after))
        if old==new:
            return
        if offset in files[name]:
            raise ValueError('Duplicated address in '+name)
        files[name][offset]=old+new
    for r in checks:
        if (r['solids_after_m']+.001<min(1.60,r['solids_before_m']) or
                r['osm_after_m']>r['osm_before_m']+.025):
            raise ValueError(f'Geometry conflict at {r["edge"]}')
    actual=raw(DB/'lanes.bin')
    for item in points:
        key=item['index']
        old=nodes['p'][key]
        new=at[key]
        address=16+key*20
        if struct.unpack_from('<fff',actual,address)!=(*old,nodes['z'][key]):
            raise ValueError('Cannot reapply a previously revised node')
        for j,(a,b) in enumerate(zip((*old,nodes['z'][key]),(*new,land(new)))):
            add('lanes.bin',address+4*j,a,b)
        for way in item['ways']:
            if tuple(old) in wants[way]:
                raise ValueError('Multiple graph nodes share this coordinate')
            wants[way][tuple(old)]=key
    for row in atlas.open():
        tile,index,way,_,_,_,flags,_,_,coords=json.loads(row)
        if way not in wants or flags&1:
            continue
        name=tile+'.bin'
        data=raw(DB/name)
        offset,count=tile_road_offsets(data)[index]
        if count!=len(coords):
            raise ValueError('Different tile edition')
        for i in range(count):
            old=struct.unpack_from('<ff',data,offset+i*12)
            key=wants[way].get(old)
            if key is None:
                continue
            if flags&2:
                raise ValueError('Unexpected bridge vertex')
            have[key,way].add((tile,index,i))
            for dim in range(2):
                add(name,offset+i*12+dim*4,old[dim],at[key][dim])
    for item in points:
        j=item['index']
        item['mesh']=[]
        for way in item['ways']:
            hit=have[j,way]
            if len(hit)<(2 if len(item['refs'])==2 and not np.min(np.abs(nodes['p'][j]%1000.)) else 1):
                raise ValueError(f'Missing tiled counterpart on {way} at {j}')
            item['mesh'].extend([[way,*row] for row in sorted(hit)])
    total=sum(map(len,files.values()))
    data=bytearray(struct.pack('<3i',0x31474c41,len(files),total))
    for f,slots in sorted(files.items()):
        data.extend(struct.pack('<32si',f.encode('ascii'),len(slots)))
        for offset,fields in sorted(slots.items()):
            data.extend(struct.pack('<i',offset)+fields)
    dest.mkdir(parents=True,exist_ok=True)
    target=(METRO if dest==OUTPUT else dest)/'PilotAlignment.bin'
    target.write_bytes(data)
    meta=dict(source='OpenStreetMap shared node identities and shape vertices. 1 km seam cuts remain on their own way.',
              note='Existing graph topology. Ground heights interpolated from the city terrain grid. National IDs give an independent midpoint comparison, not a lane boundary.',
              nodes=len(points),arcs=len(checks),edits=total,files={f:digest(DB/f) for f in files},
              before=digest(cache/'graph.bin'),plan=digest(config),ways=digest(cache/'ways.jsonl'),
              refs=digest(cache/'refs.jsonl'),atlas=digest(atlas),buildings=tiles,its=digest(its/'roads.jsonl'),
              runtime=digest(target),points=points,checks=checks)
    (dest/'Registration.json').write_text(json.dumps(meta,ensure_ascii=False,indent=1)+'\n')
    print(len(points),'updated nodes on',len(checks),'directed segments',len(files),'buffers',total,'field changes')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','atlas','buildings','its'):
        parser.add_argument(name,type=Path)
    parser.add_argument('--out',type=Path,default=OUTPUT)
    args=parser.parse_args()
    encode(args.cache,args.atlas,args.buildings,args.its,args.out)

"""Identify synthetic street dressing that intersects likely at-grade traffic space.
Coordinates are in the local horizontal plane, east, south, metres.
"""
import argparse
import json
import math
import struct
import hashlib
from pathlib import Path

import numpy as np
import shapely as geom

from pilot_rules import graph
from pilot_visitor_lanes import Survey, kinds, write, coords, unit, digest, ANGLE, PIN

def load_poles(directory):
    entries=[];ends=[];checks=hashlib.sha256()
    for file in sorted(directory.glob('*.bin')):
        key=tuple(map(int,file.stem.split('_')))
        raw=file.read_bytes()
        checks.update(raw)
        tag,count=struct.unpack_from('<ii',raw)
        if tag!=0x414c5931 or count>3000:raise ValueError(file)
        pos=8
        for slot in range(count):
            x,y,nx,ny,height,seed,n,d=struct.unpack_from('<5fiii',raw,pos)
            if not(0<=n<=2 and 0<=d<=3 and 0<=seed<=9972):raise ValueError(file)
            if (math.floor(x/1000),math.floor(y/1000))!=key:raise ValueError('Wrong tile')
            pos+=32
            for k in range(n):
                ends.append((len(entries),struct.unpack_from('<2f',raw,pos+20*k)))
            entries.append((x,y,nx,ny,seed,*key,slot,d))
            pos+=n*20+d*12
        if pos!=len(raw):raise ValueError('Stray bytes')
    if len(set(v[:2]for v in entries))!=len(entries):raise ValueError('Ambiguous pole')
    return np.array(entries),ends,checks.hexdigest()

def closest(points,lines,tree,radius):
    dist=np.full(len(points),np.inf)
    ref=np.full(len(points),-1,dtype=int)
    (i,j),d=tree.query_nearest(points,return_distance=True,max_distance=radius,all_matches=True)
    order=np.lexsort((j,i))
    sel=order[np.r_[True,np.diff(i[order])!=0]]
    dist[i[sel]]=d[sel]
    ref[i[sel]]=j[sel]
    return dist,ref

def inputs(project,cache,hd,manifest):
    poles,ends,checksum=load_poles(project/'Content/Metro/Alleys')
    mask=poles[:,4].astype('i4')%5<2
    centres=np.vstack([poles[:,:2],poles[mask,:2]+poles[mask,2:4]*.489])
    ids=np.r_[np.arange(len(poles)),np.flatnonzero(mask)]
    limits=np.r_[np.full(len(poles),1.143),np.full(mask.sum(),1.220)]
    pts=geom.points(centres)
    survey=Survey(hd,manifest)
    dist,sid=closest(pts,survey.lines,survey.index,12)
    nodes,edges=graph(cache)
    tags=json.loads((cache/'matched.json').read_bytes())
    levels=kinds(edges,tags)
    roads=nodes['p'][np.stack([edges['a'],edges['b']],axis=1)]
    bridge=geom.linestrings(roads[levels!=0])
    different,_=closest(pts,bridge,geom.STRtree(bridge),25.)
    ground=geom.linestrings(roads[levels==0])
    osm,oid=closest(pts,ground,geom.STRtree(ground),12.)
    roadid=np.flatnonzero(levels==0)[oid]
    roads_u=unit(roads[:,1]-roads[:,0])
    aligned=np.abs((roads_u[roadid]*survey.directions[sid]).sum(axis=1))>=ANGLE
    return poles,ends,checksum,limits,pts,ids,survey,dist,sid,edges,roadid,different,osm,aligned,tags

def generate(project,cache,hd,manifest,output):
    output.mkdir(exist_ok=True,parents=True)
    poles,ends,checksum,limits,pts,ids,survey,dist,sid,edges,roadid,different,osm,aligned,tags=inputs(project,cache,hd,manifest)
    alleys=json.loads((project/'Reference/Metro/Alleys.json').read_bytes())
    if alleys['data_sha256']!=checksum:raise ValueError('Unexpected alley revision')
    # A separate road source must support the local direction. Extra margin
    # admits decorations placed just past a mapped kerb. Reject levels nearby.
    fit=(dist<limits)&aligned&(osm<=np.minimum(6.,edges['width'][roadid]/2+.8))&(different>15.)
    # Prefer the pole to its optional cabinet for reporting when both conflict.
    index={}
    for i in np.flatnonzero(fit):
        index.setdefault(int(ids[i]),i)
    table=[];lines=[];drop=set(index)
    for k in sorted(drop,key=lambda k:tuple(poles[k,:2])):
        i=index[k]; x,y=poles[k,:2]; seed,tx,ty,slot,taps=map(int,poles[k,4:])
        name='pole' if i<len(poles) else 'cabinet'
        lat,lon=coords(x,y)
        edge=int(roadid[i]);way=int(edges[edge]['way'])
        start,end=survey.lines[sid[i]].coords
        table.append(dict(tile_x=tx,tile_y=ty,slot=slot,x=float(x),y=float(y),seed=seed,taps=taps,conflict=name,
                          distance_m=round(float(dist[i]),5),required_m=round(float(limits[i]),3),
                          survey_start_x=round(start[0],4),survey_start_y=round(start[1],4),
                          survey_end_x=round(end[0],4),survey_end_y=round(end[1],4),
                          edge=edge,way=way,road=tags.get(str(way),{}).get('name',''),
                          lat=lat,lon=lon,link=f'https://map.kakao.com/link/roadview/{lat},{lon}'))
        # Exact round trip back to the two floats in the tile files.
        lines.append(f' {{{float(x)!r},{float(y)!r},{seed}}},')
    by_pos={tuple(row[:2]):int(j) for j,row in enumerate(poles)}
    if any(q not in by_pos for j,q in ends):raise ValueError('Existing unattached span')
    lost=sum(j in drop or by_pos[q] in drop for j,q in ends)
    tiles=len(list((project/'Content/Metro/Alleys').glob('*.bin')))
    report=dict(source=PIN,alley_sha256=checksum,tiles=tiles,posts=len(poles),spans=len(ends),taps=int(poles[:,8].sum()),
                lights=int(sum(poles[:,4]%3!=0)),excluded=len(table),cabinet_only=sum(r['conflict']=='cabinet' for r in table),
                excluded_spans=lost,excluded_taps=sum(r['taps']for r in table),excluded_lights=sum(r['seed']%3!=0 for r in table),
                affected_tiles=len({(r['tile_x'],r['tile_y'])for r in table}),
                limits='Estimated street furniture only. A2 driving-line distance under the normal 0.92 m vehicle plus fixture radius, aligned ground road within 20 degrees and within 0.8 m of its mapped width, at most 6 m from road axis. Excludes non-ground and reserved links within 15 m.',
                inputs={p.name:digest(p) for p in [cache/'graph.bin',cache/'matched.json',manifest]})
    write(output/'UtilityClearance.csv',table)
    (output/'UtilityClearance.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    header=['// Generated by Tools/pilot_visitor_clearance.py. Omit conflicting estimated decoration only.',
       'namespace SeoulUtility {','struct Station {double x,y; int seed;};','inline constexpr Station excluded[]={']+lines+['};']
    for key in ('tiles','posts','spans','taps','lights','excluded_spans','excluded_taps','excluded_lights'):
        header.append(f'inline constexpr int {key}={report[key]};')
    header+=['inline constexpr int count=sizeof(excluded)/sizeof(excluded[0]);','}']
    (output/'MetroUtilityClearance.inl').write_text('\n'.join(header)+'\n')
    print(report)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('project','cache','hd','manifest','output'):parser.add_argument('--'+k,type=Path,required=True)
    generate(**vars(parser.parse_args()))

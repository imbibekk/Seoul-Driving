"""Fit the surface fork at Bongwon overpass to city paint and keep the split accessible.

Inputs are the assembled graph before this adjustment, A058_L, the atlas
road list and the base terrain grid. Do not remove frontage, change way
IDs, invent an intersection, or change the relative order of graph links.
"""
from __future__ import annotations

import argparse
from collections import defaultdict
import json
from pathlib import Path
import struct
import zipfile

import numpy as np
import shapely as g

from field_base import shape_reader, project
from pilot_realign import tile_road_offsets
from connection_build import land, raw
from pilot_rules import METRO, OUTPUT, graph, digest

ANCHOR = np.array([-2825., 1107.])
UP = np.array([.552, -.834])
UP /= np.linalg.norm(UP)
ACROSS = np.array([-UP[1], UP[0]])
FRAME = np.stack([UP,ACROSS]).T
ROADS = [1504807475,1504803469]
# A058_L shape ordinals in OA-15537 file 9. Type, paint code and vertical class.
PAINT = {
    96572:(9,1,1), 180066:(6,2,1), 180067:(7,1,1), 180070:(7,1,1),
    128691:(6,2,2), 128692:(6,2,2), 178200:(7,1,2), 187954:(7,1,2), 180068:(1,3,2)
}


def local(p):
    return (p-ANCHOR) @ FRAME


def profiles(archive):
    lines,info={},[]
    with zipfile.ZipFile(archive) as z:
        rd=shape_reader(z,'A058_L')
        for oid,expected in PAINT.items():
            sr=rd.shapeRecord(oid)
            r=sr.record
            if (int(r.A058_KND_C),int(r.A058_KND2_),int(r.EVE_CDE))!=expected or \
                    (r.STAT_CDE,r.VIEW_CDE)!=('001','002') or len(sr.shape.parts)!=1:
                raise ValueError(f'Check lane-line record {oid}')
            points=project(np.array(sr.shape.points))
            uv=local(points)
            lines[oid]=g.LineString(uv)
            info.append(dict(ordinal=oid,kind=expected[0],paint=expected[1],level=expected[2],
                             begin_m=np.round(uv[0],3).tolist(),end_m=np.round(uv[-1],3).tolist()))
    # The edge on the surface and the edge on the deck start independently.
    cuts=[lines[oid].bounds[0] for oid in (180067,180070,128691,128692,178200,187954,180068)]
    if np.ptp(cuts)>4 or not 40.<min(cuts)<44. or max(cuts)>46.:
        raise ValueError('Recheck the measured bridge transition')
    return lines,info,max(cuts)


def carriageway(nodes,edges,atlas,lines):
    def at(k,t):
        p=lines[k].intersection(g.LineString(((t,-28.),(t,28.))))
        if p.geom_type!='Point' or p.is_empty:
            raise ValueError(f'Missing unique paint at {k}, {t}')
        return p.y
    # The single surface lane skirts the parking restriction line. Fit the
    # side nearest the frontage and blend with the two connected OSM nodes.
    wa,wb=56800,56798
    assert tuple(edges[116734][['a','b']])==(wb,wa)
    def target(i,dist,shift):
        delta=shift-np.interp(dist,west[:,0],west[:,1])
        return nodes['p'][i]+ACROSS*(2./3.)*delta
    west=local(nodes['p'][[wa,wb]])
    east=local(nodes['p'][56908])
    # Nominal width 3.2 m. Keep the eastern turn-out on its observed divider.
    changes={wa:target(wa,20.,at(96572,20.)+1.6),
             wb:target(wb,110.,at(96572,110.)+1.6),
             56908:nodes['p'][56908]+ACROSS*(at(180066,east[0])-east[1])}
    if not all(1.1<np.linalg.norm(p-nodes['p'][j])<2.47 for j,p in changes.items()):
        raise ValueError('Unexpected surface displacement')
    files=defaultdict(dict)
    def put(f,k,x,y):
        data=struct.pack('<ff',x,y)
        if data[:4]==data[4:]:
            return
        if k in files[f] or abs(x-y)>3.:
            raise ValueError(f'Conflicting adjustment at {k}')
        files[f][k]=data
    source=raw(METRO/'lanes.bin')
    want=defaultdict(dict)
    meta={}
    for j,target in changes.items():
        target=np.asarray(target,dtype='<f4').astype(float)
        old=nodes['p'][j]
        pos=16+j*20
        if not np.array_equal(struct.unpack_from('<fff',source,pos),(*old,nodes['z'][j])):
            raise ValueError('Must use the pre-fork network')
        connected=edges[(edges['a']==j)|(edges['b']==j)]
        ways=sorted(set(map(int,connected['way'])))
        if not ways or np.any(connected['flags']&(2|32|64|128)):
            raise ValueError('Would move another structure')
        for i,(a,b) in enumerate(zip((*old,nodes['z'][j]),(*target,land(target)))):
            put('lanes.bin',pos+4*i,a,b)
        for way in ways:
            want[way][tuple(old)]=j
        meta[j]=dict(node=j,ways=ways,before=old.tolist(),after=target.tolist(),mesh=[],
                     moved_m=round(float(np.linalg.norm(old-target)),3))
    for line in atlas.open():
        tile,index,way,_,_,_,flags,_,_,points=json.loads(line)
        if way not in want or flags&1:
            continue
        name=tile+'.bin'
        block=raw(METRO/name)
        first,count=tile_road_offsets(block)[index]
        if len(points)!=count or flags&2:
            raise ValueError('Unexpected road mesh edition')
        for i in range(count):
            xy=struct.unpack_from('<ff',block,first+12*i)
            j=want[way].get(xy)
            if j is None:
                continue
            for k,value in enumerate(xy):
                put(name,first+12*i+4*k,value,meta[j]['after'][k])
            meta[j]['mesh'].append([way,tile,index,i])
    for item in meta.values():
        if set(m[0] for m in item['mesh'])!=set(item['ways']):
            raise ValueError(f"Road mesh missing at {item['node']}")
    out=bytearray(struct.pack('<3i',0x31474c41,len(files),sum(map(len,files.values()))))
    for key,items in sorted(files.items()):
        out.extend(struct.pack('<32si',key.encode('ascii'),len(items)))
        for i,value in sorted(items.items()):
            out.extend(struct.pack('<i',i)+value)
    return out,list(meta.values())

def transition(xs,cut,reverse):
    q=xs[::-1] if reverse else xs
    d=np.abs(q[:,5]-q[0,5])
    u=local(q[:,:2])[:,0]
    k=int(np.argmin(abs(u-cut)))
    if not 6<k<len(q)-30 or abs(u[k]-cut)>2.:
        raise ValueError('No landing sample')
    z=q[:,4].copy()
    z[:k+1]=[land(v) for v in q[:k+1,:2]]
    if abs(z[0]-q[0,4])>.004:
        raise ValueError('Cannot correct a shared junction')
    z[0]=q[0,4]
    # Only the lateral location is surveyed. Blend the estimated vertical
    # grade to the original crown without a step at either end.
    low=(z[k]-z[k-2])/(d[k]-d[k-2])
    high=(z[-1]-z[-4])/(d[-1]-d[-4])
    t=d[k:]-d[k]
    blend=21.
    gradient=(z[-1]-z[k]-.5*blend*(low+high))/(t[-1]-blend)
    def ease(value):
        return .5*blend*np.square(np.maximum(0.,1.-value/blend))
    z[k:]=z[k]+t*gradient+(low-gradient)*(.5*blend-ease(t))+(high-gradient)*ease(t[-1]-t)
    slope=max(abs(np.diff(z[k:])/np.diff(d[k:])))
    if slope>.102 or abs(z[-1]-q[-1,4])>.001 or max(abs(z-q[:,4]))>5.:
        raise ValueError('Check the revised grade')
    z[-1]=q[-1,4]
    return (z[::-1],len(z)-1-k,slope) if reverse else (z,k,slope)


def viaduct(nodes,edges,cut):
    raw_data=bytearray()
    evidence=[]
    with (METRO/'GradedRoads.bin').open('rb') as f:
        _,count,_,_=struct.unpack('<4I',f.read(16))
        for _ in range(count):
            way,kind,_,lanes,_,_,n,h,_=struct.unpack('<Q6i2f',f.read(40))
            x=np.fromfile(f,'<f4',n*6).reshape(-1,6).astype(float)
            if way not in ROADS:
                continue
            if kind!=1 or lanes!=2 or abs(h-3.2)>.01:
                raise ValueError('Changed bridge section')
            reverse=way==ROADS[0]
            ids=np.where((edges['way']==way)&(edges['flags']&64!=0))[0]
            indices=np.r_[edges[ids]['a'],edges[ids[-1]]['b']]
            if len(indices)!=n or not np.array_equal(indices[1:],edges[ids]['b']) or \
                    np.max(np.linalg.norm(nodes['p'][indices]-x[:,:2],axis=1))>.003 or \
                    max(abs(nodes['z'][indices]-x[:,4]))>.003:
                raise ValueError('Deck and grade graph disagree')
            z,k,slope=transition(x,cut,reverse)
            raw_data+=struct.pack('<Qiii',way,n,0 if reverse else k,k if reverse else n-1)
            for j,index in enumerate(indices):
                raw_data+=struct.pack('<ii4f',index,ids[j] if j<n-1 else -1,*x[j,:2],x[j,4],z[j])
            evidence.append(dict(way=way,n=n,apron_m=round(float(abs(x[k,5]-x[-1 if reverse else 0,5])),2),
                                 landing=x[k,:2].round(3).tolist(),upper_bound_grade=round(float(slope),4),
                                 height_delta_m=round(float(max(abs(z-x[:,4]))),3)))
    if set(s['way'] for s in evidence)!=set(ROADS):
        raise ValueError('Missing viaduct')
    return struct.pack('<II',0x31464b50,len(evidence))+raw_data,evidence


def build(cache,source,atlas,dest=None):
    nodes,edges=graph(cache)
    archive=source/'OA-15537-9.zip'
    lines,records,cut=profiles(archive)
    coords,changes=carriageway(nodes,edges,atlas,lines)
    data,spans=viaduct(nodes,edges,cut)
    out=dest or METRO
    out.mkdir(parents=True,exist_ok=True)
    (out/'PilotForks.bin').write_bytes(data)
    (out/'PilotApproaches.bin').write_bytes(coords)
    meta=dict(place='봉원고가도로 · 성산로',source='Seoul OA-15537/9 A058_L and the connected OSM network',
              notes='Lateral fitting to recorded edge and divider paint, blended with the mapped road. The first deck and ground paint separation locates the barrier transition. Elevations are modelled.',
              archive=digest(archive),prior_graph=digest(cache/'graph.bin'),atlas=digest(atlas),
              matches=records,cut_m=round(float(cut),2),spans=spans,changes=changes,
              products={f:digest(out/f) for f in ('PilotForks.bin','PilotApproaches.bin')})
    ((dest or OUTPUT)/'Forks.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2)+'\n')
    print([s['moved_m'] for s in changes],spans)


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('cache',type=Path)
    ap.add_argument('source',type=Path)
    ap.add_argument('atlas',type=Path)
    ap.add_argument('--scratch',type=Path)
    args=ap.parse_args()
    build(args.cache,args.source,args.atlas,args.scratch)

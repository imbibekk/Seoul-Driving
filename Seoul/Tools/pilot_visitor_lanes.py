"""Check the engine's selected lanes against a pinned, reduced NGII A2 export.

Surveys are independent of the planner. This QA pass never imports suggested
connections or treats a coincident elevated segment as a ground truth lane.
"""
import argparse
import csv
import hashlib
import json
import math
import re
import struct
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import shapely as geom

from pilot_rules import graph

X = 111320 * math.cos(math.radians(37.574))
Y = 111320.
ANGLE = math.cos(math.radians(20))
PIN = '9eba4c7b370fa43f542f35eeb05b436834c109d1'
KINDS = ['surface','bridge','tunnel','other level or reserved lane']
def coords(x,y):
    return round(37.574-y/Y,7),round(126.977+x/X,7)

def write(path,rows):
    with path.open('w',encoding='utf-8-sig',newline='')as f:
        writer=csv.DictWriter(f,fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)

def unit(v):
    return v/np.maximum(np.linalg.norm(v,axis=1)[:,None],.000001)

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

class Survey:
    def __init__(self,hd,manifest):
        info=json.loads(manifest.read_bytes())
        if info['revision']!=PIN:raise ValueError('Unexpected data revision')
        origin=info['origin']
        self.offset=np.array([(origin['lon']-126.977)*X,(37.574-origin['lat'])*Y])
        self.scale=np.array([X/origin['kx'],Y/origin['kz']])
        self.present=set()
        parts=[]
        for key,checksum in sorted(info['used_tile_hashes'].items()):
            tile=tuple(map(int,key.split('_')))
            source=hd/(key+'.bin')
            if digest(source)!=checksum:raise ValueError('Tile checksum '+key)
            raw=source.read_bytes()
            counts=np.frombuffer(raw,offset=4,count=6,dtype='<u4')
            if raw[:4]!=b'HDR1' or len(raw)!=28+2*int(counts@[4,3,5,5,6,6]):raise ValueError('Invalid HD tile '+key)
            self.present.add(tile[0]*1000+tile[1])
            if not counts[4]:continue
            start=28+2*int(counts[:4]@[4,3,5,5])
            a=np.frombuffer(raw,offset=start,dtype='<i2',count=6*int(counts[4])).reshape(-1,6)
            points=self.offset+(a[:,:4].astype(float).reshape(-1,2,2)*.1+np.array(tile)*2000)*self.scale
            parts.append(points)
        segments=np.concatenate(parts)
        segments=segments[np.linalg.norm(segments[:,1]-segments[:,0],axis=1)>.02]
        self.directions=unit(segments[:,1]-segments[:,0])
        self.lines=geom.linestrings(segments)
        self.index=geom.STRtree(self.lines)
        self.used=set()
    def check(self,xy,u):
        px=(xy-self.offset)/self.scale
        for off in ((-14,-14),(14,14),(-14,14),(14,-14)):
            tiles=(px+off)//2000
            self.used.update(int(z) for z in np.unique(tiles[:,0]*1000+tiles[:,1]))
        if not self.used<=self.present:raise ValueError('Incomplete tile coverage')
        pts=geom.points(xy)
        a,b=self.index.query(pts,predicate='dwithin',distance=10.)
        cosine=(self.directions[b]*u[a]).sum(axis=1)
        keep=np.abs(cosine)>=ANGLE
        a,b,cosine=a[keep],b[keep],cosine[keep]
        dist=geom.distance(pts[a],self.lines[b])
        same=np.full(len(pts),np.inf)
        both=same.copy()
        np.minimum.at(both,a,dist)
        good=cosine>=ANGLE
        np.minimum.at(same,a[good],dist[good])
        return same,both

def kinds(edges,tags):
    levels=np.zeros(len(edges),dtype='u1')
    f=edges['flags']
    lookup={}
    for way,tag in tags.items():
        lookup[int(way)]=(tag.get('layer','0')!='0',
                tag.get('bridge','no')!='no',
                tag.get('tunnel','no')!='no' or tag.get('covered','no')!='no')
    flags=np.array([lookup.get(int(w),(False,False,False)) for w in edges['way']],dtype=bool)
    levels[((f&(64|128))!=0)|flags[:,0]]=3
    levels[((f&2)!=0)|flags[:,1]]=1
    levels[((f&32)!=0)|flags[:,2]]=2
    return levels

def simplified(points):
    line=geom.simplify(geom.LineString(points),1.25,preserve_topology=False)
    return np.rint(np.asarray(line.coords)*2).astype('i4').reshape(-1).tolist()

def parts(codes):
    split=np.flatnonzero(codes[1:]!=codes[:-1])+1
    return zip(np.r_[0,split],np.r_[split,len(codes)])

def span_total(d,dev,mask):
    return [float(d[mask].sum())]+[float(d[mask&(dev<=t)].sum()) for t in (3,6,10)]

def gaps(code,level,xy,along,w,edge,network,tags):
    # Longest unsupported ground stretches. Never bridge a tunnel or an overpass.
    out=[]
    for a,b in parts(((code==2)|(code==1))&(level==0)):
        if code[a] not in (1,2) or level[a]:continue
        length=along[b-1]-along[a]+(w[a]+w[b-1])*.5
        if length<12.:continue
        k=(a+b)//2
        eid=int(edge[k]);way=int(network[eid]['way'])
        x,y=xy[k]
        lat,lon=coords(x,y)
        road=tags.get(str(way),{}).get('name','')
        out.append(dict(start=round(float(along[a]-.5*w[a]),1),length=round(float(length),1),road=road,
                         edge=eid,way=way,east=round(float(x),3),south=round(float(y),3),lat=lat,lon=lon,
                         link=f'https://map.kakao.com/link/roadview/{lat},{lon}'))
    return sorted(out,key=lambda a:-a['length'])

def scores(path,ref,network,tags,levels,aggregate):
    raw=np.loadtxt(path,delimiter=',',skiprows=1)
    if len(raw)<2 or not np.isfinite(raw).all() or np.any(np.diff(raw[:,3])<=0):raise ValueError('Untidy track '+str(path))
    xy=raw[:,:2];leg=np.diff(xy,axis=0)
    distance=np.diff(raw[:,3]);slots=np.ceil(distance).astype(int)
    if max(abs(np.linalg.norm(leg,axis=1)-distance))>.006:raise ValueError('Horizontal measure changed')
    seg=np.repeat(np.arange(len(slots)),slots)
    f=(np.arange(len(seg))-np.repeat(np.cumsum(slots)-slots,slots)+.5)/slots[seg]
    mid=xy[seg]+leg[seg]*f[:,None]
    along=raw[seg,3]+distance[seg]*f
    d=(distance/slots)[seg]
    eid=raw[seg,4].astype('i4')
    if np.min(eid)<0 or np.max(eid)>=len(network):raise ValueError('Bad edge')
    lev=levels[eid]
    direct,near=ref.check(mid,unit(leg)[seg])
    code=np.select([lev!=0,direct<=6.,near<=6.],[3,0,1],default=2).astype(int)
    bands=[]
    for a,b in parts(code):
        chunk=mid[a:b]
        if len(chunk)<2:continue
        if b<len(mid):chunk=mid[a:b+1]
        bands.append([int(code[a]),simplified(chunk)])
    missed=gaps(code,lev,mid,along,d,eid,network,tags)
    for typ,mask in enumerate([lev==k for k in range(4)]+[lev>=0]):
        aggregate[typ]+=np.array(span_total(d,direct,mask)+[d[mask&(near<=6.)].sum()])
    matches=(lev==0)&(direct<=6.)
    surface=lev==0
    metres=round(float(d.sum()),3)
    metrics=dict(route_m=metres,ground_m=round(float(d[surface].sum()),1),
        ground_direct_6m_pct=round(float(100*d[matches].sum()/d[surface].sum()),2) if surface.any() else None,
        ground_parallel_6m_pct=round(float(100*d[surface&(near<=6.)].sum()/d[surface].sum()),2) if surface.any() else None,
        grade_or_reserved_m=round(float(d[~surface].sum()),1),
        all_direct_6m_pct=round(float(100*d[direct<=6.].sum()/d.sum()),2),
        samples=len(d),missing_sections=len(missed))
    return metrics,bands,missed,raw,code

def inspect_all(source,output,hd,manifest,cache,places):
    output.mkdir(parents=True,exist_ok=True)
    data=json.loads(places.read_bytes())
    ref=Survey(hd,manifest)
    _,network=graph(cache)
    tags=json.loads((cache/'matched.json').read_bytes()); levels=kinds(network,tags)
    print('Checking',len(ref.lines),'A2 segments across',len(ref.present),'tiles',flush=True)
    aggregate=np.zeros((5,5))
    metadata=[];summary=[];gaps_export=[];unique_edges=set();unique_ways=set()
    for origin in data['origins']:
        for dest in data['places']+[data['campus']]:
            di=dest['number'];oi=origin['number']
            file=source/f'Visitor-{oi:02}-{di:02}.csv'
            metrics,bands,missed,route,code=scores(file,ref,network,tags,levels,aggregate)
            if np.linalg.norm(route[0,:2]-origin['approach'])>1:raise ValueError('Departure mismatch')
            flat=route[:,4].astype(int); unique_edges.update(flat.tolist())
            unique_ways.update(network[flat]['way'].tolist())
            startlat,startlon=coords(*route[0,:2]);endlat,endlon=coords(*route[-1,:2])
            preview=f'https://map.kakao.com/link/by/car/Start,{startlat},{startlon}/Approach,{endlat},{endlon}'
            row=dict(from_no=oi,to_no=di,origin=origin['location'],district=origin['district'],destination=dest['label'],
                start_lat=startlat,start_lon=startlon,end_lat=endlat,end_lon=endlon,**metrics,kakao=preview)
            summary.append(row)
            metadata.append(dict(**row,bands=bands,review=missed[:5],trace_sha256=digest(file)))
            for q in missed:gaps_export.append(dict(origin=oi,destination=di,**q))
        print(oi,origin['district'],len(summary),'routes',len(unique_edges),'distinct edge IDs',flush=True)
    write(output/'Route coverage.csv',summary)
    if gaps_export:write(output/'Lane review.csv',gaps_export)
    labels=KINDS+['all']
    rollup=[dict(group=labels[i],metres=round(t[0],2),same3=round(t[1],2),same6=round(t[2],2),
                 same10=round(t[3],2),either6=round(t[4],2))for i,t in enumerate(aggregate)]
    write(output/'Surface levels.csv',rollup)
    study=dict(routes=metadata,aggregate=rollup,edges=len(unique_edges),ways=len(unique_ways),tiles=len(ref.used),
               input_checksums={p.name:digest(p)for p in (cache/'graph.bin',cache/'matched.json',manifest,places)})
    (output/'RouteStudy.json').write_text(json.dumps(study,ensure_ascii=False,separators=(',',':'),allow_nan=False)+'\n')
    print(rollup,flush=True)

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for field in ('source','output','hd','manifest','cache','places'):
        cli.add_argument('--'+field,type=Path,required=True)
    inspect_all(**vars(cli.parse_args()))


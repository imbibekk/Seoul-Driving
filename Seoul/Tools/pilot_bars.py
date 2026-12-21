"""Match stop lines in the Seoul marking inventory to inbound signal approaches.

Each accepted stripe is a line the game actually paints from the A058_L field
archive and the 2023 workbook. Require that the driven lane and the stripe
intersect, that the same road continues to the signal, and that there is no
second competing stripe. Never create signals or change the phase.
"""
import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import struct
import zlib

import numpy as np
import shapely as g

from pilot_rules import METRO, OUTPUT, digest, graph


def stripes(atlas):
    meta = json.loads((OUTPUT.parent/'Field/Streets.json').read_bytes())
    index, lines = {}, []
    record = struct.Struct('<ii6f4B')
    for name,sha in sorted(meta['tiles'].items()):
        f = METRO/'Field'/'Streets'/name
        if digest(f)!=sha:
            raise ValueError(f'Changed striping in {name}')
        data=f.read_bytes()
        raw=zlib.decompress(data[4:])
        magic,_,_,n=struct.unpack_from('<4i',raw)
        if magic!=0x4d524b32 or len(raw)!=int.from_bytes(data[:4],'little') or n*record.size>len(raw)-16:
            raise ValueError(f'Invalid marking tile {name}')
        if n:
            for r in record.iter_unpack(raw[-n*record.size:]):
                if r[8]!=4:
                    continue
                k=(f.stem,r[0])
                index[k]=None
                lines.append((k,r[1],*r[2:6]))
    if len(lines)!=meta['lines']['by_type']['4']:
        raise ValueError('Incomplete stop line inventory')
    if (OUTPUT/'CurrentLines.json').exists():
        from pilot_register import accepted
        flags,current=accepted(METRO,OUTPUT)
        if digest(OUTPUT.parent/'Field/Streets.json')!=current['field']:
            raise ValueError('Stop line baseline differs')
        lines=[r for r in lines if flags[r[1]]]
        if len(lines)!=current['segments']['4']:
            raise ValueError('Current stop line count differs')
        meta['sources']['OA-15537.csv']=current['register']
        meta['sources']['PilotStripes.bin']=current['sha256']
    for line in atlas.open():
        tile,item,way,*_=json.loads(line)
        if (tile,item) in index:
            index[tile,item]=way
    if any(not v for v in index.values()):
        raise ValueError('A painted segment has no corresponding source road')
    return [(index[r[0]],*r[1:]) for r in lines], meta


def lateral(row):
    """Same rule as the regular car in CityRoutes.h."""
    w=float(row['width'])
    if row['flags']&8:
        n=max(1,min(int(row['lanes']),int(w/2.77)))
        return w*((n//2+.5)/n-.5)
    n=max(1,min(int(row['lanes'])//2,int(w/5.75)))
    return (n//2+.5)*w/(2*n)


def build(cache,atlas,out=None):
    nodes,edges=graph(cache)
    marks,meta=stripes(atlas)
    ink=np.array([line[2:] for line in marks]).reshape(-1,2,2)
    axis=ink[:,1]-ink[:,0]
    axis/=np.linalg.norm(axis,axis=1)[:,None]
    pts=nodes['p']
    f=edges['flags']
    x,y=edges['a'],edges['b']
    delta=pts[y]-pts[x]
    lengths=np.linalg.norm(delta,axis=1)
    direction=delta/lengths[:,None]
    phase=nodes['signal']
    idx=np.flatnonzero((phase[y]>=0)&(phase[x]!=phase[y])&(edges['width']>=4.8)&(f&(2|32|64|128)==0))
    centres=pts[y[idx]]
    u=direction[idx]
    v=np.stack((-u[:,1],u[:,0]),axis=1)
    cars=centres+v*np.array([lateral(edges[k]) for k in idx])[:,None]
    start=cars-u*34.
    end=cars-u*2.75
    approaches=g.linestrings(np.stack((start,end),axis=1))
    bars=g.linestrings(ink)
    ii,jj=g.STRtree(bars).query(approaches,predicate='intersects')
    incoming=defaultdict(list)
    for k,a in enumerate(y.tolist()):
        incoming[a].append(k)
    pending=defaultdict(list)
    rejected=Counter()
    for i,j in zip(ii,jj):
        k=idx[i]
        road,source=marks[j][:2]
        if abs(axis[j]@u[i])>.34:
            rejected['skew']+=1
            continue
        hit=np.asarray(g.intersection(bars[j],approaches[i]).coords)[0]
        distance=float((cars[i]-hit)@u[i])
        # Walk back along the actual inbound lane. A stripe on the far side
        # of a parallel carriageway or a crossing road must never be used.
        previous=k
        offset=distance
        found=False
        for _ in range(24):
            if offset<=lengths[previous]+.22:
                if edges[previous]['way']==road:
                    forward=direction[previous]
                    prediction=pts[y[previous]]-forward*offset+forward[::-1]*[-1,1]*lateral(edges[previous])
                    found=np.linalg.norm(prediction-hit)<.88
                break
            source_node=x[previous]
            if phase[source_node]>=0:
                break
            links=[a for a in incoming[source_node] if direction[a]@u[i]>.975 and
                   abs(edges[a]['width']-edges[k]['width'])<1.1 and not f[a]&(2|32|64|128)]
            if len(links)!=1:
                break
            offset-=lengths[previous]
            previous=links[0]
        if not found:
            rejected['different_road']+=1
            continue
        pending[int(k)].append((distance,int(source),int(previous),*hit,abs(axis[j]@u[i])))
    chosen={}
    for k,hits in sorted(pending.items()):
        if np.ptp([h[0] for h in hits])>1.15:
            rejected['ambiguous']+=1
            continue
        chosen[k]=min(hits,key=lambda h:h[5])
    # If two different intersections claim the same feature, keep neither.
    by_mark=defaultdict(set)
    for k,h in chosen.items():
        by_mark[h[1]].add(int(phase[y[k]]))
    chosen={k:h for k,h in chosen.items() if len(by_mark[h[1]])==1}
    rows=[]
    blob=bytearray(struct.pack('<3I',0x31534250,len(edges),len(chosen)))
    for k,(distance,source,prior,east,south,skew) in chosen.items():
        group=int(phase[y[k]])
        model=min(13., max(7.,float(edges[k]['width'])*.51+3.))
        rows.append([k,group,int(edges[k]['way']),prior,source,round(float(east),3),round(float(south),3),
                     round(float(distance),3),round(model,3),round(float(skew),4)])
        blob.extend(struct.pack('<iiiQfii',k,group,int(y[k]),int(edges[k]['way']),distance,source,prior))
    if out:
        out.mkdir(exist_ok=True,parents=True)
    binary=(out or METRO)/'PilotBars.bin'
    binary.write_bytes(blob)
    np.savez_compressed((out or cache)/'stop_ink.npz',original=digest(binary),
                        segments=np.asarray(marks,dtype='<f8'))
    table=(out or OUTPUT)/'StopLines.csv'
    with table.open('w',encoding='utf-8-sig',newline='') as f:
        stream=csv.writer(f,lineterminator='\n')
        stream.writerow('edge signal osm_way upstream_edge a058_row east south setback_m baseline_m skew'.split())
        stream.writerows(rows)
    info=dict(source='Seoul OA-15537. Historical A058_L shape starts confirmed in the July 2023 inventory.',
              url='https://data.seoul.go.kr/dataList/OA-15537/S/1/datasetView.do',
              note='The direction and signal association are inferred. Unmatched approaches retain a width-based estimate.',
              marks=len(marks),source_stripes=len({m[1] for m in marks}),approaches=len(idx),
              matched=len(chosen),signals=len(set(r[1] for r in rows)),differences_over_m=sum(abs(r[7]-r[8])>1 for r in rows),
              rejected=dict(rejected),inventory=meta['sources'],street_archive=meta['geometry'],
              graph_sha256=digest(cache/'graph.bin'),csv_sha256=digest(table),sha256=digest(binary))
    (out or OUTPUT).joinpath('StopLines.json').write_text(json.dumps(info,indent=1)+'\n')
    print(len(marks),'paint segments',len(idx),'approaches',len(chosen),'matched',info['signals'],'signal groups',rejected)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('atlas',type=Path)
    p.add_argument('--out',type=Path)
    a=p.parse_args()
    build(a.cache,a.atlas,a.out)

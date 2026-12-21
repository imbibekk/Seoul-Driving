"""Bind Dongnam-ro to the audited two through lanes in each direction.

Use the surveyed approach geometry even when the national name is '-'.
Preserve the OSM centreline and speed tag. The north extension uses an
aerial review. No speed observations, turn pockets or turns are inferred.
"""
import argparse
import json
from pathlib import Path
import struct
import numpy as np
import shapely as g
from pilot_publish import staged
from pilot_records import load, rows
from pilot_rules import graph, OUTPUT, METRO, digest
from pilot_width_records import DONGNAM, dongnam_bytes, verify


def evidence(nodes,edges,atlas,source):
    for k,a,b in DONGNAM['arcs']:
        v=edges[k]
        if ((int(v['a']),int(v['b']),int(v['way']),int(v['flags']),int(v['lanes']))!=(a,b,901451823,20,2) or
            abs(float(v['width'])-6.4)>.01):
            raise ValueError('Different centre or section on Dongnam-ro')
    parts=[json.loads(line) for line in atlas.open() if ',901451823,' in line]
    selected,=[r for r in parts if r[:2]==['15_0',32]]
    other,=[r for r in parts if r[:2]==['15_1',61]]
    if (selected[3:5]!=[6.4,2] or selected[6:9]!=[4,'secondary','동남로'] or other[3:5]!=[13.8,4] or
        other[-1][-1]!=selected[-1][0] or len(selected[-1])!=14):
        raise ValueError('Adjoining road already changed')
    for j,(k,a,b) in enumerate(DONGNAM['arcs'][::2]):
        if np.max(np.abs(nodes['p'][[a,b]]-np.array(selected[9][j:j+2])))>.011:
            raise ValueError('Road mesh and navigation disagree')
    def arm(j):
        i,=np.flatnonzero((edges['way']==901451823)&(edges['a']==j)&(edges['b']!=184595))
        return int(i)
    prior=edges[arm(184594)]
    if int(prior['lanes'])!=4 or abs(float(prior['width'])-13.8)>.02:
        raise ValueError('Wrong southern connection')
    # Bound this cross-check to opposing chains at the same existing T
    # junction. Do not assign unnamed links to other roads by proximity.
    order=['1240231700','1240231701','1240232300','1240232400','1240232401','1240231800']
    links={}
    for raw in source.open():
        if '"124023' not in raw:
            continue
        _,r,wkb=json.loads(raw)
        key=r[0]
        if key not in order:
            continue
        if r[1:6]!=[2,'-',40,'000','0'] or key in links:
            raise ValueError('Different national approach')
        links[key]=g.from_wkb(wkb)
    line=g.LineString(selected[9])
    out=[]
    for i,key in enumerate(order):
        l=links[key]
        if i%3 and np.linalg.norm(np.array(l.coords[0])-links[order[i-1]].coords[-1])>.01:
            raise ValueError('Unconnected approach')
        v=np.array(l.coords[-1])-l.coords[0]
        if v[1]*(1 if i<3 else -1)>=0 or abs(v[0]/v[1])>.46:
            raise ValueError('Unexpected direction on approach')
        points=g.line_interpolate_point(l,np.linspace(0,l.length,17))
        gap=g.distance(line,points)
        out.append(dict(id=key,name='-',lanes=2,limit=40,direction='north' if i<3 else 'south',
                        start=np.round(l.coords[0],2).tolist(),end=np.round(l.coords[-1],2).tolist(),
                        nearest_m=round(float(gap.min()),2)))
    for a,b in ((1,4),(2,3)):
        separation=g.distance(links[order[a]],links[order[b]])
        if not 7.<separation<13.:
            raise ValueError('No paired carriageway')
    road=nodes['p'][184596]
    if nodes['signal'][184596]!=3590 or any(np.linalg.norm(road-links[order[i]].centroid.coords[0])>9. for i in (1,4)):
        raise ValueError('National intersection and signal no longer line up')
    inventory=OUTPUT.parent/'Footways'/'CrossingDecisions.csv'
    stripes={}
    for j,r in enumerate(rows(inventory)):
        if j not in (22876,22877,22878):
            continue
        if r['match']!='both' or r['signal']!='2' or r['source']!='district pin' or r['tile']!='15_0':
            raise ValueError('Unexpected municipal crossing')
        stripes[r['register']]=dict(record=j,pin=int(r['pin']),east=float(r['east']),south=float(r['south']))
    return dict(source=digest(source),crossings=stripes,inventory=digest(inventory),length_m=round(line.length,3),
        comparisons=out,imagery=[[19,447329,203034],[19,447329,203033],[19,447328,203032],[19,447328,203031],[19,447327,203031],[19,447327,203030],[19,447326,203029],[19,447325,203029],[19,447328,203033],[19,447329,203032],[19,447329,203031],[19,447327,203029],[19,447328,203030]],
        basis='Two lanes in each direction on the six paired national approach links. '
              'VWorld at z19 shows the continuing road and extra turning space. Capture dates unknown. '
              'The northern extension is a visual estimate. The 13.8 m modeled section matches the adjoining tile. '
              'Local turn bays, curb boundaries and median widths remain approximate. The unnamed links report '
              '40 km/h and the mapped way reports 50. Recorded here for review. No automatic assignment of a legal limit.')


def build(cache,atlas,roads):
    verify(OUTPUT)
    book=load(OUTPUT/'Restriping.json')
    if not book.get('parallel',{}).get('national'):
        raise ValueError('Apply pilot_parallel_links to the matched national road snapshot first')
    if 'dongnam' in book or digest(atlas)!=book['atlas']:
        raise ValueError('Use the original map index and the post-merge graph')
    if set(DONGNAM['edges']).intersection(k for r in book['selected'] for k in r['edges']):
        raise ValueError('Overlapping lane correction')
    info=evidence(*graph(cache),atlas,roads)
    info['previous']=book['after_sha']
    book['dongnam']=info
    book['sections']+=1
    book['links']+=len(DONGNAM['arcs'])
    book['selected'].append(DONGNAM)
    book['bases'][DONGNAM['basis']]=1
    binary=bytearray((METRO/'PilotLanes.bin').read_bytes())
    binary.extend(dongnam_bytes())
    struct.pack_into('<2I',binary,8,book['sections'],book['links'])
    with staged(OUTPUT,METRO,['Restriping.json'],['PilotLanes.bin'],['CurrentLines.csv','NarrowStreets.json']) as (ref,metro):
        target=metro/'PilotLanes.bin'
        target.write_bytes(binary)
        book['after_sha']=digest(target)
        (ref/'Restriping.json').write_text(json.dumps(book,ensure_ascii=False,separators=(',',':'))+'\n')
        verify(ref)
    print('Godeok',info['length_m'],len(DONGNAM['arcs']),len(info['crossings']))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('cache','atlas','roads'):
        p.add_argument(key,type=Path)
    a=p.parse_args()
    build(a.cache,a.atlas,a.roads)


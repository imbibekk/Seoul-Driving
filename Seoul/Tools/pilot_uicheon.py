"""Reproduce the paired lane correction at the end of Uicheon-ro.

Use the post-Dongnam road graph, its whole-city paint profile, the
national links and the original road and building atlases. No pixels
or API credentials are needed to replay this correction.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

import numpy as np

from pilot_corridors import Directions
from pilot_fit import placement,restrict,land,alignment
from pilot_records import load,rows,sha
from pilot_publish import staged
from pilot_rules import graph,OUTPUT,METRO
from pilot_uicheon_records import (ARCS,CURRENT,FILE,MOVES,REGISTER,SHAPES,WAY,WIDTH,
                                    alignment as encoded, lane_bytes)
from pilot_width_records import verify


def observations(cache,profile,national,nodes,edges):
    src=np.load(profile)
    if (not src['city'] or str(src['graph'])!=sha(cache/'graph.bin') or
            str(src['register'])!=sha(OUTPUT/'CurrentLines.csv')):
        raise ValueError('Use the original whole-city cross sections on the post-Dongnam graph')
    labels=load(cache/'matched.json')[str(WAY)]
    if labels.get('name')!=CURRENT['road'] or labels.get('lanes')!='4' or labels.get('oneway')!='no':
        raise ValueError('Review the OSM way again')
    ids={int(r['shape']):r for r in rows(OUTPUT/'CurrentLines.csv') if int(r['shape']) in SHAPES}
    if any(ids[j]['id']!=s or ids[j]['status']!='consistent' for j,s in zip(SHAPES,REGISTER,strict=True)):
        raise ValueError('Check the two margins and centre marking')
    lines=Directions(national)
    records=[]
    total=0.
    for k,a,b in ARCS:
        edge=edges[k]
        if (edge['a']!=a or edge['b']!=b or edge['way']!=WAY or edge['flags']!=20 or
                edge['lanes']!=2 or abs(edge['width']-6.4)>.01):
            raise ValueError(f'Check original approach link {k}')
    refs,table=src['ref'],src['sections']
    for k,a,b in ARCS[::2]:
        p=nodes['p'][a]
        u=nodes['p'][b]-p
        distance=float(np.linalg.norm(u))
        u/=distance
        total+=distance
        r=refs[k]
        count=int(r['count'])
        # The last piece ends at a large signal and has no usable paint.
        # Use only the national directions here, sampling roughly every metre.
        step=float(r['step']) if count else distance/round(distance)
        centres=p+np.outer((np.arange(count or round(distance))+.5)*step,u)
        pairs=[]
        for j,f,m,h,t,n,l in lines.pairs(CURRENT['road'],centres,u):
            if (f,t)==('1090001004','1090000904'):
                pairs.append([j,str(f),int(m),round(h,5),str(t),int(n),round(l,5)])
        section=table[r['first']:r['first']+count]
        paint=[]
        for j,s in enumerate(section):
            if (s['l_id'],s['mid'],s['r_id'])==SHAPES:
                paint.append([j,*[round(float(s[f]),5) for f in ('left','centre','right')]])
        records.append(dict(edge=k,cells=len(centres),step_m=step,pairs=pairs,paint=paint))
    if nodes['signal'][243172]!=1425:
        raise ValueError('The junction at the end of the approach changed')
    return total,records


def fit(nodes,e,atlas,blocks):
    places={}
    for k,a,b in ARCS:
        e['width'][k]=WIDTH
        e['lanes'][k]=4
    chain=[244007,244008,244009,244010,243172]
    for i,(a,distance) in enumerate(MOVES,1):
        before=nodes['p'][a]
        around=sorted(int(v) for v in e['b'][e['a']==a])
        adjacent=[int(k)for k in np.flatnonzero((e['a']==a)|(e['b']==a))]
        if (nodes['signal'][a]>=0 or len(adjacent)!=4 or around!=sorted([chain[i-1],chain[i+1]]) or
                any(e[k]['way']!=WAY for k in adjacent)):
            raise ValueError('Only adjust the interior vertices of this road')
        # Ease in and out short of each unchanged junction. The measured
        # centre offsets exceed the move, especially near the two ends.
        u=nodes['p'][chain[i+1]]-nodes['p'][chain[i-1]]
        u/=np.linalg.norm(u)
        after=np.float32(before+u[::-1]*[-1.,1.]*distance).astype(float)
        places[a]=dict(node=a,road=CURRENT['road'],ways=[WAY],before=before.tolist(),after=after.tolist(),
                       moved_m=round(distance,3),neighbours=around,edges=adjacent,
                       old_z=float(nodes['z'][a]),new_z=float(np.float32(land(after))))
    chosen=restrict(nodes,e,placement(places,atlas),blocks,approaches=True)
    if list(chosen)!=[k for k,_ in MOVES]:
        raise ValueError('Unverified tile, slope or building clearance')
    raw=alignment(struct.pack('<iii',0x31474c41,0,0),chosen)
    if raw!=encoded(list(chosen.values())):
        raise ValueError('Road, mesh and navigation vertex bytes differ')
    for k,r in chosen.items():
        nodes['p'][k]=r['after']
        nodes['z'][k]=r['new_z']
    return list(chosen.values()),raw


def build(cache,profile,national,atlas,blocks,out):
    verify(OUTPUT)
    book=load(OUTPUT/'Restriping.json')
    if ('uicheon' in book or 'dongnam' not in book or book['parallel']['national']!=sha(national)
            or book['atlas']!=sha(atlas) or set(CURRENT['edges']).intersection(
                k for r in book['selected'] for k in r['edges'])):
        raise ValueError('Expected the measured post-Dongnam lane revision and matching original atlases')
    n,e=graph(cache)
    length,links=observations(cache,profile,national,n,e)
    updates,raw=fit(n,e,atlas,blocks)
    book['uicheon']=dict(
        national=sha(national),register=sha(OUTPUT/'CurrentLines.csv'),prior=sha(cache/'graph.bin'),
        atlas=sha(atlas),blocks=sha(blocks),original_m=round(length,3),previous=book['after_sha'],
        updates=updates,binary=hashlib.sha256(raw).hexdigest(),aerial_tile='19/447147/202891',
        links=links,shapes=SHAPES,codes=REGISTER,
        scope='Approximate four-lane approach. The two directional road links and OSM give counts. '
              'Width is fitted to both margins. The final segment has no matched centre stripe. '
              'Two junctions retain their original locations. Near them the lateral correction is tapered. '
              'Aerial imagery was used only for visual checks.')
    book['sections']+=1
    book['links']+=len(ARCS)
    book['selected'].append(CURRENT)
    book['bases'][CURRENT['basis']]=1
    lanes=bytearray((METRO/'PilotLanes.bin').read_bytes())+lane_bytes()
    struct.pack_into('<2I',lanes,8,book['sections'],book['links'])
    if out.resolve()==(cache/'graph.bin').resolve():
        raise ValueError('Save the derived graph separately')
    with staged(OUTPUT,METRO,['Restriping.json'],['PilotLanes.bin',FILE],['CurrentLines.csv','NarrowStreets.json']) as (ref,metro):
        (metro/'PilotLanes.bin').write_bytes(lanes)
        (metro/FILE).write_bytes(raw)
        book['after_sha']=sha(metro/'PilotLanes.bin')
        (ref/'Restriping.json').write_text(json.dumps(book,ensure_ascii=False,separators=(',',':'))+'\n')
        verify(ref)
    out.write_bytes(struct.pack('<ii',len(n),len(e))+n.tobytes()+e.tobytes())
    print('Uicheon-ro',round(length,2),'m',len(ARCS),'links',len(updates),'adjusted interior vertices')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ('cache','profile','national','atlas','blocks','out'):
        p.add_argument(arg,type=Path)
    build(**vars(p.parse_args()))


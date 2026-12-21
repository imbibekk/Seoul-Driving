"""Regenerate the two reviewed 2+1 entries from Seoul's marking lines."""
import argparse
import csv
import json
from pathlib import Path

import numpy as np
from pilot_rules import METRO,OUTPUT,graph,digest
from pilot_register import accepted
from pilot_records import load
from pilot_stripes import FILES
from pilot_pocket_records import binary,fit,verify


def build(folder,source,atlas):
    n,e=graph(folder)
    raw=np.load(source)
    meta=load(OUTPUT.parent/'Field/Streets.json')['sources']
    if raw['stamps'].tolist()!=[meta[k] for k in FILES]:
        raise ValueError('Check the city marking layers')
    valid,_=accepted(METRO,OUTPUT)
    offsets=np.cumsum(np.r_[0,raw['sizes']])
    current=OUTPUT/'CurrentLines.csv'
    with current.open(encoding='utf-8-sig') as f:
        refs={int(row['shape']):row for row in csv.DictReader(f)}
    points=raw['xy']
    def line(k):
        i,=np.flatnonzero(raw['lines'][:,2]==k)
        if not valid[k]:
            raise ValueError('Unverified marking')
        return dict(shape=k,kind=int(raw['lines'][i,0]),id=refs[k]['id'],
                    geometry=points[offsets[i]:offsets[i+1]].round(6).tolist())
    targets=[
        (318755,382238690,222231,222232,[], '헌릉로569길', 'Three lanes tagged on the way. Two lanes face the stop bar. The opposite width is estimated.'),
        (460174,990620900,259238,195807,[250323,225178], '형촌길','Both margins, a yellow centre line and a dashed separator are mapped at the approach.')]
    ways={str(way) for _,way,*_ in targets}
    meshes=[]
    with atlas.open() as f:
        for record in f:
            if record.split(',',3)[2] in ways:
                meshes.append(json.loads(record))
    sections=[]
    for edge,way,bar,split,margins,road,note in targets:
        v=e[edge]
        i,j=int(v['a']),int(v['b'])
        reverse,=np.flatnonzero((e['a']==j)&(e['b']==i)&(e['way']==way))
        axis=n['p'][[i,j]]
        if v['way']!=way or v['flags']&(2|8|32|64|128) or v['lanes']!=2 or abs(float(v['width'])-6.4)>.01:
            raise ValueError('Recheck the physical approach at '+road)
        found=[]
        for tile,idx,w,width,lanes,_,flags,_,label,xy in meshes:
            if w!=way or label!=road or flags&11 or lanes!=2 or abs(width-6.4)>.01:
                continue
            for segment in range(1,len(xy)):
                ends=np.asarray(xy[segment-1:segment+1])[:,:2]
                for direction in (1,-1):
                    if np.max(np.abs(ends[::direction]-axis))<.01:
                        found.append([*map(int,tile.split('_')),idx,segment,direction])
        mesh,=found
        row=dict(road=road,way=way,nodes=[i,j],edges=[edge,int(reverse)],mesh=mesh,line=axis.tolist(),
                 bar=line(bar),split=line(split),margins=[line(k)for k in margins],note=note)
        row['profile']=fit(row)
        print(road,row['profile'])
        sections.append(row)
    path=METRO/'PilotPockets.bin'
    path.write_bytes(binary(sections))
    review=dict(graph=digest(folder/'graph.bin'),input=digest(current),sha256=digest(path),
        definition='Left margin, divider, separator, right margin in metres to the right of the road axis, then distance to stop bar and link length. Tapers are modelled. No turn permissions are inferred.',
        approaches=sections)
    (OUTPUT/'Pockets.json').write_text(json.dumps(review,ensure_ascii=False,indent=1)+'\n')
    verify(OUTPUT,{'Content/Metro/PilotPockets.bin':digest(path)})


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ['cache','lines','atlas']:
        p.add_argument(key,type=Path)
    args=p.parse_args()
    build(args.cache,args.lines,args.atlas)

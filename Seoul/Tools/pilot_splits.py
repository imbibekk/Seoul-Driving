"""Build the reviewed 2+1 section of Gwangpyeong-ro 34-gil.

Requires the graph after the alignment stage and the municipal line register.
Use the two actual lanes as the reference direction, here southbound. Keep
the side-street turning aperture. No new edges or traffic rules are added.
"""
import argparse
import json
import math
from pathlib import Path

import numpy as np
from pilot_registration import Lines,accepted
from pilot_records import load,rows,sha
from pilot_rules import graph,METRO,OUTPUT
from pilot_stripes import FILES
from pilot_split_records import encode,verify
from pilot_publish import staged

WAY=379533743
IMAGES=["19_203184_447238.jpg","19_203184_447239.jpg","19_203185_447238.jpg","19_203183_447238.jpg","19_203185_447239.jpg","19_203183_447239.jpg","19_203186_447238.jpg"]
MARKS={275575:1,277431:10,284384:10,275869:8,277430:6,281611:6,284385:8,
       284389:10,275873:10,284388:10,281615:1,281614:6,277439:6}


def build(cache,source,atlas,imagery):
    nodes,links=graph(cache)
    info=load(cache/'matched.json')[str(WAY)]
    if (info['name']!='광평로34길' or info.get('lanes') or info.get('oneway') or
        info['highway']!='residential'):
        raise ValueError('Recheck the Gwangpyeong segment')
    verified,meta=accepted(METRO,OUTPUT)
    sources=load(OUTPUT.parent/'Field/Streets.json')['sources']
    registry=sha(OUTPUT/'CurrentLines.csv')
    if registry!=meta['csv_sha256'] or np.load(source)['stamps'].tolist()!=[sources[k] for k in FILES]:
        raise ValueError('Use the current Seoul marking register')
    selected={}
    for r in rows(OUTPUT/'CurrentLines.csv'):
        k=int(r['shape'])
        if k in MARKS and MARKS[k]==int(r['kind']) and verified[k] and r['status']=='consistent':
            selected[k]=[r['id'],int(r['kind'])]
    if selected.keys()!=MARKS.keys():
        raise ValueError('Unregistered divider or margin')
    paint=Lines(source,np.flatnonzero(verified))
    matches=[]
    for line in atlas.open():
        if line.startswith('["10_10",7,'):
            tile,i,way,width,lanes,speed,flags,kind,name,points=json.loads(line)
            if (way,width,lanes,flags,kind,name)!=(WAY,13.8,4,0,'residential',info['name']):
                raise ValueError('Recheck the source tile')
            matches.append(points)
    points,=matches
    candidates=np.flatnonzero(links['way']==WAY)
    def locate(a,b):
        # The survey shifted a bend vertex by 74 cm. The mesh reader
        # applies that update before checking endpoints to 15 mm.
        good=candidates[(np.linalg.norm(nodes['p'][links['a'][candidates]]-a,axis=1)<.76)&
                        (np.linalg.norm(nodes['p'][links['b'][candidates]]-b,axis=1)<.76)]
        k,=good
        e=links[k]
        if int(e['flags'])&235 or int(e['lanes'])!=4 or abs(float(e['width'])-13.8)>.01:
            raise ValueError('Wrong section type')
        return int(k)
    parts=[]
    for j in range(2,9):
        a,b=points[j-1:j+1]
        k,r=locate(a,b),locate(b,a)
        v=links[k]
        low,high=map(int,(v['a'],v['b']))
        start,end=nodes['p'][[low,high]]
        length=math.dist(start,end)
        u=(end-start)/length
        count=math.ceil(length)
        dist=(np.arange(count)+.5)*(length/count)
        item=dict(mesh=[10,10,7,j,1],nodes=[low,high],edges=[k,r],
                  line=[start.tolist(),end.tolist()],sections=[],separators=[])
        for s,cut in zip(dist,paint.transverse(start+dist[:,None]*u,u),strict=True):
            here=round(float(s),4)
            row={shape:round(x,4) for x,kind,style,shape in cut if shape in selected}
            if all(id in row for id in (277431,275575,284384)):
                lo,mid,hi=[row[id] for id in (277431,275575,284384)]
                if not lo<mid<hi:raise ValueError('Painted road direction changed')
                for x,kind,style,shape in cut:
                    if lo<x<hi and kind in (5,6,7,8):
                        if shape not in (275869,277430,281611,284385):
                            raise ValueError(f'Unexpected white line {shape}')
                        item['separators'].append([here,shape,round(x,4)])
                item['sections'].append([here,lo,mid,hi])
            if j==7 and 284389 in row and 275873 in row:
                item.setdefault('mouth',[]).append([here,row[284389],row[275873]])
            if j==8:
                if all(id in row for id in (284388,281615,281614)):
                    item.setdefault('return_taper',[]).append([here,row[284388],row[281615],row[281614]])
                if 277439 in row and 281615 in row:
                    item.setdefault('return_separator',[]).append([here,row[277439],row[281615]])
        parts.append(item)
    record=dict(way=WAY,road=info['name'],edges=len(links),parts=parts,graph=sha(cache/'graph.bin'),
                register=registry,paint=selected,images={f:sha(imagery/f) for f in IMAGES},
                source='Seoul OA-15537, A058_L shape numbers and current register IDs. VWorld visual review, zoom 19.',
                method='Southbound separator, divider and both edges. The northbound lane opens into two near the next junction. Across the side road interpolate paired margins. The outer southbound margin at the return taper is estimated from the adjacent lane. The endpoints merge into the unchanged game mesh.')
    file='PilotSplits.bin'
    with staged(OUTPUT,METRO,['LaneSplits.json'],[file]) as (data,metro):
        packet=metro/file
        packet.write_bytes(encode(record))
        record['binary']=sha(packet)
        (data/'LaneSplits.json').write_text(json.dumps(record,ensure_ascii=False,separators=(',',':'))+'\n')
        verify(data,binary=packet,context=OUTPUT)
    print(len(parts),'mesh bindings',sum(len(p['sections']) for p in parts),
          'paired checks',sum(len(p['separators']) for p in parts),'separator checks')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('cache','source','atlas','imagery'):parser.add_argument(key,type=Path)
    args=parser.parse_args()
    build(args.cache,args.source,args.atlas,args.imagery)


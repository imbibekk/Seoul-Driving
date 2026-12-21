"""Second survey of the through-lane count on streets with missing OSM tags.

Use Seoul paint observations on both margins and the divider. Reject slices
with an intervening white stripe. Check the entire interval on VWorld and
retain contrary national lane counts in the audit. Width is a model of the
two through lanes, not a cadastral boundary or a claim about parking.
"""
import argparse
from collections import Counter
import json
import struct
from pathlib import Path

import numpy as np

from pilot_registration import Lines,road_cuts,accepted
from pilot_records import load,sha
from pilot_rules import graph,METRO,OUTPUT
from pilot_stripes import FILES
from pilot_width_records import BASIS,section_bytes,verify


# Way, road, tile, index, inclusive road segment interval, assessment and
# reference imagery. VWorld pixels stay outside the repository and game.
REVIEWS=[
    (250488582,"경인로53길","-10_7",53,6,6,
     "Conflicting national count. Paired 3.3 m margins beside the industrial block.",
     ["18_101572_223459.jpg","18_101573_223459.jpg"]),
    (1452320909,"양녕로20길","-3_9",232,2,2,
     "Between the two speed tables. Exclude the extra approach lane after the bend.",
     ["18_101583_223509.jpg","18_101584_223509.jpg"]),
    (172717830,"관천로","-5_9",16,1,4,
     "River bank. Cars parked diagonally behind the stripe do not define a through lane.",
     ["18_101586_223492.jpg","18_101586_223493.jpg","18_101587_223492.jpg","18_101587_223493.jpg"]),
    (467004009,"영신로9라길","-7_6",88,1,3,
     "Between the small roundabout and the diagonal junction. Three measured links.",
     ["18_101564_223481.jpg","18_101564_223482.jpg","18_101565_223481.jpg","18_101565_223482.jpg"]),
    (454158885,"이촌로","0_6",71,8,8,
     "At the construction frontage. Paired solid edges confirm one lane each way.",
     ["18_101560_223537.jpg","18_101560_223538.jpg"]),
    (379533743,"광평로34길","10_10",7,22,28,
     "Forest bend, continuing past the tile seam. The wider end includes a lateral flare.",
     ["18_101593_223615.jpg","18_101593_223616.jpg","18_101593_223617.jpg","18_101594_223615.jpg","18_101594_223617.jpg"]),
    (379533743,"광평로34길","9_10",16,1,4,
     "Same bend. Retain the extra pavement near the bus stops separately.",
     ["18_101593_223615.jpg","18_101593_223616.jpg","18_101593_223617.jpg","18_101594_223615.jpg","18_101594_223617.jpg"]),
    (123720785,"대사관로34길","2_4",18,1,1,
     "Long through section through the shopping block. Keep the adjacent junction strip.",
     ["18_101546_223554.jpg","18_101546_223555.jpg","18_101547_223554.jpg","18_101547_223555.jpg"]),
    (635356834,"북악산로","3_-3",175,11,11,
     "OSM and paint agree. The wider national link extends across the intersection.",
     ["18_101484_223561.jpg","18_101484_223562.jpg","18_101485_223561.jpg","18_101485_223562.jpg"]),
    (1054128601,"정릉천동로","5_-1",303,4,6,
     "OSM and two paired margins below the flyover. Limited aerial visibility.",
     ["18_101503_223575.jpg","18_101503_223576.jpg","18_101504_223575.jpg","18_101504_223576.jpg"]),
    (37403488,"휘경로","7_-3",1,1,1,
     "Matches the two national through lanes, up to the extra lane near the junction.",
     ["18_101489_223596.jpg","18_101489_223597.jpg","18_101490_223596.jpg","18_101490_223597.jpg"]),
    (520021677,"석계로","7_-5",203,16,17,
     "Along the rail tracks. Paired 3.7 m margins on the two-way portion.",
     ["18_101468_223596.jpg","18_101468_223597.jpg"]),
    (278199770,"사당로2자길","-2_9",45,3,5,
     "Separate two-way arm next to the busier road. No third longitudinal marking.",
     ["18_101583_223523.jpg","18_101584_223523.jpg"]),
]


def observations(a,b,lines):
    length=np.linalg.norm(b-a)
    u=(b-a)/length
    count=int(np.ceil(length/1.5))
    d=(np.arange(count)+.5)*(length/count)
    sections=lines.transverse(a+d[:,None]*u,u)
    # Keep apertures and flares out of the two-lane estimate. They are
    # reported with each street and do not receive a new through lane.
    paired=[]
    extra=[]
    for i,cross in enumerate(sections):
        valid=road_cuts(2,cross)
        if valid:
            paired.append([i,valid])
        if any(k in (6,8) and abs(x)<6. for x,k,t,key in cross):
            extra.append(i)
    return dict(length_m=round(float(length),4),cells=count,paired=paired,separators=extra)


def key(way,a,b):
    return (way,*np.rint(100*np.array([a[:2],b[:2]])).astype(int).flatten())


def apply(cache,prior,material,atlas,imagery):
    n,e=graph(prior)
    doc=load(prior/'Restriping.json')
    src=prior/'PilotLanes.bin'
    if sha(src)!=doc['after_sha'] or sha(atlas)!=doc['atlas'] or 'width_review' in doc:
        raise ValueError('Use the preceding lane audit and matching road archive')
    raw=src.read_bytes()
    version,arcs,sections,count=struct.unpack_from('<4I',raw)
    if (version,arcs,sections,count)!=(0x324e4c50,len(e),doc['sections'],doc['links']):
        raise ValueError('Unexpected lane file')
    valid,info=accepted(METRO,OUTPUT)
    sources=load(OUTPUT.parent/'Field/Streets.json')['sources']
    registry=sha(OUTPUT/'CurrentLines.csv')
    if registry!=info['csv_sha256'] or np.load(material)['stamps'].tolist()!=[sources[k]for k in FILES]:
        raise ValueError('Use the registered municipal line materials')
    paint=Lines(material,np.flatnonzero(valid))
    wanted={r[0] for r in REVIEWS}
    old=n['p'].copy()
    for change in [prior/'StreetAlignment.json',OUTPUT/'Measured.json']:
        for r in load(change)['updates']:
            old[r['node']]=r['before']
    tags=load(cache/'matched.json')
    lookup={}
    for j in np.flatnonzero(np.isin(e['way'],list(wanted))):
        v=e[j]
        p=key(int(v['way']),old[v['a']],old[v['b']])
        if p in lookup:raise ValueError('Ambiguous directed section')
        lookup[p]=int(j)
    mesh={}
    for line in atlas.open():
        if int(line.split(',',3)[2]) not in wanted:continue
        tile,i,way,width,lanes,speed,flags,kind,road,pts=json.loads(line)
        if flags&11:continue
        mesh[tile,i]=(way,road,width,lanes,flags,pts)
    checks=[]
    taken={j for r in doc['selected'] for j in r['edges']}
    tiles={(r['tile'],r['index']) for r in doc['selected']}
    buf=bytearray(raw)
    for way,name,tile,i,first,last,note,images in REVIEWS:
        tag=tags[str(way)]
        w,street,width,lanes,flags,pts=mesh[tile,i]
        if ((w,street)!=(way,name) or tag.get('name')!=name or tag.get('lanes') not in (None,'2') or
                (tile,i) in tiles or not 1<=first<=last<len(pts) or lanes not in (3,4)):
            raise ValueError('Unverified lane change on '+name)
        tiles.add((tile,i))
        records=[]
        for ix in range(first,last+1):
            a,b=pts[ix-1:ix+1]
            edges=[lookup[key(w,a,b)],lookup[key(w,b,a)]]
            forward=e[edges[0]]
            detail=observations(n[forward['a']]['p'],n[forward['b']]['p'],paint)
            identity=[]
            for k in edges:
                v=e[k]
                if (v['way']!=way or v['flags']&(2|8|32|64|128) or k in taken or v['lanes']!=lanes or
                        abs(width-v['width'])>.01):
                    raise ValueError('Unexpected lane or grade at '+str(k))
                taken.add(k)
                identity.append([k,int(v['a']),int(v['b'])])
            records.append(dict(segment=ix,arcs=identity,**detail))
        changes=dict(way=way,road=name,tile=tile,index=i,first=first,last=last,old=lanes,target=2,
                     flags=flags,width_m=width,estimated_width_m=6.4,basis=BASIS,osm_lanes=tag.get('lanes'),
                     edges=[k for rec in records for k,_,_ in rec['arcs']])
        npaired=sum(len(rec['paired']) for rec in records)
        total=sum(rec['cells'] for rec in records)
        if width<9. or npaired<5 or npaired<.28*total:
            raise ValueError('Insufficient lane width or paired paint '+name)
        print(name,tile,len(changes['edges']),npaired,'/',sum(rec['cells']for rec in records),
              'intermittent separators',sum(len(rec['separators'])for rec in records))
        checks.append(dict(**changes,note=note,observations=records,
                           images={name:sha(imagery/name) for name in images}))
        doc['selected'].append(changes)
        buf.extend(section_bytes(checks[-1]))
    struct.pack_into('<2I',buf,8,len(doc['selected']),len(taken))
    from pilot_publish import staged
    with staged(OUTPUT,METRO,['NarrowStreets.json','Restriping.json'],['PilotLanes.bin'],
                ['CurrentLines.csv']) as (data,metro):
        blob=metro/'PilotLanes.bin'
        blob.write_bytes(buf)
        dest=data/'NarrowStreets.json'
        audit=dict(previous=sha(src),binary=sha(blob),lines=registry,graph=sha(prior/'graph.bin'),
                   sections=checks,archive=sha(atlas),aerial='VWorld, capture date unknown. Visual review only.',
                   note='Two 3.2 m through lanes. Exclude parking, shoulder and local flare width. '
                        'VWorld and municipal geometry can predate the national count. See LaneAudit.csv for conflicts.')
        dest.write_text(json.dumps(audit,ensure_ascii=False,indent=1)+'\n')
        doc.update(width_review=sha(dest),sections=len(doc['selected']),links=len(taken),after_sha=sha(blob),
                   bases=dict(Counter(r['basis']for r in doc['selected'])))
        (data/'Restriping.json').write_text(json.dumps(doc,ensure_ascii=False,separators=(',',':'))+'\n')
        verify(data)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','prior','material','atlas','imagery'):
        parser.add_argument(name,type=Path)
    apply(**vars(parser.parse_args()))


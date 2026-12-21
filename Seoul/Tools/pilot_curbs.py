"""Bind measured markings and aerial checks to the existing street meshes."""
import argparse
import json
from pathlib import Path

import numpy as np
from pilot_rules import METRO,OUTPUT,graph
from pilot_register import accepted
from pilot_records import load,sha,rows
from pilot_stripes import FILES
from pilot_curb_records import binary,verify,cuts



# Directed link, opposing link, way, street, national link, public line IDs,
# and the aerial index checked for continuity. Aerial images stay local.
DIVIDERS=[
    (42798,42766,908414881,'신정로7길','1140044700',[49466,49467,49724],
     ["18_101568_223431.jpg","18_101569_223431.jpg","18_101568_223432.jpg","18_101569_223432.jpg"]),
    (449889,449892,218649800,'삼양로','1080010102',[62383,62385,62437,152118],
     ["18_101447_223562.jpg","18_101448_223562.jpg","18_101447_223563.jpg","18_101448_223563.jpg"]),
    (117045,117997,206464286,'쑥고개로','1200003003',[164617,188778,188782],
     ["18_101595_223511.jpg","18_101596_223511.jpg","18_101595_223512.jpg","18_101596_223512.jpg"]),
    (248958,248957,464777204,'버드나루로','1180034203',[133384,137897,137905,328329],
     ["18_101548_223482.jpg","18_101549_223482.jpg","18_101548_223483.jpg","18_101549_223483.jpg"]),
    (474324,474326,519586238,'해등로','1090008104',[165336,195009,329641],
     ["18_101431_223569.jpg","18_101432_223569.jpg","18_101431_223570.jpg","18_101432_223570.jpg"]),
    (157277,156899,452574897,'여의동로','1180018709',[135653,142055,252686,258921],
     ["18_101560_223504.jpg","18_101560_223505.jpg"]),
    (604801,604803,37400290,'동일로205길','1100019602',[24210,42040,75494],
     ["18_101447_223597.jpg","18_101447_223598.jpg"]),
    (240650,240535,626873572,'독산로','1170009002',[227557,227690,236478],
     ["18_101596_223480.jpg","18_101597_223480.jpg"]),
    (357985,358642,392694216,'마천로','1230022302',[204449,204450,204451],
     ["18_101568_223641.jpg","18_101568_223642.jpg"]),
]

def build(folder,source,atlas,imagery):
    n,e=graph(folder)
    raw=np.load(source)
    meta=load(OUTPUT.parent/'Field/Streets.json')['sources']
    if raw['stamps'].tolist()!=[meta[k] for k in FILES]:
        raise ValueError('Check the city marking layers')
    valid,_=accepted(METRO,OUTPUT)
    offsets=np.cumsum(np.r_[0,raw['sizes']])
    current=OUTPUT/'CurrentLines.csv'
    refs={int(r['shape']):r for r in rows(current)}
    def line(k):
        i,=np.flatnonzero(raw['lines'][:,2]==k)
        if not valid[k]:
            raise ValueError('Unverified marking')
        return dict(shape=k,kind=int(raw['lines'][i,0]),id=refs[k]['id'],
                    geometry=raw['xy'][offsets[i]:offsets[i+1]].round(6).tolist())
    prior={v['node']:v for name in ('Measured','StreetAlignment')
           for v in load(OUTPUT/(name+'.json'))['updates']}
    from pilot_curve_records import verified as curves
    curves(OUTPUT)
    for record in load(OUTPUT/'Curves.json')['updates']:
        k=record['node']
        before=prior.get(k,record)['before']
        prior[k]=dict(record,before=before)
    widths=load(OUTPUT/'Restriping.json')
    if 'uicheon' in widths:
        from pilot_uicheon_records import check
        for record in check(OUTPUT,widths,OUTPUT.parents[1]/'Content/Metro')['updates']:
            if record['node'] in prior:
                raise ValueError('Duplicate Uicheon-ro adjustment')
            prior[record['node']]=record
    for index,rec in prior.items():
        if np.linalg.norm(n['p'][index]-rec['after'])>.005:
            raise ValueError('Road alignment revision changed')
    table=[]
    relevant={str(row[2]) for row in DIVIDERS}|{'517213067','382305267','1533106754','1205728388'}
    with atlas.open() as f:
        for record in f:
            if record.split(',',3)[2] in relevant:
                table.append(json.loads(record))
    stops={r['id']:[float(r['x']),float(r['y'])] for r in rows(OUTPUT/'Origins.csv')
           if r['id']in ('bus-114000283','bus-114000288')}
    targets=[
        (555209,555211,382305267,2,'동일로227길',dict(model='paired_paint',
             markings=[line(k)for k in [312705,312388,312703,75041,75042,75039,312702]],
             note='Seoul paired margins and divider, with dashed markings. The busier approach has extra pavement. '
                  'Keep one through lane in each direction, as in the two national links and OSM. '
                  'Ease back to the original intersection inside the unmeasured area.')),
        (42477,42476,517213067,4,'신정로7길',dict(model='aerial_curve',stops=stops,
             tile=[18,223430,101565],samples=[[80,-20],[105,14],[125,42],[129,50],[141,62],[152,74],
                    [155,78],[160,84],[163,90],[167,96],[174,108],[177,114],[183,126],[190,140],[204,186]],
             images={name:sha(imagery/name) for name in ['18_101564_223430.jpg','18_101565_223430.jpg']},
             note='Hand-read stripe centres on VWorld satellite imagery, unknown capture date. '
                  'Approximate lane centre with original nominal width and approved stop locations checked on opposite sides.'))]
    pin,=[[float(r['x']),float(r['y'])] for r in rows(OUTPUT/'Origins.csv') if r['id']=='bus-100000390']
    bus,=[r for r in table if r[2]==1205728388 and r[0]=='1_0' and r[7]=='busway']
    if not any(np.linalg.norm(np.array(p[:2])-[1081.5,414.98])<.01 for p in bus[-1]):
        raise ValueError('Busway moved')
    targets.append((388802,-1,1533106754,2,'종로',dict(model='median_stop',busway=1205728388,
           stops={'bus-100000390':pin},markings=[line(i)for i in [207665,191964,207439,207440]],
           images={name:sha(imagery/name) for name in ['19_203024_447085.jpg','18_101512_223542.jpg']},
           note='ARS 01015, two solid edges parallel to the yellow line and the eastbound dashed stripe. '
                'Median confirmed visually on VWorld aerial imagery. Length is the local modelled boarding section.')))
    for a,b,way,name,link,keys,tiles in DIVIDERS:
        targets.append((a,b,way,4,name,dict(model='registered_divider',national=link,
             markings=[line(k) for k in keys],images={name:sha(imagery/name) for name in tiles},
             note='OA-15537 divider with paired margins. Original junctions retained. '
                  'Kerbs interpolate across missing sections. Lane widths beyond the registered two-lane core are estimates. '
                  'VWorld overview checked visually, acquisition date unknown.')))
    profiles=[]
    for k,other,way,lanes,name,params in targets:
        r=e[k]
        i,j=int(r['a']),int(r['b'])
        old=np.array([prior.get(z,{}).get('before',n['p'][z])for z in [i,j]])
        axis=n['p'][[i,j]]
        if other<0:
            if (r['flags']&(2|8|32|64|128))!=8 or r['way']!=way or r['lanes']!=2:
                raise ValueError('Changed divided road')
        else:
            v=e[other]
        if other>=0 and (v['a']!=j or v['b']!=i or any(link['lanes']!=lanes or link['way']!=way or
                link['flags']&(2|8|32|64|128) for link in [r,v])):
            raise ValueError('Check two-way road '+name)
        found=[]
        for tile,idx,w,width,count,_,flags,_,label,xy in table:
            if w!=way or label!=name or flags&11!=(8 if other<0 else 0) or count!=lanes or abs(width-r['width'])>.01:
                continue
            for segment in range(1,len(xy)):
                ends=np.asarray(xy[segment-1:segment+1])[:,:2]
                for direction in (1,-1):
                    if np.max(np.abs(ends[::direction]-old))<.01:
                        found.append([*map(int,tile.split('_')),idx,segment,direction])
        if len(found)!=1:
            raise ValueError(f'Expected one mesh on {name} ({k}), got {len(found)}')
        mesh,=found
        row=dict(road=name,way=way,nodes=[i,j],edges=[k,other],mesh=mesh,line=axis.tolist(),lanes=lanes,**params)
        band=np.asarray(cuts(row))
        print(name,len(band),'maximum slope',np.abs(np.diff(band,axis=0)).max(axis=0).round(3))
        profiles.append(row)
    file=METRO/'PilotCurbs.bin'
    file.write_bytes(binary(profiles))
    doc=dict(graph=sha(folder/'graph.bin'),binary=sha(file),profiles=profiles,
             markings=sha(current),origins=sha(OUTPUT/'Origins.csv'))
    (OUTPUT/'CurbProfiles.json').write_text(json.dumps(doc,ensure_ascii=False,indent=1)+'\n')
    verify(OUTPUT,{'Content/Metro/PilotCurbs.bin':sha(file)})


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ['cache','lines','atlas','imagery']:
        p.add_argument(key,type=Path)
    args=p.parse_args()
    build(args.cache,args.lines,args.atlas,args.imagery)


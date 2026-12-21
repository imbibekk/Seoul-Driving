"""Match game landmarks to their buildings without changing road or walking starts."""
import argparse
import base64
import csv
import math
import struct
from pathlib import Path

import numpy as np
import shapely as geo
from pilot_city_model import AT, M, P, csvrows, encode, lines, read, sha, write
from pilot_reference import BASE, marker

# One visual Kakao Map check per district. These are game feature IDs.
# A label on the same block cannot establish a footprint, floor count or entrance.
SITES = """g26279-9 g33774-2 g7029-13 g67545 g22209-6 g14694-18 g12359-18
g19385-10 g15044-15 g85353 g14421-14 g27937-4 g9521 g18964-2 g6120-6
g48003-6 g40993-5 g23330-15 g58645 g15284-7 g26080-3 g28237-16
g6528-10 g21704-12 g8800-2""".split()
UNCERTAIN = {'g18964-2'}
LISTING = {'g33774-2','g85353'}
COMPLEX = {'g14421-14','g27937-4','g48003-6'}
ALIASES = {'g40993-5':'노원구민의전당','g26080-3':'소월아트홀'}


def gate():
    # MetroStreets.inl skips the last 1748 faces in the current square.
    path=M/'Landmarks.bin'
    with path.open('rb') as f:
        if struct.unpack('<I',f.read(4))[0]!=63304:
            raise ValueError('Recheck heritage mesh edition')
        a=np.fromfile(f,dtype=[('rgb','<u4'),('v','<f4',(3,3))],count=61556)
    centres=a['v'].mean(1)
    gate=a[(centres[:,1]<-198)&(abs(centres[:,0]+16)<45)]
    if len(gate)!=29088:raise ValueError('Recheck gate range')
    v=gate['v'].reshape(-1,3)
    # Centre of the actual gate model, inside the mapped game footprint 170199440.
    xy=((v.max(0)+v.min(0))/2)[:2]
    return [round(float(x),3) for x in xy],round(float(v[:,2].max()),2),gate.tobytes()


def build(atlas,out):
    blocks=atlas/'blocks.jsonl'
    if sha(blocks)!=read(P/'Footprints.json')['blocks_sha256']:
        raise ValueError('Wrong footprint edition')
    visits=read(AT/'Visits.json')
    if [v['building'][3] for v in visits]!=SITES:
        raise ValueError('Review changed landmark IDs before carrying over checks')
    wanted={tuple(v['building'][:2]):v for v in visits}
    found={}
    for t,i,tag,h,kind,levels,reported,name,typ,ring,holes in lines(blocks):
        if (t,i) not in wanted:continue
        v=wanted[t,i]
        if tag!=v['building'][3] or v['registry'][:2]!=[t,i]:
            raise ValueError('Mixed building records')
        shape=geo.Polygon(ring,holes)
        if not shape.is_valid:shape=shape.buffer(0)  # Match atlas_lib's polygon repair.
        if not shape.is_valid or not shape.contains(geo.Point(v['registry'][9])):
            raise ValueError('Check position in '+tag)
        found[tag]=v
    origins={r['id']:r for r in csvrows(P/'Origins.csv')}
    starts={r['id']:r for r in csvrows(P/'Starts.csv')}
    anchors={}
    checks=[]
    def xy(row):return [float(row[k]) for k in 'xy']
    def add(key,source,point,h,status,alias=''):
        r,s=origins[key],starts[key]
        access,car=xy(r),xy(s)
        url=BASE+'map/'+marker(alias or r['name'],point)
        lat,lon=map(float,url.rsplit(',',2)[1:])
        a=dict(name=r['name'],district=r['district'],feature=source,x=point[0],y=point[1],
               height=h,access=access,car=car,lat=lat,lon=lon,alias=alias,comparison=status,
               geometry_verified=False,source='Game',url=url)
        anchors[key]=a
        checks.append(dict(id=key,district=a['district'],name=a['name'],map_label_alias=alias,
                           game_feature=source,kakao_visual_check=status,geometry_verified='no',
                           access_offset_m=round(math.dist(point,access),1),
                           car_offset_m=round(math.dist(point,car),1),feature_url=url,
                           access_url=BASE+'map/'+marker('Game access',access),
                           road_url=BASE+'map/'+marker('Car',car)))
    point,h,mesh=gate()
    add('start-palace','Gwanghwamun mesh',point,h,'Gate on same site')
    add('start-yonsei','Roadside arrival',xy(origins['start-yonsei']),0,'Intersection by campus')
    for i,tag in enumerate(SITES):
        v=found[tag]
        key='landmark-'+str(i)
        r=origins[key]
        if (v['district'],v['name'],v['point'])!=(r['district'],r['name'],xy(r)):
            raise ValueError('Approach changed for '+key)
        status=('Exact building uncertain' if tag in UNCERTAIN else 'Same complex' if tag in COMPLEX
                else 'Venue inside building' if tag=='g26080-3' else 'Listing near site' if tag in LISTING
                else 'Different label' if tag in ALIASES else 'Label at site')
        add(key,tag,v['registry'][9],v['registry'][5],status,ALIASES.get(tag,''))
    if len({v['district'] for v in visits})!=25:raise ValueError('Incomplete districts')
    (P/'PlaceAnchors.json').write_text(encode(anchors)+'\n')
    with (out/'PlaceChecks.csv').open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,list(checks[0]))
        w.writeheader()
        w.writerows(checks)
    write(out/'tiles/gate.js',base64.b64encode(mesh).decode())
    write(out/'tiles/anchors.js',anchors)
    print(len(anchors),'place checks',checks[0],flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('atlas',type=Path)
    p.add_argument('out',type=Path)
    a=p.parse_args()
    build(a.atlas,a.out)

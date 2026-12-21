"""Read the local game review tiles for live street inspections. No web requests."""
import base64
import gzip
import hashlib
import json
import math
from functools import lru_cache
from pathlib import Path
from pilot_client import DATA, ROOT, DEGREES_X, DEGREES_Y
from pilot_reference import BASE, marker

CITY=ROOT.parent/'City'


@lru_cache(maxsize=24)
def unpack(path,key,digest):
    raw=path.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=digest:raise ValueError('Stale city tile '+key)
    # Parse the generated file as data. Never run JavaScript in the game agent.
    label,blob=json.loads('['+raw.decode().strip().removeprefix('cityLoad(').removesuffix(')')+']')
    if label!=key:raise ValueError('Wrong tile '+key)
    return json.loads(gzip.decompress(base64.b64decode(blob,validate=True)))


def closest(point,chain,closed=False):
    x,y=point
    result=(math.inf,None)
    inside=False
    ax,ay=chain[-1] if closed else chain[0]
    for bx,by in chain:
        u,v=bx-ax,by-ay
        if (ay>y)!=(by>y) and x<ax+u*(y-ay)/v:inside=not inside
        z=u*u+v*v
        t=max(0,min(1,((x-ax)*u+(y-ay)*v)/z)) if z else 0
        p=ax+t*u,ay+t*v
        d=math.dist(point,p)
        if d<result[0]:result=d,p
        ax,ay=bx,by
    return result,closed and inside


def building_gap(point,ring,holes,extra):
    best=math.inf
    for shell,voids in [(ring,holes),*extra]:
        (distance,_),inside=closest(point,shell,True)
        best=min(best,distance)
        for hole in voids:
            (gap,_),courtyard=closest(point,hole,True)
            best=min(best,gap)
            if courtyard:inside=False
        if inside:return 0.
    return best


def nearby(lat,lon,radius_m=60,limit=4,city=CITY):
    meta=city/'Manifest.json'
    if not meta.exists():raise ValueError('Open the Roads edition with its adjacent City directory.')
    manifest=json.loads(meta.read_bytes())
    if manifest['graph_sha256']!=json.loads((DATA/'Rules.json').read_bytes())['graph_sha256']:
        raise ValueError('Game and review graph differ')
    x,y=point=((lon-126.977)*DEGREES_X,(37.574-lat)*DEGREES_Y)
    buckets={k:[] for k in ('buildings','streets','places','crossings','driving_links')}
    def add(group,d,key,name,pos,**fields):
        if d<=radius_m:
            buckets[group].append(dict(id=key,name=name,distance_m=round(d,2),
                url=BASE+'map/'+marker(name,pos),**fields))
    if 'audits' in manifest['files']:
        buckets['street_checks']=[]
        for r in unpack(city/'tiles/audits.js','audits',manifest['files']['audits']):
            pos=[r['x'],r['y']]
            add('street_checks',math.dist(point,pos),'check-'+str(r['id']),r['name'],pos,
                street=r['street'],building=r['block'],method=r['method'],note=r['note'],
                initial_overlap_m2=r['area'],game_overlap_m2=r['remaining'],sample_origin=r['origin'],
                kakao_reference=r['map'],matching_starts=r['departures'])
    gate=json.loads((DATA/'GateRing.json').read_bytes())
    a=unpack(city/'tiles/anchors.js','anchors',manifest['files']['anchors'])['start-palace']
    add('buildings',building_gap(point,gate['ring'],[],[]),'mesh:gate',a['name'],
        [a['x'],a['y']],height_m=a['height'],height_basis='game mesh',outline='base')
    for k,box in manifest['bounds'].items():
        left,top,right,bottom=box
        if x<left-radius_m or x>right+radius_m or y<top-radius_m or y>bottom+radius_m:continue
        blocks,roads,nav,places,cross=unpack(city/'tiles'/(k+'.js'),k,manifest['files'][k])
        for i,name,typ,h,src,kind,ring,holes,p,*repair in blocks:
            passage=manifest.get('passages',{}).get(f'b:{k}:{i}')
            if passage and not passage.get('top'):continue
            d=building_gap(point,ring,holes,repair[0] if repair else [])
            if passage:
                add('buildings',d,f'b:{k}:{i}',passage['name'],p,ground_level_open=True,
                    height_m=passage['top'],height_basis='clearance estimate',outline=passage['type'])
                continue
            add('buildings',d,f'b:{k}:{i}',name or (typ if typ and typ!='yes' else 'Building'),p,height_m=h,
                height_basis=['estimated','source','register'][src],outline=repair[1] if repair else 'base')
        for i,name,kind,w,lanes,pts,_,*sides in roads:
            (d,p),_=closest(point,pts)
            if d>radius_m:continue
            change={}
            if sides:
                # Interpolate the same two variable road margins as the viewer.
                left,right=sides
                best=(math.inf,None)
                for a,b,l,r,c,e in zip(pts,pts[1:],left,right,left[1:],right[1:]):
                    u,v=b[0]-a[0],b[1]-a[1]
                    q=u*u+v*v
                    t=max(0,min(1,((p[0]-a[0])*u+(p[1]-a[1])*v)/q)) if q else 0
                    dist=math.dist(p,[a[0]+u*t,a[1]+v*t])
                    if dist<best[0]:
                        blend=lambda x,y:[x[j]+(y[j]-x[j])*t for j in range(2)]
                        best=dist,math.dist(blend(l,c),blend(r,e))
                change=dict(nominal_width_m=w,surface='fitted')
                w=round(best[1],3)
            add('streets',d,f'r:{k}:{i}',name or kind,p,kind=kind,width_m=w,lanes=lanes,**change)
        for i,a,b,c,e,w,n in nav:
            (d,p),_=closest(point,[(a,b),(c,e)])
            add('driving_links',d,'edge:'+str(i),'Drive '+str(i),p,width_m=w,lanes=n)
        for key,kind,name,p,extra in places:
            if name:add('places',math.dist(point,p),key,name,p,kind=kind)
        for key,a,b,u,v,length,width in cross:
            (d,p),_=closest(point,[(a-u*length/2,b-v*length/2),(a+u*length/2,b+v*length/2)])
            add('crossings',d,'c:'+str(key),'Crossing',(a,b),length_m=length,width_m=width)
    return dict(source='Game geometry',comparison='Kakao Map',geometry_verified=False,
                reference=BASE+'map/'+marker('Inspect',point),radius_m=radius_m,
                distances='Horizontal metres to footprints, centre lines or point pins. Levels ignored.',
                **{k:sorted(v,key=lambda r:(r['distance_m'],r['id']))[:limit] for k,v in buckets.items()})


"""Match verified Seoul roof crossings to the city's tile-local road IDs.

This is an offline build step. Keep imagery in the local review cache.
Map outlines and intersections constrain XY. The shallow raster cannot
resolve a path above a lower road, so deck elevations are model values.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'Reference/Pilot'
PACK = ROOT / 'Content/Metro'
HEADER = ROOT / 'Source/Seoul/Public/PilotCrests.inl'
PAGE = 'RoofCrossings.json'

# Strip, primary path, attached paths that share a mapped vertex inside
# the sloping approach, reference tiles checked on the VWorld aerial layer.
SITES = {
    370736544: (51, 701121361, (), [(447136,203220)]),
    381941448: (52, 1392679409, (1548782261,1548782265), [(447119,203062)]),
    469280634: (55, 1305368560, (380123837,1367926037), [(447177,202900)]),
    522941410: (57, 1469004677, (946767613,1469004678), [(447186,203240)]),
    554727794: (62, 1458475501, (), [(446853,203180)]),
    590233055: (64, 1464128196, (), [(446868,203182)]),
    590233099: (65, 1464128196, (), [(446865,203184)]),
    1122019323: (69, 946506420, (946506418,), [(447042,203156)]),
    1452320910: (75, 1452320911, (1452320912,1452320913,283920724,283920724), [(447018,203166),(447019,203166)]),
    414842971: (425, 425371585, (), [(447200,202961),(447202,202961)]),
}
HALL = (380240545, 'g18848-8', '4_-7', 925)
LANDING = (554727794, 554727795, '-13_9', 98)
BANK = (204146817, 160)
FILES = ('PilotSurfaces.bin','PilotOpenings.bin','PilotBanks.bin','PilotVaults.bin')


def sha(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''):
            h.update(chunk)
    return h.hexdigest()


def check(ok,reason):
    if not ok:
        raise ValueError(reason)


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def aerial(cache,cells):
    return [dict(z=19,x=x,y=y,sha256=sha(cache/f'19_{y}_{x}.jpg'))for x,y in cells]


def lines(data):
    out={}
    for i,r in enumerate(read(data/'Underpasses.json')['accepted']):
        out[r['way']]=(48+i,r['vertices_xy'],r['model_width_m']/2)
    for r in read(data/'SharedPassages.json')['facilities']:
        out[r['way']]=(421+r['strip'],r['points'],r['modeled_width_m']/2)
    return out


# Aerial evidence places the short rows of marked stalls transverse to
# the parallel service drive. Keep the existing simulated fleet and
# assign these three bays to the upper surface only.
BAYS=((75,138,94),(76,108,94),(77,53,94))


def world(px,py):
    x=(447202+px/256)/2**19
    y=(202961+py/256)/2**19
    lon=x*360-180
    lat=math.degrees(math.atan(math.sinh(math.pi*(1-2*y))))
    return [round((lon-126.977)*111320*math.cos(math.radians(37.574)),3),
            round((37.574-lat)*111320,3)]


def parking(pack):
    import struct
    path=pack/'Kerb/8_-4.bin'
    raw=path.read_bytes()
    magic,count=struct.unpack_from('<ii',raw)
    check(magic==0x4b524231 and count>77 and len(raw)==8+count*28,'Invalid car layout')
    slots=[]
    for i,px,py in BAYS:
        x,y,u,v=struct.unpack_from('<ffff',raw,8+i*28)
        target=world(px,py)
        check(math.dist(target,[x,y])<18 and abs(u)>.99,'Changed parking row')
        slots.append(dict(index=i,previous=[round(x,4),round(y,4)],centre=target,
                          pixel=[px,py],axis=[0,1 if u>0 else -1]))
    return dict(way=414842971,strip=425,tile='8_-4',file=sha(path),bays=slots,
                bounds=[*world(24,38),*world(147,108)],
                limits='Row alignment and lot extent from the aerial reference. Bay centres, occupants and ramp height are simulated.')


def fit(cache,atlas,photos):
    import numpy as np
    import shapely as g
    from pilot_rules import graph
    from pilot_levels import land

    n,e=graph(cache)
    lower=lines(DATA)
    ways={upper for _,upper,_,_ in SITES.values()}|{LANDING[1]}
    ways.update(k for _,_,attached,_ in SITES.values() for k in attached)
    candidates=[]
    for raw in (atlas/'roads.jsonl').open('rb'):
        if int(raw.split(b',',3)[2]) not in ways:continue
        tile,i,k,width,_,_,flags,kind,name,points=json.loads(raw)
        candidates.append((tile,i,k,width,flags,kind,name,points))
    records=[]
    for way,(strip,main,joins,images) in SITES.items():
        index,points,half=lower[way]
        check(index==strip,'Changed strip numbering')
        axis=g.LineString(points)
        vehicles=way==414842971
        paths=[]
        joined=set()
        for k in (main,*joins):
            hits=[r for r in candidates if r[2]==k and g.LineString(r[-1]).distance(axis)<half+26.]
            if k==283920724:
                # The western landing meets this trail on both sides of a tile seam.
                hits=[r for r in hits if set(map(tuple,r[-1]))&joined and not
                      any(p['tile']==r[0] and p['index']==r[1] for p in paths)]
            check(len(hits)==1,f'Ambiguous trail or service crossing {k}')
            tile,i,_,w,f,kind,name,pts=hits[0]
            check((f==0 and kind=='service')if vehicles else (f==1 and kind in ('footway','path')),
                  f'Changed upper surface {k}')
            curve=g.LineString(pts)
            tie=None
            if k==main:
                check(curve.distance(axis)<.02,'Missing mapped crossing')
                at=axis.project(g.get_point(g.shortest_line(axis,curve),0))
                check(min(at,axis.length-at)>4.,'Too close to portal')
                if vehicles:check(not (e['way']==k).any(),'Upper parking drive became a traffic lane')
            else:
                common=set(map(tuple,pts))&joined
                common=[p for p in common if axis.distance(g.Point(p))<half+26.]
                check(common,f'Unverified approach connection {k}')
                tie=list(min(common))
            joined.update(map(tuple,pts))
            paths.append(dict(tile=tile,index=i,way=k,width=w,flags=f,kind=kind,name=name,
                              vertices=len(pts),start=pts[0],end=pts[-1],geometry=pts,connected_at=tie))
        records.append(dict(way=way,strip=strip,at_m=round(float(at),3),half_m=half,
                            references=aerial(photos,images),paths=paths))

    # The long GIS solid spans the centre of both directions of Opaesan.
    # Keep its bounds and height, and fit the base above the slab.
    tube,gis,tile,i=HALL
    raw=next(row for row in (atlas/'blocks.jsonl').open('rb') if
             row.startswith(f'["{tile}",{i},"{gis}",'.encode()))
    _,_,_,h,kind,_,_,_,_,ring,holes=json.loads(raw)
    shape=g.Polygon(ring)
    index,pts,half=lower[tube]
    axis=g.LineString(pts)
    total=shape.intersection(axis).length
    check(index==424 and not holes and len(ring)==7 and not kind and h==3.2 and 44.<total<45.,
          'Changed Opaesan roof footprint')
    contact=shape.intersection(axis.buffer(half+.67,cap_style='flat'))
    xy=g.get_coordinates(g.segmentize(contact,.25))
    along=g.line_locate_point(axis,g.points(xy))
    coords=n[np.unique(e[e['way']==tube]['a'])]
    s=g.line_locate_point(axis,g.points(coords['p']))
    ids=s.argsort()
    top=np.interp(along,s[ids],coords['z'][ids])+.137+4.67+.75
    check(len(top)>100 and np.ptp(top)<.9,'Unsupported rooftop elevation change')
    base=math.ceil((float(top.max())+.225)*100)/100
    hall=dict(way=tube,strip=index,block=i,gis=gis,tile=tile,bounds=list(shape.bounds),vertices=len(ring),
              soffit_m=4.67,max_slab_m=round(float(top.max()),4),base_m=base,covered_m=round(total,3),
              samples=len(top),references=aerial(photos,[(447142,202906),(447142,202907)]))
    way,road,tile,i=LANDING
    arm=next(r for r in candidates if r[:3]==(tile,i,road))
    start=arm[-1][0]
    end=lower[way][1][-1]
    check(math.dist(start,end)<.025 and arm[4]==4 and arm[3]==20.2,'Moved Seohaean landing')
    landing=dict(way=way,strip=lower[way][0],tile=tile,index=i,upper=road,start=start,width=arm[3])
    way,strip=BANK
    nodes=n[np.unique(e[e['way']==way]['a'])]
    anchor=[-10500,870]
    check(len(nodes)>=12,'Missing Hwagok section')
    bank=dict(way=way,strip=strip,grid=anchor,datum_m=round(float(land(np.array([anchor],float))[0]),3),
              references=aerial(photos,[(446894,203032)]))
    return dict(sites=records,parking=parking(PACK),structure=hall,landing=landing,bank=bank,
                files={f:sha(PACK/f) for f in FILES},roads=sha(atlas/'roads.jsonl'),
                blocks=sha(atlas/'blocks.jsonl'),graph=sha(cache/'graph.bin'),
                source='OpenStreetMap, project GIS blocks, VWorld aerial WMTS. Tile hashes record visual checks only.',
                method='Project the mapped upper features onto the lower tunnel axis. Join connected path arms and keep the original XY. The service drive is outside the traffic network.',
                limits='Modeled roof and approach elevations, bank profile and parking conditions. No surveyed clearance or real-time vehicle locations. Not for real navigation.')


def header(doc):
    out=['// Generated by pilot_rooftops.py. Heights are game estimates in metres.',
         'namespace SeoulCrests {',
         'struct Surface { int x,y,road,flags,n,strip; uint64_t way,above; double width,ax,ay,bx,by; };',
         'inline constexpr Surface crossings[] = {']
    for r in doc['sites']:
        for p in r['paths']:
            out.append(' {%d,%d,%d,%d,%d,%d,%dULL,%dULL,%.3f,%.3f,%.3f,%.3f,%.3f},'%(
                *map(int,p['tile'].split('_')),p['index'],p['flags'],p['vertices'],r['strip'],
                r['way'],p['way'],p['width'],*p['start'],*p['end']))
    out+=['};','inline const Surface* lookup(int x,int y,int road){',
          ' for(const auto& row:crossings)if(row.x==x&&row.y==y&&row.road==road)return &row;',
          ' return nullptr;',
          '}']
    lot=doc['parking']
    out.append('struct BayFit {int id; double x,y,east,south,sign;};')
    out.append('inline constexpr BayFit bays[]={')
    for bay in lot['bays']:
        out.append(' {%d,%.4f,%.4f,%.3f,%.3f,%.1f},'%(bay['index'],*bay['previous'],*bay['centre'],bay['axis'][1]))
    out.append('};')
    out.append('inline constexpr double lot[]={%.3f,%.3f,%.3f,%.3f};'%tuple(lot['bounds']))
    out.append('inline bool parking(double x,double y){return x>=lot[0]&&x<=lot[2]&&y>=lot[1]&&y<=lot[3];}')
    h=doc['structure']
    out.append('inline constexpr double roofBase=%.4f;'%h['base_m'])
    out.append('inline constexpr double roofBounds[]={%.3f,%.3f,%.3f,%.3f};'%tuple(h['bounds']))
    return '\n'.join(out+['}',''])


def verify(doc,lower):
    check([s['way']for s in doc['sites']]==list(SITES),'Missing crossings')
    seen=set()
    for site in doc['sites']:
        way=site['way']
        strip,main,joins,photos=SITES[way]
        index,points,half=lower[way]
        check(index==strip==site['strip'] and site['half_m']==half and
              [p['way'] for p in site['paths']]==[main,*joins] and
              site['at_m']>4 and [(a['x'],a['y']) for a in site['references']]==photos,
              f'Incorrect evidence at {way}')
        joined=set()
        for j,p in enumerate(site['paths']):
            key=(p['tile'],p['index'])
            check(key not in seen and p['vertices']==len(p['geometry']) and
                  p['start']==p['geometry'][0] and p['end']==p['geometry'][-1] and
                  (p['flags']==0 if way==414842971 else p['flags']==1),'Drifted tile binding')
            seen.add(key)
            if j:
                check(tuple(p['connected_at']) in joined and p['connected_at'] in p['geometry'],
                      'Disconnected path approach')
            joined.update(map(tuple,p['geometry']))
    h=doc['structure']
    check((h['way'],h['gis'],h['tile'],h['block'])==HALL and h['strip']==lower[HALL[0]][0] and
          h['base_m']>=h['max_slab_m']+.224 and h['base_m']<h['max_slab_m']+.236 and
          h['vertices']==7 and h['samples']>100 and 44.<h['covered_m']<45.,'Unsupported street roof')
    b=doc['bank']
    a=doc['landing']
    check((b['way'],b['strip'])==BANK and (a['way'],a['upper'],a['tile'],a['index'])==LANDING and
          math.dist(a['start'],lower[a['way']][1][-1])<.025,'Changed shoulder or landing')
    return doc


def proof(data=DATA,pack=PACK,source=HEADER):
    doc=verify(read(data/PAGE),lines(data))
    check(doc['files']=={f:sha(pack/f) for f in FILES},'Changed road overlay')
    check(doc['parking']==parking(pack),'Different Dongbu parking surface')
    shared=read(data/'SharedPassages.json')
    check(doc['graph']==shared['graph'] and doc['roads']==shared['roads'] and
          doc['blocks']==read(data/'Canopies.json')['blocks'],'Mixed source maps')
    check(header(doc)==source.read_text(encoding='utf-8'),'Different runtime bindings')
    return doc


def inspect(way=None):
    doc=proof()
    records=[*doc['sites'],doc['structure'],doc['landing'],doc['bank'],doc['parking']]
    return dict(source=doc['source'],limits=doc['limits'],method=doc['method'],
                sites=[{**s,'paths':[{k:v for k,v in p.items() if k!='geometry'}for p in s.get('paths',[])]}
                       for s in records if way is None or s['way']==way or any(p['way']==way for p in s.get('paths',[]))])


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build',metavar=('CACHE','ATLAS','PHOTOS'),type=Path,nargs=3)
    args=parser.parse_args()
    if args.build:
        doc=verify(fit(*args.build),lines(DATA))
        (DATA/PAGE).write_text(json.dumps(doc,ensure_ascii=False,indent=1)+'\n',encoding='utf-8')
        HEADER.write_text(header(doc),encoding='utf-8')
    doc=proof()
    print(len(doc['sites']),'crossings,',sum(len(s['paths'])for s in doc['sites']),'upper ways,',
          doc['structure']['covered_m'],'m supported roof')


"""Reconcile projected district pins with current Seoul IDs and independent ground markings.

This is an offline geometry pass. Keep survey coordinates in metres in the game's
east/south projection. A published B3 feature is an enclosing rectangle only.
Never translate all pins based on a median offset. See Crossing ground.md.
"""
import argparse
import csv
import hashlib
import json
import math
import struct
from collections import Counter
from pathlib import Path

import numpy as np
import shapely as g

from field_base import db, ref, book, project, sha, metres
from footway_source import read_index
from footway_roads import right
from footway_space import WalkSpace
from footway_gaps import painted_segments
from footway_crossings import available
from footway_register import identify

SOURCE_COMMIT='9eba4c7b370fa43f542f35eeb05b436834c109d1'
LEGACY=ref/'Footways'/'CrossingAssignments.csv'
def rows(p):
    with p.open(encoding='utf-8-sig',newline='') as stream:
        return list(csv.DictReader(stream))

def dump(path,records):
    with path.open('w',encoding='utf-8-sig',newline='') as dest:
        writer=csv.DictWriter(dest,fieldnames=records[0].keys())
        writer.writeheader()
        writer.writerows(records)

def b3_rectangles(root,manifest):
    """Read only NGII B3. Reject truncated, mixed or stale tile snapshots."""
    info=json.loads(manifest.read_bytes())
    if info['revision']!=SOURCE_COMMIT:
        raise ValueError('Review NGII source edition')
    data=[]
    keys=[]
    o=info['origin']
    scale=np.abs(metres)/[o['kx'],o['kz']]
    origin=np.array([o['lon']-126.977,o['lat']-37.574])*metres
    for key,signature in sorted(info['used_tile_hashes'].items()):
        raw=(root/(key+'.bin')).read_bytes()
        digest=hashlib.sha256(raw).hexdigest()
        if raw[:4]!=b'HDR1' or digest!=signature:
            raise ValueError('NGII input mismatch '+key)
        counts=np.frombuffer(raw,offset=4,count=6,dtype='<u4')
        if len(raw)!=28+2*int(counts@[4,3,5,5,6,6]):
            raise ValueError('NGII byte count '+key)
        count=int(counts[3])
        if not count:continue
        offset=28+2*int(counts[:3]@[4,3,5])
        raw_rects=np.frombuffer(raw,offset=offset,count=count*5,dtype='<i2').reshape(count,5).astype(float)
        tile=np.array([int(v) for v in key.split('_')])*2000.
        centre=origin+(tile+.1*raw_rects[:,:2])*scale
        theta=raw_rects[:,2]/1e4
        minor=np.column_stack((np.cos(theta),np.sin(theta)))
        across=right(minor)*raw_rects[:,3:4]*.1*scale
        along=minor*raw_rects[:,4:5]*.1*scale
        data.append(np.stack((centre-across-along,centre+across-along,
                              centre+across+along,centre-across+along),1))
        keys.extend(key+':'+str(n) for n in range(count))
    box=np.concatenate(data,axis=0)
    return box,keys

def sources(cache,cityfile,hd,manifest):
    info=json.loads(manifest.read_bytes())
    if sha(cityfile)!=info['input_sha256'][cityfile.name] or sha(LEGACY)!=info['input_sha256'][LEGACY.name]:
        raise ValueError('Register or game assignment has changed')
    anchors=[r for r in book(cityfile) if r[2] and r[7] and r[8]]
    xy=project([r[7:9] for r in anchors])
    ids=Counter(r[2] for r in anchors)
    tiles=info['used_tile_hashes']
    rec={r[2]:(j,r) for j,r in enumerate(anchors) if ids[r[2]]==1}
    rings,keys=b3_rectangles(hd,manifest)
    mid=rings.mean(1)
    links=g.STRtree(g.points(mid))
    i,j=links.query(g.points(xy),predicate='dwithin',distance=3.)
    # One city point to one rectangle, even at busy intersections.
    take=(np.bincount(i)[i]==1)&(np.bincount(j)[j]==1)
    single={int(k):int(q) for k,q in zip(i[take],j[take])}
    a=json.loads((cache/'district_points.json').read_bytes())
    district_keys={r[0]:r for r in a}
    pins=json.loads((cache/'pins.json').read_bytes())
    pin_index=identify(cache,pins)
    z=np.load(cache/'A004_A.npz')
    names=z['ids'].tolist()
    unique=Counter(names)
    starts=np.append(z['starts'],len(z['xy']))
    coords=z['xy']
    polygons={key:g.Polygon(coords[starts[k]:starts[k+1]]) for k,key in enumerate(names) if unique[key]==1}
    o=info['origin']
    def covered(p):
        q=p/metres+[126.977-o['lon'],37.574-o['lat']]
        x,y=q*[o['kx'],-o['kz']]
        return all(f'{math.floor((x+a)/2000)}_{math.floor((y+b)/2000)}' in tiles
                   for a in (-70,70) for b in (-70,70))
    assignments=rows(LEGACY)
    only=Counter(r['register']for r in assignments)
    projected=[]
    for line in assignments:
        key=line['register']
        if line['source']!='district pin' or only[key]!=1 or key not in rec:continue
        k,city=rec[key]
        reg=district_keys[key]
        match=pin_index[line['tile'],int(line['pin'])]
        if (match[0]!=key or match[2]!='both' or city[1]!=reg[1] or
            city[5] not in ('유','무') or (city[5]=='유')!=(reg[3]=='Y') or
            np.linalg.norm(xy[k]-match[1])>.02):continue
        p=np.array([float(line['east']),float(line['south'])])
        gap=np.linalg.norm(p-xy[k])
        if not 1.5<=gap<=15:continue
        old=polygons.get(key)
        if old is not None and (not old.is_valid or old.area<6 or
                    old.centroid.distance(g.Point(xy[k]))>3):old=None
        b3=single.get(k) if covered(xy[k]) else None
        score=None
        if b3 is not None:
            outline=g.Polygon(rings[b3])
            if old is not None:
                score=old.intersection(outline).area/old.union(outline).area
            shape=rings[b3]
            evidence=keys[b3]
        elif old is not None:
            # Avoid substituting older records where a newer lane survey suggests
            # a different or divided crossing. Unsupported sites keep their pin.
            if len(links.query(g.Point(xy[k]),predicate='dwithin',distance=8)):continue
            envelope=old.minimum_rotated_rectangle
            if old.area<.82*envelope.area:continue
            shape=np.array(envelope.exterior.coords)[:4]
            evidence=''
        else:continue
        projected.append(dict(id=int(line['id']),register=key,district=reg[1],
                     signal=int(reg[3]=='Y'),street=city[6]or'',tile=line['tile'],pin=int(line['pin']),
                     city=xy[k].round(5).tolist(),b3=evidence,outline_agreement=round(score,4)if score is not None else None,
                     shape=shape.round(5).tolist()))
    return sorted(projected,key=lambda z:z['id'])

def unit(v):
    return v/np.linalg.norm(v)

def size(v):
    return float(np.linalg.norm(v))

def nearest(p,a,b):
    d=b-a
    return a+d*max(0.,min(1.,float(d@(p-a)/(d@d))))

def footprint(p,u,half,width):
    v=right(u)*half
    w=u*width*.5
    return g.Polygon([p-v-w,p+v-w,p+v+w,p-v+w])

class RoadChecks:
    def __init__(self,cache):
        self.space=WalkSpace(cache)
        self.roads=self.space.roads
        self.arcs=self.roads.segment_tree()
        self.walks=g.STRtree(read_index(cache/'direct.npz')[0])
        pins=json.loads((cache/'pins.json').read_bytes())
        xy=np.asarray([q[2:4]for q in pins])
        i,j,_=painted_segments(self.roads,self.arcs,pins,xy)
        self.projected={tuple(pins[k][:2]):int(s) for k,s in zip(i,j)}
        self.pinpoints={tuple(x[:2]):x[2:] for x in pins}
        self.actors=np.fromfile(db/'crossings.bin','<f4',offset=8).reshape(-1,9).astype(float)
        banks=np.load(cache/'banks.npz')
        if not np.array_equal(self.actors,banks['old']):raise ValueError('Stale crossing cache')
        self.mission=banks['mission']
        self.banks=np.fromfile(db/'Footways/Banks.bin',dtype='i4,f4,f4',offset=12,count=len(self.actors))
        self.holds={r['register']for r in json.loads((ref/'Pilot/CrosswalkHolds.json').read_bytes())['holds']}
        self.linked=set(np.fromfile(db/'PilotWalkLinks.bin','<i4',offset=8).reshape(-1,10)[:,0])
        self.assignments={int(r['id']):r for r in rows(LEGACY)}
        self.existing_ids=list(self.assignments.keys())
        old=[]
        for q in self.assignments.values():
            x,y,dx,dy,l,w=(float(q[k])for k in ('east','south','dx','dy','length','width'))
            old.append(footprint(np.array([x,y]),np.array([dy,-dx]),l/2,w))
        self.existing=g.STRtree(old)
        self.claimed=[]
        self.tags=Counter()
    def land(self,p,u,h,d,old_exits):
        """Check the exact swept pair on each bank including the U turn."""
        s=self.space
        v=right(u)
        for offset in (-.72,.72):
            span=g.LineString([p+offset*u-v*d,p+offset*u+v*d])
            for tree in (s.trunks,s.blocks,s.barriers,s.cars,s.negative,s.zones):
                if len(tree.query(span,predicate='dwithin',distance=.43)):return None
        exits=[]
        for side,original in zip((-1.,1.),old_exits):
            contact=p+side*v*d
            possible=[original,np.sign(original)*5.2,np.sign(original)*3.]
            for value in possible+[side*1.04]:
                if abs(value)>abs(original)+.001 or abs(value)<1.:continue
                path=g.LineString([contact+u*min(-.72,value),contact+u*max(.72,value)])
                if int(available(s,self.walks,np.asarray([path]),abs(value)>1.041)[0])==0 and not len(s.street.query(path,predicate='dwithin',distance=.69)):
                    exits.append(float(value))
                    break
            else:
                return None
        return exits
    def fit(self,row):
        site=row['id']
        key=row['tile'],row['pin']
        old=self.assignments[site]
        if (site>=len(self.actors) or old['register']!=row['register'] or old['source']!='district pin' or
            old['tile']!=row['tile'] or int(old['pin'])!=row['pin'] or self.banks[site]['f0']!=1):
            raise ValueError('Assignment changed')
        if row['register'] in self.holds or site in self.linked:return 'existing signal or stop line'
        if self.mission[site] and site!=3033:return 'existing delivery route'
        x,y,sx,sy,h,depth,_,_,signal=self.actors[site]
        if (signal>1.5)!=bool(row['signal']):raise ValueError('Signal state changed')
        if site==3033 and row['register']!='06-0000021954':raise ValueError('Eunpyeong mission input')
        source=np.asarray([x,y])
        original=np.asarray([sx,sy])
        target=np.asarray(row['city'])
        rect=np.asarray(row['shape'])
        outline=g.Polygon(rect)
        mid=rect.mean(axis=0)
        if size(mid-target)>3.01:return 'survey displacement'
        if row['b3'] and row['outline_agreement'] is not None and row['outline_agreement']<.12:
            return 'surveys disagree'
        r=self.roads
        previous=self.projected[key]
        base=r.ids[previous]
        if r.blocked[base] or int(r.flags[base])&(1|2|32|64|128):return 'road access or level'
        if abs(r.half[base]-h)>.12:return 'street profile changed'
        # Choose an actual point on the same road. Project only along its path.
        # Do not jump an intersection to a nearby road, longer span or parallel lane.
        ids=self.arcs.query(g.Point(target),predicate='dwithin',distance=4.)
        local=[n for n in ids if r.ids[n]==base and abs(r.axis[n]@original)>.96]
        if not local:return 'different road arm or level'
        # Minimize squared error to both surveyed centres on this arm.
        # Use the later city record directly if an older outline is the only check.
        anchor=(target+mid)*.5 if row['b3'] else target
        # On the oblique divided school crossing the street-centre pin
        # falls on the divider side of the walk. Project the B3 centre
        # itself and require full coverage by that same rectangle.
        if site==5817 and row['register']=='06-0000003423' and row['b3']=='6_4:132':
            anchor=mid
        j=min(local,key=lambda n:(size(nearest(anchor,r.a[n],r.b[n])-anchor),int(n)))
        p=nearest(anchor,r.a[j],r.b[j])
        axis=unit(r.b[j]-r.a[j])
        if axis@original<0:axis=-axis
        across=right(axis)
        distance=size(p-target)
        length=2*h
        if distance>min(2.6,.18*length+.6) or size(p-mid)>min(3.1,.20*length+.8):
            return 'centre outside street tolerance'
        before=size(source-target)
        if before-distance<1.1 or size(source-p)<1.4:return 'unchanged or marginal'
        sides=[rect[1]-rect[0],rect[2]-rect[1]]
        run,wide=sorted(sides,key=lambda s:abs(unit(s)@across),reverse=True)
        if abs(unit(run)@across)<math.cos(math.radians(18)):return 'crossing axis'
        width=size(wide)
        # At Munjeong elementary school, B3 6_4:132 crosses a split
        # approach. The rectangle includes the opposite side of the
        # divider. Keep only the 9.6 m game carriageway. A004_A, A058
        # line 192527 and the two city registers corroborate this arm.
        # Check the measured span and walkable landings independently.
        songi=(site==5817 and row['register']=='06-0000003423' and row['b3']=='6_4:132' and
               int(r.way[base])==218899412 and row['signal']==1 and row['outline_agreement']>=.5 and
               abs(length-9.6)<.005 and abs(width-3.802)<.01 and
               15.7<=size(run)<=15.95 and distance<2.25)
        if not (.70<=size(run)/length<=(1.67 if songi else 1.42) and 2.40<=width<=8.25):return 'extent mismatch'
        # Require a single contiguous crossing spanning both road edges.
        line=g.LineString([p-h*across,p+h*across])
        portion=line.intersection(outline).length/length
        if portion<(.999 if songi else .73):return 'partial span'
        if abs((p-mid)@unit(wide))>width*.5-.85:return 'paint offset'
        # Keep the curb-to-curb span tied to the game surface. Never stretch
        # a real signal-to-signal point to the far side of a median or a ramp.
        area=footprint(p,axis,h,width)
        if area.intersection(outline).area<(.73 if songi else .57)*area.area:return 'paint footprint mismatch'
        for k in self.existing.query(area,predicate='intersects'):
            if self.existing_ids[k]!=site and area.intersection(self.existing.geometries[k]).area>.1:
                return 'conflicting existing crossing'
        if any(area.intersection(q).area>.1 for q in self.claimed if area.intersects(q)):
            return 'intersecting corrections'
        exits=self.land(p,axis,h,depth,[self.banks[site]['f1'],self.banks[site]['f2']])
        if exits is None:return 'walk or curb clearance'
        self.claimed.append(area)
        tx,ty=map(int,key[0].split('_'))
        p0=self.pinpoints[key]
        # The lane shader interprets UV2 in metres from the beginning of its
        # own road fragment. Intersect only that street, leaving other levels intact.
        if str(r.tile[base])!=key[0]:raise ValueError('Different paint tile')
        station=float(r.lines[base].project(g.Point(p)))
        if r.lines[base].interpolate(station).distance(g.Point(p))>.01:raise ValueError('Invalid lane station')

        if int(p0[-1])!=1+row['signal']:raise ValueError('Feature type changed')
        return dict(id=site,tx=tx,ty=ty,pin=key[1],signal=int(row['signal']),
                    road=int(r.order[base]),station=station,fragment=float(r.lines[base].length),pinX=p0[0],pinY=p0[1],oldX=x,oldY=y,oldUx=sx,oldUy=sy,
                    x=float(p[0]),y=float(p[1]),ux=float(axis[0]),uy=float(axis[1]),
                    half=h,depth=depth,width=width,first=exits[0],second=exits[1],
                    street=str(r.name[base]),way=int(r.way[base]),registry=row['register'],before=before,after=distance,area_fraction=area.intersection(outline).area/area.area)

FIELDS='id tx ty pin signal road station fragment pinX pinY oldX oldY oldUx oldUy x y ux uy half depth width first second'.split()

def header(records):
    data=['// Generated by Tools/pilot_crossing_ground.py. Coordinates in metres, east and south.',
          '// Source IDs, scope and rejected matches are recorded in Reference/Pilot/CrossingGround.json.',
          'namespace SeoulCrossings {',
          'struct Fit {',
          ' int id,tx,ty,pin,signal,road;',
          ' double station,fragment,pinX,pinY,oldX,oldY,oldUx,oldUy,x,y,ux,uy,half,depth,width,first,second;',
          ' unsigned long long way;',
          '};','inline constexpr Fit rows[]={']
    prior=-1
    pins=set()
    for r in records:
        pin=(r['tx'],r['ty'],r['pin'])
        if r['id']<=prior or pin in pins or any(not math.isfinite(r[k])for k in FIELDS):
            raise ValueError('Duplicate or unordered crossing')
        pins.add(pin);prior=r['id']
        data.append(' {'+','.join(str(r[k]) if i<6 else format(float(r[k]),'.9f')
                                 for i,k in enumerate(FIELDS))+','+str(int(r['way']))+'ULL},')
    data+=['};','inline constexpr int count=sizeof(rows)/sizeof(rows[0]);','}']
    return '\n'.join(data)+'\n'

def generate(cache,official,hd,manifest,output,exclusions):
    rows0=sources(cache,official/'OA-23081-1.xlsx',hd,manifest)
    checker=RoadChecks(cache)
    fixes=[]
    decisions=[]
    heldfile=exclusions
    exclusions={int(k):s for k,s in json.loads(exclusions.read_bytes()).items()}
    if not set(exclusions)<=set(r['id']for r in rows0):raise ValueError('Stale playtest exclusion')
    for row in rows0:
        result=exclusions.get(row['id']) or checker.fit(row)
        if isinstance(result,str):
            row.update(status=result)
        else:
            fixes.append(result)
            row.update(status='applied',fit=result)
        decisions.append(row)
    if not any(q['id']==3033 for q in fixes):raise ValueError('Review mission 11')
    inputs=[LEGACY,cache/'A004_A.npz',cache/'district_points.json',cache/'banks.npz',cache/'roads.npz',db/'shift.bin',
            manifest,official/'OA-23081-1.xlsx',db/'crossings.bin',db/'Footways/Banks.bin',
            db/'PilotWalkLinks.bin',db/'PilotWalkSites.bin',ref/'Pilot/CrosswalkHolds.json',heldfile]
    report=dict(sources=['Seoul Metropolitan Government OA-22906 (2026-03-20)',
                         'Seoul Metropolitan Government OA-23081 (2026-08-24)',
                         'Seoul Metropolitan Government OA-15554 (2021-08-09)',
                         'NGII via VWorld, KOGL Type 1. B3 rectangles via yj-yu/koreaworld-rpg '+SOURCE_COMMIT,
                         'Seoul Delivery game geometry including OpenStreetMap contributors'],
                digests={q.name:sha(q)for q in inputs},count=len(fixes),
                summary=dict(Counter(q['status']for q in decisions)),cases=decisions)
    output.mkdir(exist_ok=True,parents=True)
    (output/'CrossingGround.json').write_text(json.dumps(report,ensure_ascii=False,separators=(',',':'),allow_nan=False)+'\n')
    (output/'MetroCrosswalkFitData.inl').write_text(header(fixes))
    print('Fitted',len(fixes),'from',len(decisions),'candidates across',len(set(q['district'] for q in decisions if 'fit' in q)),'districts')

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','official','hd','manifest','output'):
        cli.add_argument('--'+name,type=Path,required=True)
    cli.add_argument('--exclusions',type=Path,default=ref/'Pilot'/'CrossingHolds.json')
    generate(**vars(cli.parse_args()))



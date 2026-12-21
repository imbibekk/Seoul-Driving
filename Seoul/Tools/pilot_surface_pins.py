"""Second pass for paint-only points formerly projected onto the nearest street.

Disallow any actor, route, hold, ambiguous assignment, private street or inconsistent
level. Preserve the registered street arm and use its actual surface profile.
"""
from pathlib import Path
import csv, json, math, re, argparse
from collections import Counter,defaultdict
import numpy as np
import shapely as g
from field_base import ref,metres,origin,book,project,sha
from footway_register import identify
from footway_roads import right,size,unit
from footway_space import WalkSpace
from footway_gaps import painted_segments
from pilot_crossing_ground import b3_rectangles,footprint,rows,dump,LEGACY

def collect(log):
    data=log.read_text()
    if 'PUBLIC_FIT_OK' not in data or 'LogExit: Exiting.' not in data or 'LogTemp: Error:' in data:
        raise ValueError('Incomplete surface inventory')
    pat=r'PAINT_SEAT tile=(-?\d+),(-?\d+) pin=(\d+) at=([\d.-]+),([\d.-]+) hit=(\d+) vertices=(\d+) fallback=(\d+) grade=(\d+)'
    seen={}
    for a,b,k,x,y,hit,n,snap,h in re.findall(pat,data):
        tile=a+'_'+b
        token=(tile,int(k))
        if token in seen:raise ValueError(token)
        seen[token]=dict(tile=tile,pin=int(k),x=float(x),y=float(y),hit=int(hit),n=int(n),snapped=int(snap),grade=int(h))
    expected=re.search(r'PAINT_SEATING marks=(\d+) snapped=(\d+) vertices=(\d+) projected=(\d+)',data)
    values=tuple(sum(q[k] for q in seen.values())for k in ('snapped','n','hit'))
    if not expected or tuple(map(int,expected.groups()))!=(len(seen),*values):
        raise ValueError('Run -StreetLevelReview with -ZebraInventory')
    return [seen[k]for k in sorted(seen)]

def make_sources(cache,official,hd,manifest):
    city=official/'OA-23081-1.xlsx'
    db=json.loads(manifest.read_bytes())
    for f in (city,LEGACY):
        if sha(f)!=db['input_sha256'][f.name]:raise ValueError('Recheck crossing evidence')
    anchors=[r for r in book(city) if r[2] and r[7] and r[8]]
    city_xy=project([r[7:9] for r in anchors])
    counts=Counter(r[2] for r in anchors)
    city_ids={r[2]:(j,r) for j,r in enumerate(anchors) if counts[r[2]]==1}
    rings,keys=b3_rectangles(hd,manifest)
    cent=rings.mean(1)
    links=g.STRtree(g.points(cent))
    i,j=links.query(g.points(city_xy),predicate='dwithin',distance=3.)
    ok=(np.bincount(i)[i]==1)&(np.bincount(j)[j]==1)
    unique={int(x):int(y) for x,y in zip(i[ok],j[ok])}
    pins=json.loads((cache/'pins.json').read_bytes())
    match=identify(cache,pins)
    facts={uid:(gu,signal)for uid,gu,xy,signal,tie,cp in json.loads((cache/'district_points.json').read_bytes())}
    legacy=rows(LEGACY)
    actors={ (r['tile'],int(r['pin']))for r in legacy}
    busy={r['register']for r in legacy}
    busy.update(r['register'] for r in json.loads((ref/'Pilot/CrosswalkHolds.json').read_bytes())['holds'])
    return locals()

def shape_data(cache):
    space=WalkSpace(cache)
    z=np.load(cache/'A004_A.npz')
    names=z['ids'].tolist()
    counts=Counter(names)
    starts=np.append(z['starts'],len(z['xy']))
    xy=z['xy']
    shapes={k:g.Polygon(xy[starts[j]:starts[j+1]]) for j,k in enumerate(names) if counts[k]==1}
    return space,shapes

def propose(cache,official,hd,manifest,inventory,out,changes):
    src=make_sources(cache,official,hd,manifest)
    space,shapes=shape_data(cache)
    r=space.roads
    pins=src['pins']
    seg=r.segment_tree()
    i,j,d=painted_segments(r,seg,pins,np.array([p[2:4]for p in pins]))
    closest={(pins[q][0],int(pins[q][1])):(int(e),np.array(pins[q][2:4]),int(pins[q][4]))for q,e in zip(i,j)}
    supplied={(row['tile'],int(row['pin'])):row for row in rows(inventory)}
    oldpoints=np.array([[float(row['x']),float(row['y'])]for row in supplied.values()])
    occupied=g.STRtree(g.points(oldpoints))
    selected=[]
    outcomes=Counter()
    valid={}
    for k,rec in enumerate(supplied):
        if rec not in src['match']:raise ValueError(rec)
        valid[rec]=k
    reasons={}
    def attempt(key,row):
        uid,target,tie=src['match'][key]
        gu,signal=src['facts'][uid]
        if key in src['actors'] or uid in src['busy']:return 'active crossing or traffic hold'
        if tie!='both' or uid not in src['city_ids']:return 'district pin alone'
        index,entry=src['city_ids'][uid]
        target=np.asarray(target)
        if gu!=entry[1] or entry[5] not in ('유','무') or (entry[5]=='유')!=(signal=='Y') or size(target-src['city_xy'][index])>.02:
            return 'signal or identity mismatch'
        point=oldpoints[valid[key]]
        before=float(size(point-target))
        if before<1.85 or before>12.5:return 'offset outside scope'
        if key not in closest:return 'no matching ground segment'
        prev,raw,kind=closest[key]
        prev_line=seg.geometries[prev]
        mid0=np.array(prev_line.interpolate(prev_line.project(g.Point(raw))).coords[0])
        if size(mid0-point)>.025:return 'source differs from runtime'
        n=int(r.ids[prev])
        road_key=(key[0],int(r.order[n]))
        if road_key in changes or r.blocked[n] or int(r.flags[n])&(1|2|32|64|128):return 'access, level or changing street width'
        if int(row['grade']) or int(row['hit'])<.75*int(row['n']):return 'incomplete support in first build'
        b3=src['unique'].get(index)
        a4=shapes.get(uid)
        if a4 is not None and (not a4.is_valid or a4.area<5. or g.Point(target).distance(a4.centroid)>3.):
            a4=None
        if b3 is not None:
            rect=src['rings'][b3]
            shape=g.Polygon(rect)
            if a4 is not None and a4.intersection(shape).area/a4.union(shape).area<.33:return 'independent shapes disagree'
            evidence=src['keys'][b3]
        elif a4 is not None:
            if len(src['links'].query(g.Point(target),predicate='dwithin',distance=8)):return 'ambiguous NGII pairing'
            box=a4.minimum_rotated_rectangle
            if a4.area<.88*box.area:return 'non-rectangular polygon'
            rect=np.array(box.exterior.coords)[:4]
            shape=a4
            evidence=''
        else:return 'no supporting survey'
        centre=rect.mean(0)
        if size(centre-target)>2.7:return 'stale centre'
        anchor=(target+centre)*.5 if b3 is not None else target
        road=r.lines[n]
        step=road.project(g.Point(anchor))
        at=lambda v:np.array(road.interpolate(v).coords[0])
        p=at(step)
        h=.5*float(r.width[n])
        span=2*h
        if not (2.25<=h<=13.4) or step<2.2 or road.length-step<2.2:return 'tile seam or street end'
        guide=unit(at(step+1.33)-at(step-1.33))
        if abs(guide@r.axis[prev])<.973:return 'different arm'
        axis=right(guide)
        run=edge=None
        run,edge=sorted([rect[1]-rect[0],rect[2]-rect[1]],key=lambda t:abs(unit(t)@axis),reverse=True)
        width=float(size(edge))
        after=float(size(p-target))
        if after>min(2.5,.17*span+.52) or size(p-centre)>min(2.9,.18*span+.69):return 'street midpoint disagreement'
        if before-after<1.12 or size(p-point)<1.35:return 'small change'
        if abs(unit(run)@axis)<.96:return 'skew or median'
        if not (.77<=size(run)/span<=1.36 and 2.35<=width<=8.24):return 'outline length or width'
        reach=width*.5+.5
        if step<reach+.09 or road.length-step<reach+.09:return 'seam or end'
        if max(size(at(step+q)-p-q*guide) for q in (-reach,reach))>.23:return 'local bend'
        band=footprint(p,guide,h,width)
        path=g.LineString((p-axis*h,p+axis*h))
        location=band.intersection(shape).area/band.area
        if location<.65 or shape.intersection(path).length/span<.76:return 'partial coverage'
        # No moving a crossing into other paint, down a median, across
        # another street arm or onto an obstacle or divided island.
        other=[j for j in occupied.query(band,predicate='dwithin',distance=2.5)if j!=valid[key]]
        if other:return 'other paint close by'
        for tree,margin in ((space.pairs,.2),(space.zones,.14),(space.blocks,.08),(space.trunks,.12),
                            (space.barriers,.1),(space.cars,.14),(space.negative,.2)):
            if len(tree.query(band,predicate='dwithin',distance=margin)):return 'street obstacle'
        for j in r.index.query(band,predicate='dwithin',distance=9.):
            if j!=n and r.lines[j].distance(band)<r.half[j]-.15:return 'second road footprint'
        if not all(any(True for _ in space.street.query(g.Point(p+axis*x),predicate='intersects'))for x in np.linspace(-h+.21,h-.21,11)):
            return 'break in street surface'
        lon,lat=p/metres+origin
        selected.append(dict(tile=key[0],pin=key[1],register=uid,district=gu,controlled=kind-1,way=int(r.way[n]),street=str(r.name[n]),
            road=int(r.order[n]),fragment=float(road.length),station=step,prior_x=point[0],prior_y=point[1],raw_x=raw[0],raw_y=raw[1],
            x=p[0],y=p[1],ux=axis[0],uy=axis[1],span=span,width=width,prior_m=before,residual_m=after,b3=evidence,
            a4=int(a4 is not None),agreement=location,view=f'https://map.kakao.com/link/roadview/{lat:.7f},{lon:.7f}'))
        return 'candidate'

    for key,row in supplied.items():
        if not int(row['snapped']):continue
        reason=attempt(key,row)
        reasons[key]=reason
        outcomes[reason]+=1
    print('outcomes',outcomes)
    if not selected:return
    print('candidates',len(selected),'districts',len(set(q['district']for q in selected)),Counter((bool(q['b3']),q['a4'])for q in selected))
    dump(out/'Candidate paint.csv',selected)
    return selected,dict(outcomes)

# Roadview was used for inspection. Dimensions come from the game roads and surveys.
APPROACHES=[
 [
  "-8_3",
  76,
  "06-0000020937",
  361006597,
  "white",
  "2026-07",
  "https://map.kakao.com/link/roadview/37.5445718,126.8901414",
  "White bars on the exit before the yellow speed table. The road below has no crossing here."
 ],
 [
  "-7_-1",
  5,
  "06-0000019392",
  334290576,
  "white",
  "2026-07",
  "https://map.kakao.com/link/roadview/37.5752936,126.9008341",
  "White stripes at the end of the ramp, by the green screen and yellow bollard."
 ],
 [
  "-6_5",
  44,
  "06-0000022447",
  453143059,
  "white",
  "2026-07",
  "https://map.kakao.com/link/roadview/37.5213163,126.9173203",
  "One-lane slip beside the elevated path and red cycle surface."
 ],
 [
  "-5_6",
  38,
  "06-0000010884",
  467054124,
  "white",
  "2026-07",
  "https://map.kakao.com/link/roadview/37.5148132,126.9265721",
  "Short crossing on the left branch beside the striped island."
 ],
 [
  "-4_4",
  0,
  "06-0000024224",
  453494435,
  "white",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.5378169,126.9428699",
  "White bars at the foot of the single entry lane, guarded on both sides."
 ],
 [
  "-2_5",
  7,
  "06-0000011753",
  1207331318,
  "white",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.5221048,126.9618008",
  "Broad crossing over the exit, separate from the through lanes."
 ],
 [
  "1_-4",
  1,
  "06-0000027497",
  183521104,
  "white",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.6021294,126.9970194",
  "White crossing on the two-way hill road, before the yellow speed table."
 ],
 [
  "3_-4",
  119,
  "06-0000036317",
  1419371349,
  "white",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.6011904,127.0118272",
  "White crossing followed by a gap in the guardrail."
 ],
 [
  "3_-3",
  18,
  "06-0000049945",
  1539122300,
  "white",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.5978912,127.0215204",
  "White stripes before the yellow centre enclosure."
 ],
 [
  "8_-4",
  14,
  "06-0000034459",
  1455063486,
  "white",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.6014844,127.0710933",
  "White crossing at the end of the posts by the bridge rail."
 ],
 [
  "8_-4",
  31,
  "06-0000040218",
  379747415,
  "yellow",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.6073379,127.0703237",
  "Yellow crossing over the approach. Black and yellow median at the descent."
 ],
 [
  "12_3",
  38,
  "06-0000040612",
  1501636269,
  "white",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.5425852,127.1202746",
  "White bars by the low guardrail ahead of the junction."
 ]
]
RECHECK=[
 [
  "06-0000041267",
  "2026-07",
  "https://map.kakao.com/link/roadview/37.5725160,126.8287803",
  "Wide white bars across the approach, between turning islands, before the red lane."
 ],
 [
  "06-0000001476",
  "2026-06",
  "https://map.kakao.com/link/roadview/37.5391820,126.9445992",
  "White crossing beyond the end of the short median rail, in front of the traffic island."
 ],
 [
  "06-0000005809",
  "2026-08",
  "https://map.kakao.com/link/roadview/37.4928762,126.8968626",
  "White crossing at the taper where the painted yellow divider ends."
 ]
]

def supported(cache,inventory,out,checks,stats,omit):
    import struct,zlib
    from field_base import db
    from footway_roads import Streets
    r=Streets(cache)
    pins=json.loads((cache/'pins.json').read_bytes())
    lookup=identify(cache,pins)
    markers={}
    atlas=json.loads((ref/'Atlas/Crosswalks.json').read_bytes())
    for t,pin,gu,uid,way,p,u,h,w,*_ in atlas['rows']:
        markers[t,int(pin)]=(*p,*u,h,w)
    for t,pin,gu,uid,way,old,new,p,u,w,*_ in atlas['positions']:
        markers.setdefault((t,pin),(*p,-u[1],u[0],2.*w,3.12))
    for f in sorted((db/'Footways'/'Surface').glob('*.bin')):
        raw=zlib.decompress(f.read_bytes()[4:])
        filetag,n=struct.unpack_from('<ii',raw,0)
        if filetag!=0x46535732 or n<0:raise ValueError('Unknown surface layer')
        for j in range(n):
            slot,*v=struct.unpack_from('<i6f',raw,12+28*j)
            markers[f.stem,slot]=tuple(v)
    local_rows=rows(inventory)
    sites={(q['tile'],int(q['pin'])):q for q in local_rows}
    headers=['// Generated by Tools/pilot_surface_pins.py. Source keys refer to the original district tiles.',
             '#pragma once','namespace SeoulSeats {',
             'struct Boundary {int x,y,pin,toX,toY;double east,south,ux,uy,length,width;};',
             'inline constexpr Boundary boundaries[]={']
    def line(*v):
        headers.append(' {'+','.join(format(float(x),'.13g')if isinstance(x,(float,np.floating))else str(int(x))for x in v)+'},')
    seams=[]
    for row in local_rows:
        if int(row['hit'])*2>=int(row['n']) or int(row['snapped']):continue
        t,k=row['tile'],int(row['pin'])
        p=np.array([float(row['x']),float(row['y'])])
        owner='%d_%d'%tuple(np.floor(p/1000.))
        n=int(r.index.nearest(g.Point(p)))
        target=str(r.tile[n])
        if target==t or (owner==t and int(row['hit'])) or (t,k) in omit:continue
        if owner!=target and int(row['hit']):continue
        sx,sy=map(int,t.split('_'));tx,ty=map(int,target.split('_'))
        if max(abs(sx-tx),abs(sy-ty))!=1 or (t,k) not in markers:raise ValueError((t,k))
        m=markers[t,k]
        if size(p-m[:2])>.009 or m[4]<=0:raise ValueError(('stale boundary',t,k))
        line(sx,sy,k,tx,ty,*m)
        uid=lookup[t,k][0]
        lon,lat=p/metres+origin
        seams.append(dict(tile=t,pin=k,register=uid,mesh_tile=target,way=int(r.way[n]),street=str(r.name[n]),x=float(p[0]),y=float(p[1]),
               before=int(row['hit']),corners=int(row['n']),map=f'https://map.kakao.com/link/roadview/{lat:.7f},{lon:.7f}'))
    headers+=['};','struct Approach {int x,y,pin,road;double east,south,span,cx,cy,ux,uy,length;int yellow;};',
              'inline constexpr Approach approaches[]={']
    observations=[]
    for j,(tile,pin,register,way,color,month,url,note)in enumerate(APPROACHES):
        q=sites[tile,pin]
        if lookup[tile,pin][0]!=register or int(q['hit']):raise ValueError((tile,pin,'profile changed'))
        m=markers[tile,pin]
        old=np.array(m[:2])
        if size(old-[float(q['x']),float(q['y'])])>.008:raise ValueError('old centre')
        i,=np.flatnonzero((r.tile==tile)&(r.way==way))
        n=int(r.order[i])
        l=r.lines[i]
        s=l.project(g.Point(old))
        actual=np.asarray(l.interpolate(s).coords[0])
        part=lambda v:np.asarray(l.interpolate(max(0.,min(l.length,v))).coords[0])
        vec=right(unit(part(s+1.25)-part(s-1.25)))
        if vec@np.array(m[2:4])<0:vec=-vec
        # Both narrow single-lane ramps have a surveyed width correction.
        # Preserve every other outline and all active crossing endpoints.
        if j in (2,3):
            if size(old-actual)>1.25:raise ValueError('ramp extent')
            model=3.38
        else:
            actual=old
            vec=m[2:4]
            model=m[4]
        line(*map(int,tile.split('_')),pin,n,*old,m[4],*actual,*vec,model,int(color=='yellow'))
        observations.append(dict(tile=tile,pin=pin,id=register,road=n,street=str(r.name[i]),way=way,month=month,url=url,note=note,
                before=m[4],length=model,colour=color,x=actual[0],y=actual[1],ux=vec[0],uy=vec[1],width=m[5],vertical='depressed' if j==10 else 'deck approach'))
    headers+=['};','struct Survey {int x,y,pin,road,signal;double rawX,rawY,x1,y1,ux,uy,length,width,station,fragment;};',
              'inline constexpr Survey surveys[]={']
    approved={v[0]:v[1:]for v in RECHECK}
    if set(approved)!={q['register']for q in checks}:raise ValueError('Review changed candidates')
    for q in checks:
        mo,url,note=approved[q['register']]
        q.update(month=mo,roadview=url,note=note)
        line(*map(int,q['tile'].split('_')),q['pin'],q['road'],q['controlled'],q['raw_x'],q['raw_y'],q['x'],q['y'],
             q['ux'],q['uy'],q['span'],q['width'],q['station'],q['fragment'])
    headers+=['};','}']
    header=out/'MetroCrossingSeatsData.inl'
    header.write_text('\n'.join(headers)+'\n')
    dump(out/'Boundary paint.csv',seams)
    dump(out/'Raised paint.csv',observations)
    dump(out/'Survey paint.csv',checks)
    report=dict(registry='Seoul OA-22906 and OA-23081',ngii='B3 crossing rectangles and Seoul A004_A outlines',
        before_sha256=sha(inventory),header_sha256=sha(header),runtime=len(local_rows),screening=stats,
        boundary=len(seams),before_missing=sum(int(q['hit'])==0 for q in local_rows),before_partial=sum(int(q['hit'])*2<int(q['n'])for q in local_rows),
        before_vertices=sum(int(q['n'])for q in local_rows),before_supported=sum(int(q['hit'])for q in local_rows),
        grade_approaches=len(observations),survey_fit=len(checks),held_boundaries=[list(pair)for pair in sorted(omit)])
    (out/'Surface screening.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    print('Boundaries',len(seams),'raised',len(observations),'survey',len(checks))


def main():
    arg=argparse.ArgumentParser()
    for tag in ('log','cache','official','manifest','hd','output'):
        arg.add_argument('--'+tag,type=Path,required=True)
    ns=arg.parse_args()
    inv=ns.output/'Surface pins.csv'
    dump(inv,collect(ns.log))
    changes={(r['tile'],int(r['mesh']))for r in rows(ns.output/'Service access.csv')}
    checks,stats=propose(ns.cache,ns.official,ns.hd,ns.manifest,inv,ns.output,changes)
    supported(ns.cache,inv,ns.output,checks,stats,{('5_5',92)})
if __name__=='__main__':main()

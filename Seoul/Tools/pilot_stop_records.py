"""Seat coaches in the measured outside lanes without changing the official stops."""
from bisect import bisect_right
import json
import math
from pathlib import Path
import struct
from pilot_records import load,sha
from pilot_curb_records import axes,local,smooth,cuts,platform
from pilot_bus_records import calls,originals,sources


def sample(s,p,seq):
    k=max(0,min(len(p)-2,bisect_right(p,s)-1))
    w=max(0.,min(1.,(s-p[k])/(p[k+1]-p[k])))
    return tuple(v+w*(y-v)for v,y in zip(seq[k],seq[k+1]))


def distances(path):
    r=[0.]
    for a,b in zip(path,path[1:]):
        step=math.dist(a,b)
        if not .03<step<4.:
            raise ValueError('Unexpected bus sample spacing')
        r.append(r[-1]+step)
    return r


def door(path,steps,s):
    x,y=sample(s,steps,path)
    a,b=sample(s-1.65,steps,path),sample(s+1.65,steps,path)
    u,v=((t-r)/math.dist(a,b) for r,t in zip(a,b))
    return x+4.56*u-2.39*v,y+4.56*v+2.39*u


def aligned(profile,stop,sign,source,first,last,signals):
    _,u,v,length=axes(profile)
    sections=cuts(profile)
    median=platform(profile) if profile['model']=='median_stop' else None
    positions=[length*i/(len(sections)-1)for i in range(len(sections))]
    path=list(struct.iter_unpack('<ff',source))
    old=distances(path)
    adjusted=[]
    changes=[]
    high=-math.inf
    # Hold the along-road coordinate. The new lane is 1/4 of a carriageway
    # from the outside edge. Ease into the surveyed strip over 16 metres.
    for x,y in path:
        s,d=local(profile,(x,y))
        if not median and (s<0 or s*sign<high+.1):
            raise ValueError('Coach crosses the reference line out of order')
        if median and -44.<s<173. and s<high+.1:
            raise ValueError('Wrong-way bus within the median')
        high=s if median else s*sign
        low,middle,top=sample(s,positions,sections)
        lane=middle+.75*((top if sign>0 else low)-middle)
        delta=(lane-d)*smooth((length+.5-s)/16.)
        if median:
            delta=(median['coach']-d)*smooth((s+44.)/65.)*smooth((173.-s)/65.)
        adjusted.append((x-v*delta,y+u*delta))
        changes.append(abs(delta))
    new=distances(adjusted)
    def arc(s):
        return sample(s,old,[(v,)for v in new])[0]
    turn=[]
    for a,b,c in zip(adjusted,adjusted[1:],adjusted[2:]):
        area=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
        turn.append(2*abs(area)/math.dist(a,b)/math.dist(b,c)/math.dist(a,c))
    offset=first if sign>0 else last
    official=profile['stops']['bus-100000390'] if median else stop
    original=math.dist(door(path,old,offset),stop)
    gap,move=min((math.dist(door(adjusted,new,arc(offset)+k/10),stop),k/10)
                 for k in range(-30,31))
    # All downstream controls must retain the exact physical signal point.
    for s,_,_ in signals:
        if s<0 or s>old[-1] or math.dist(sample(s,old,path),sample(arc(s),new,adjusted))>.001:
            raise ValueError('Signal displaced on a bus service')
    if median:
        # Only the transition and berth are changed. Other pre-existing
        # turns along the 500 m service are not part of the local fit.
        turn=[v for j,v in enumerate(turn) if max(changes[j:j+3])>0.]
    if max(turn)>1/15. or max(changes)>11.5 or gap>=min(3.6,original):
        raise ValueError(f'Door fit, displacement or radius out of bounds {original} {gap}')
    return dict(loading_adjustment_m=move,
                pin_distance_m=round(math.dist(door(adjusted,new,arc(offset)+move),official),2),
                old_door_distance_m=round(original,2),
                fitted_door_distance_m=round(gap,2),max_shift_m=round(max(changes),2),
                minimum_radius_m=round(1/max(turn),2))


def build(data):
    root=data.parents[1]/'Content/Metro'
    sections=load(data/'CurbProfiles.json')
    road,=[p for p in sections['profiles'] if p['way']==517213067]
    if road['lanes']!=4 or road['model']!='aerial_curve' or not (
            sections['binary']==sha(root/'PilotCurbs.bin') and sections['origins']==sha(data/'Origins.csv')):
        raise ValueError('Incorrect road for Sinjeong-ro 7-gil')
    island,=[p for p in sections['profiles'] if p['model']=='median_stop']
    pad=platform(island)
    surfaces=root/'PilotPlatforms.bin'
    meta=load(data/'Platforms.json')
    if meta['sha256']!=sha(surfaces):
        raise ValueError('Different platform model')
    blob=surfaces.read_bytes()
    found=[struct.pack('<i6f',*vals)for vals in struct.iter_unpack('<i6f',blob[8:]) if vals[0]==100000390]
    if found!=[struct.pack('<i6f',100000390,*pad['centre'],*pad['axis'],pad['half'],pad['radius'])]:
        raise ValueError('Bus doors and platform disagree')
    starts={114000288:1,114000283:-1}
    trips={}
    for route,seq,node,leg,flags,section,coords in calls(root):
        if node in (114000288,114000283,114000258,114000259,100000388,100000390,100000392):
            trips[route,seq]=(node,leg,flags)
    entries=[]
    packed=bytearray()
    for leg,label,source,first,last,signals in originals(root):
        route,line,seq,origin,dest=map(int,label[:5])
        median=100000390 in (origin,dest)
        if not median and origin not in starts and dest not in starts:
            continue
        if median:
            if ((origin,dest) not in ((100000388,100000390),(100000390,100000392))
                 or trips.get((route,seq),())[:2]!=(origin,leg)
                 or trips.get((route,seq+1),(0,))[0]!=dest):
                raise ValueError('Jongno bus order changed')
        elif (trips.get((route,seq))!=(origin,leg,0) or trips.get((route,seq+1),(0,))[0]!=dest
                or trips[route,seq+1][2] or (origin,dest) not in (
                    (114000288,114000259),(114000258,114000283))):
            raise ValueError('Unexpected bus route or stop order')
        key=100000390 if median else (origin if origin in starts else dest)
        sign=1 if origin==key else -1
        profile=island if median else road
        pole=profile['stops']['bus-'+str(key)]
        point=pad['boarding'] if median else pole
        edge=profile['edges'][0]
        fit=aligned(profile,point,sign,source,first,last,signals)
        entries.append(dict(leg=leg,route=route,line=line,sequence=seq,from_id=origin,to_id=dest,
                            boarding=key==origin,stop=key,stop_xy=pole,door_target=point,edge=edge,sign=sign,**fit))
        packed.extend(struct.pack('<8i4f',leg,route,seq,origin,dest,edge,sign,len(source)//8,*point,
                                  fit['loading_adjustment_m'],pad['coach'] if median else 0.))
    if len(entries)!=32 or sum(r['stop']==100000390 for r in entries)!=29 or set(r['leg']for r in entries)&set(
            r['leg']for r in load(data/'BusAlignment.json')['services']):
        raise ValueError('Incomplete or overlapping bus adaptations')
    raw=struct.pack('<II',0x32504253,len(entries))+packed
    doc=dict(sources=sources(data),platforms=meta['sha256'],curbs=sections['binary'],origins=sections['origins'],services=entries,
             basis='BIS route and ordered stop IDs, stop coordinates, measured road curve and nominal width. '
                   'Modelled paths and door positions. At ARS 01015 the door target is on the measured boarding strip. '
                   'Raw stop and BIS records are retained. Signal stations are unchanged.')
    return raw,doc


def verify(data,inputs):
    name='Content/Metro/PilotStops.bin'
    if name not in inputs and not (data/'StopProfiles.json').exists():
        return []
    raw,doc=build(data)
    f=data.parents[1]/name
    doc['sha256']=sha(f)
    if (raw!=f.read_bytes() or doc!=load(data/'StopProfiles.json') or
            inputs.get(name)!=doc['sha256']):
        raise ValueError('Measured stop alignments differ from the drive')
    return doc['services']


if __name__=='__main__':
    data=Path(__file__).resolve().parents[1]/'Reference/Pilot'
    raw,doc=build(data)
    name='Content/Metro/PilotStops.bin'
    file=data.parents[1]/name
    file.write_bytes(raw)
    doc['sha256']=sha(file)
    (data/'StopProfiles.json').write_text(json.dumps(doc,indent=1)+'\n')
    for row in verify(data,{name:doc['sha256']}):
        print(row['line'],row['sequence'],row['old_door_distance_m'],row['fitted_door_distance_m'])

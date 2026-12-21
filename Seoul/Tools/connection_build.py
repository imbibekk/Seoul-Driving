"""Compile reconciled centre lines, graded transitions and cartographic cutouts.

No existing lane IDs are reassigned. A graph edge ends on a road if and only
if their source nodes agree. Never union tracks at an XY intersection.
"""
import csv
import hashlib
import json
import math
import struct
import zlib
from collections import defaultdict
from pathlib import Path

import numpy as np
import shapely as g

from connection_source import REF, WEST, EAST, TUBES, NAMES, digest

DB=REF.parents[1]/'Content/Metro'
SOURCE=REF/'Source.json'
S=json.loads(SOURCE.read_bytes())
WAYS={int(k):v for k,v in S['ways'].items()}
FAC=S['tunnels']
OPEN,DECK,BORE,PLAZA,RAIL=range(5)
COVER={BORE,PLAZA,RAIL}
SIDE_LINKS={464155346,464155347,464155348,464155349,464156009,1168305918}
FRONTAGE={495905369,495905370,495905371,1084408271}
# Two minor roads end at a parking aisle or a local service drive. Neither
# terminal is a connection to an unrelated nearby road.
TERMINALS={4593020348,10865327615}
# Grounded coordinates come from the same origin as the city DEM. Stations
# between mapped vertices are interpolated, never added as intersections.
def raw(file):
    data=file.read_bytes()
    payload=zlib.decompress(data[4:])
    assert len(payload)==struct.unpack_from('<I',data)[0]
    return payload


def terrain_sampler():
    data=(DB/'world.bin').read_bytes()
    offset=4+20*struct.unpack_from('<i',data)[0]
    offset+=4+24*struct.unpack_from('<i',data,offset)[0]
    offset+=4+8*struct.unpack_from('<i',data,offset)[0]
    x,y,step,n,m=struct.unpack_from('<5i',data,offset)
    assert (step,n,m)==(50,841,721)
    grid=np.frombuffer(data,'<f4',n*m,offset+20).reshape(m,n)
    def sample(pt):
        v=(np.asarray(pt)-[x,y])/step
        i,j=v.astype(int).T
        u,w=v.T-[i,j]
        return (grid[j,i]*(1-u)+grid[j,i+1]*u)*(1-w)+(grid[j+1,i]*(1-u)+grid[j+1,i+1]*u)*w
    return sample


land=terrain_sampler()
data=raw(DB/'lanes.bin')
magic,N,M,C=struct.unpack_from('<4i',data)
assert (magic,N,M)==(0x52544531,341065,683589)
NODE=np.frombuffer(data,'3f,i,i',N,16)
EDGE=np.frombuffer(data,'i,f,f,i,i,u8',M,16+20*N)
FROM=np.repeat(np.arange(N),NODE['f1'])
XYZ=NODE['f0'].astype(float)


def length(q):
    return np.linalg.norm(q,axis=-1)


def unit(q):
    return q/np.maximum(1.e-10,length(q)[...,None])


def right(q):
    return np.stack([-q[...,1],q[...,0]],axis=-1)


def at(i,j):
    return np.array(WAYS[i]['nodes'][j][1:])


def interp(v,a,b):
    return a+(b-a)*v


def curve(t,a,b,da,db):
    return (1-t)**2*((1+2*t)*a+t*da)+t*t*((3-2*t)*b-(1-t)*db)


def smooth(line):
    # Bounded rounding of long chords at the original control points. Ends
    # remain exact. A single sparse chord uses the surveyed neighbour tangents.
    return np.r_[0.,np.cumsum(length(np.diff(line,axis=0)))]


def sample_xy(pts,pitch=3.2,ends=None):
    station=smooth(pts)
    s=np.linspace(0,station[-1],max(3,int(np.ceil(station[-1]/pitch))+1))
    v=unit(np.diff(pts,axis=0))
    tangents=np.vstack([v[0],unit(v[:-1]+v[1:]),v[-1]])
    if ends is not None:
        tangents[0],tangents[-1]=ends
    j=np.searchsorted(station,s,side='right').clip(1,len(station)-1)
    du=(station[j]-station[j-1])[:,None]
    t=((s-station[j-1])/du[:,0])[:,None]
    plain=interp(t,pts[j-1],pts[j])
    # Preserve measured positions in long, sparsely sampled tunnel bores.
    fit=curve(t,pts[j-1],pts[j],tangents[j-1]*du,tangents[j]*du)
    delta=fit-plain
    q=plain+delta/np.maximum(1.,length(delta)[:,None]/.65)
    return q


def anchor(way,vertex):
    """Resolve an existing graph vertex by matching both way ID and coordinate."""
    p=at(way,vertex)
    key=node(way,vertex)
    incident={w for w,t in WAYS.items() if any(v[0]==key for v in t['nodes'])}
    ids=np.flatnonzero(np.isin(EDGE['f5'],list(incident)))
    pool=np.unique(np.r_[FROM[ids],EDGE['f0'][ids]])
    good=pool[length(XYZ[pool,:2]-p)<.08]
    assert len(good)==1,(way,vertex,p,good)
    return int(good[0])


def node(way,j):
    return WAYS[way]['nodes'][j][0]


def line(way,i=0,j=-1):
    pts=np.array([xy[1:] for xy in WAYS[way]['nodes']])
    if j<0:
        j+=len(pts)
    assert j>i
    return pts[i:j+1]


def fit_local(q,stations=()):
    """Minimize the lateral shift and its changes on the local streets.
    Keep OSM junctions fixed. Resolve conflicts with the actual collision
    polygons of the city tile, which sometimes predate a way's survey.
    """
    from footway_roads import read_tile
    bounds=[]
    for key in ['-2_-1','-2_0','-1_-1']:
        buildings=read_tile(DB/(key+'.bin'))[0]
        bounds.extend(g.Polygon(b).buffer(0) for b in buildings if len(b)>2)
    tree=g.STRtree(bounds)
    normal=right(unit(np.gradient(q,axis=0)))
    candidates=np.arange(-25,26)*.1
    points=q[:,None,:]+normal[:,None,:]*candidates[None,:,None]
    samples=g.points(points.reshape((-1,2)))
    distances=g.distance(samples,np.array(bounds)[tree.nearest(samples)]).reshape(points.shape[:2])
    cost=np.square(candidates)+2.e5*np.maximum(0.,1.61-distances)**2
    for i in (0,len(q)-1,*stations):
        cost[i,candidates!=0]=np.inf
    penalty=(np.abs(candidates[:,None]-candidates[None,:])**2)*13.
    previous=[]
    for i in range(1,len(q)):
        total=cost[i-1,:,None]+penalty
        # Clear the whole chord at a sharp corner, not only its endpoints.
        if min(distances[i-1,25],distances[i,25])<2.9:
            rows,cols=np.where((distances[i-1,:,None]>=1.39)&(distances[i,None,:]>=1.39)&(penalty<48.))
            chords=g.linestrings(np.stack((points[i-1,rows],points[i,cols]),axis=1))
            gap=g.distance(chords,np.array(bounds)[tree.nearest(chords)])
            total[rows,cols]+=2.e5*np.maximum(0.,1.5-gap)**2
        previous.append(total.argmin(axis=0))
        cost[i]+=total.min(axis=0)
    best=[cost[-1].argmin()]
    for parent in previous[::-1]:
        best.append(parent[best[-1]])
    path=points[np.arange(len(q)),best[::-1]]
    return path


def local_line(way,pins=(),roots=None):
    pts=line(way)
    q=sample_xy(pts,pitch=1.9)
    junctions={}
    for vertex in pins:
        k=node(way,vertex)
        xy=pts[vertex]
        j=int(length(q-xy).argmin())
        # One junction on a building corner needs a small common offset.
        # Preserve the node ID and the fitted location on both ways.
        if k==4593029257:
            n=right(unit(pts[vertex+1]-pts[vertex-1]))
            xy=xy-n*.75
        q[j]=xy
        junctions[j]=k
    if roots:
        for j in [0,-1]:
            if node(way,j) in roots:
                q[j]=roots[node(way,j)][0]
    return fit_local(q,junctions.keys()),junctions


def connections():
    """A strip is split only at a junction or change in section.

    Gradients are modelled from the exposed road on both sides and the city
    terrain. The satellite DEM records the hilltops instead of the carriageway.
    Heights below are metres relative to the same local datum as the city.
    The two directions share a grade on a divided structure.
    """
    strips=[]
    def add(way,lanes,z0,z1,grade0,grade1,i=0,j=-1,kind=OPEN,*,facility='',ref='',q=None,width=None):
        raw_line=line(way,i,j)
        if q is None:
            q=sample_xy(raw_line)
        d=smooth(q)
        def z(value,pt):
            return float(land(pt)) if value is None else value
        z0,z1=z(z0,q[0]),z(z1,q[-1])
        floor=curve(d/d[-1],z0,z1,d[-1]*grade0,d[-1]*grade1)
        one=WAYS[way]['tags'].get('oneway')=='yes'
        assert (way in TUBES)==(kind in COVER)
        width=width or lanes*3.2
        v=15  # Low simulation speed only on the six narrow local streets.
        if ref:
            # National nodes and OSM forks are not at identical chainages.
            # At a split include the adjacent matching link, never a crossing.
            # Use the national speed, subject to a lower explicit map limit.
            speeds={v[1][2] for key in ref.split() for v in S['national'][key]}
            assert len(speeds)==1
            tagged=WAYS[way]['tags'].get('maxspeed')
            official_speed=speeds.pop()
            v=min(official_speed,int(tagged)) if tagged else official_speed
        strips.append(dict(way=way,start=i,end=j,ends=[node(way,i),node(way,j)],
            lanes=lanes,width=width,limit=v,one=one,kind=kind,facility=facility,ref=ref,
            q=q,d=d,z=floor))
    # The outer bores have two lanes each. In the centre, two independent
    # one-way records are opposing lanes of a single passage.
    old,new,geum,under=NAMES
    assert FAC[old]['lanes']==4 and FAC[new]['lanes']==2 and FAC[geum]['lanes']==4
    add(78594887,3,None,12.15,.045,.048,i=1,ref='1000007907 1000049402')
    add(516417603,3,11.72,None,-.051,-.067,j=2,ref='1000049301')
    add(1497011720,2,12.15,15.24,.048,-.005,ref='1000048801')
    add(1497011719,1,12.15,15.24,.048,-.005,ref='1000049101 1000049102')
    add(1497011733,2,15.24,11.72,.005,-.051,ref='1000048701')
    add(1497011734,1,15.24,11.72,.005,-.051,ref='1000049201')
    add(1497011739,2,15.24,12.82,-.005,-.008,kind=BORE,facility=old,ref='1000048801')
    mid0=sample_xy(line(78594888))
    mid1=sample_xy(line(825346359))[::-1]
    grid=np.linspace(0,1,max(len(mid0),len(mid1)))
    def resample(p):
        ss=smooth(p)
        return np.column_stack([np.interp(grid,ss/ss[-1],v) for v in p.T])
    middle=.5*(resample(mid0)+resample(mid1))
    normal=right(unit(np.gradient(middle,axis=0)))
    for way,sign,ref in [(78594888,1,'1000049001'),(825346359,-1,'1000048901')]:
        q=(middle+normal*sign*1.6)[::sign]
        z0,z1=(15.24,12.82) if sign==1 else (12.82,15.24)
        add(way,1,z0,z1,-.005 if sign==1 else .008,-.008 if sign==1 else .005,
            kind=BORE,facility=old,ref=ref,q=q)
        strips[-1]['middle']=True
    add(1497011731,2,12.92,15.24,.002,.005,kind=BORE,facility=new,ref='1000048701')
    # Approach splits towards Tongil-ro and the Hyeonjeo flyover.
    add(1497011741,2,12.82,13.76,-.008,.032,j=4,ref='1000048801 1000007904')
    add(1497011741,2,13.76,15.05,.032,.025,i=4,ref='1120023500')
    add(99364588,1,13.76,None,.009,-.024,j=2,ref='1000007903')
    add(99364613,1,12.82,15.05,-.008,.025,j=5,ref='1000049001 1000007904 1120023500')
    add(99364613,2,15.05,16.25,.025,.019,i=5,ref='1120023500')
    add(825346356,2,16.25,15.05,-.019,-.025,j=1,ref='1120023401')
    add(825346356,1,15.05,12.82,-.025,.008,i=1,ref='1120023401 1000008004 1000048901')
    add(1497011718,1,15.05,None,.015,.004,ref='1000008003')
    add(1497011730,2,None,12.92,-.027,-.002,ref='1000048701')
    # Carry both decks over Tongil-ro. Do not infer turns below the decks.
    add(99364603,2,16.25,22.82,.019,.037,kind=DECK,ref='1120023500 1120023501')
    add(825346355,2,22.82,16.25,-.037,-.019,kind=DECK,ref='1120023400 1120023401')
    add(204778118,2,22.82,30.44,.037,.043,ref='1120023501')
    add(825346357,2,30.44,22.82,-.043,-.037,ref='1120023400')
    add(516177113,1,None,30.44,.072,.043,i=3,ref='1120006306')
    add(99364616,1,30.44,None,-.043,-.067,j=4,ref='1120006406')
    add(825346358,2,30.44,34.06,.043,.002,ref='1120006305')
    add(99364601,2,34.06,30.44,-.002,-.043,ref='1120006405')
    add(204778128,2,34.06,31.42,.002,-.009,kind=BORE,facility=geum,ref='1120006304 1120006312')
    add(99364608,2,31.42,34.06,.009,-.002,kind=BORE,facility=geum,ref='1120006404 1120006413')
    add(1496980958,2,31.42,28.42,-.009,-.027,ref='1120006303')
    add(1497037013,2,28.42,31.42,.027,.009,ref='1120006403')
    # The two at-grade ramps are separate from Bongwon viaduct below.
    add(1178724926,1,28.42,None,-.027,-.06,ref='1120006303 1120006302 1120006310')
    add(516736340,1,None,28.42,.058,.027,i=2,ref='1120006410 1120006402 1120006403')
    add(1441985166,2,28.42,26.45,-.027,-.006,ref='1120006303 1120019600')
    add(1441985165,2,26.45,28.42,.006,.027,ref='1120019501 1120006403')
    add(204778122,2,26.45,24.25,-.006,-.060,kind=DECK,ref='1120019600')
    add(338082907,2,24.25,26.45,.060,.006,kind=DECK,ref='1120019501')
    add(1504807475,2,24.25,None,-.060,-.04,kind=DECK,ref='1120019600 1120019601 1120004905')
    add(1504803469,2,None,24.25,.045,.060,kind=DECK,ref='1120019500 1120019501')
    # Gwanghwamun. The 201 m facility includes open approaches. Only the
    # centre section at the mapped mouths is covered. Keep Sejong-daero above.
    assert FAC[under]['lanes']==2
    add(37399752,2,None,-4.45,-.005,-.016,i=10,ref='1000032100 1000032200')
    add(141957153,2,-4.45,-4.45,-.016,.016,kind=PLAZA,facility=under,ref='1000032100 1000032200')
    add(142077711,2,-4.45,None,.016,.004,j=1,ref='1000032100 1000032200')
    # Rail crosses on a separate structure at Sinchon. Each of the two
    # directed national links carries two lanes here.
    add(1495371406,4,None,None,.021,.021,kind=RAIL,facility='신촌굴다리',
        width=13.8,ref='1120004001 1120003901')
    # A centreline fork occurs before the outside edges physically diverge.
    # Share a vertical curve through the overlap, then fit each branch to the
    # original surface endpoint. Leave mapped plan coordinates unchanged.
    def fork(way,span,join,initial,exit_grade,final):
        branch=next(item for item in strips if item['way']==way and item['lanes']==1)
        d=branch['d']
        z=branch['z']
        run=d[-1]-span
        assert run>20.
        a=curve(d/span,z[0],join,initial*span,exit_grade*span)
        b=curve((d-span)/run,join,z[-1],exit_grade*run,final*run)
        branch['z']=np.where(d<=span,a,b)
    fork(99364588,33.,14.83,.032,.029,-.024)
    fork(825346356,29.,15.07,-.025,.019,-.008)
    fork(1497011718,29.,15.07,-.025,.019,.004)
    # Retain the junctions of all vehicular side streets inside a way.
    # The old atlas displays these roads but the lane graph omitted them.
    # Pin the common station to the identical OSM node on both streets.
    for way,main,endpoint in [(464155346,1497011720,-1),(464155347,78594887,-1),(1168305918,1497011741,0)]:
        key=node(way,endpoint)
        join=at(way,endpoint)
        trunk=next(s for s in strips if s['way']==main and g.LineString(s['q']).distance(g.Point(join))<1.)
        j=int(length(trunk['q']-join).argmin())
        assert 0<j<len(trunk['q'])-1 and length(trunk['q'][j]-join)<1.95
        z=trunk['z']
        old=trunk['d']
        trunk['q'][j]=join
        trunk['d']=smooth(trunk['q'])
        trunk['z']=np.interp(trunk['d']/trunk['d'][-1],old/old[-1],z)
        trunk.setdefault('interior',{})[j]=key
        h=trunk['z'][j]
        q,junctions=local_line(way,{464155346:[7,9],464155347:[10]}.get(way,[]))
        d=smooth(q)
        first,last=(float(land(q[0])),h) if endpoint<0 else (h,float(land(q[-1])))
        rate=(last-first)/d[-1]
        assert abs(rate)<.16
        # The terrain is steep here. Preserve the measured end elevations
        # and ease into the shared junction over the final few metres.
        add(way,1,first,last,rate,rate,q=q,width=2.64)
        s=strips[-1]
        s["interior"]=junctions
        if way==464155347:
            blend=np.minimum(1.,(d[-1]-d)/48.)
            s['z']=land(q)-(land(q[-1])-h)*(1-blend)
        else:
            smooth_speed=np.minimum(1.,np.minimum(d,d[-1]-d)/5.)*.64+.36
            progress=np.r_[0.,np.cumsum(np.diff(d)*(smooth_speed[:-1]+smooth_speed[1:])*.5)]
            s['z']=interp(progress/progress[-1],first,last)
        # Match the main carriageway across its *full* half-width. Meeting
        # only at the centre made the side road hover over a live lane.
        main_path=g.LineString(trunk['q'])
        near_road=d if endpoint==0 else d[-1]-d
        if way!=464155347:
            # Redistribute the lost elevation gradually across the alley.
            speed=np.clip((near_road-(trunk['width']*.5+.35))/3.,0.,1.)
            run=np.r_[0.,np.cumsum(np.diff(d)*(speed[1:]+speed[:-1])*.5)]
            s['z']=interp(run/run[-1],first,last)
        for k in np.flatnonzero(near_road<18.):
            p=g.Point(q[k])
            gap=main_path.distance(p)
            t=max(0.,min(1.,(gap-trunk['width']*.5-.52)/(12. if way==464155347 else 4.5)))
            local_z=np.interp(main_path.project(p),trunk['d'],trunk['z'])
            s['z'][k]=interp(t*t*(3.-2.*t),local_z,s['z'][k])
    # The north alley 464156013 crosses a building footprint. Preserve its
    # original drawing, but do not promote it to a through road.
    for way in (464155348,464155349,464156009):
        roots={key:(s['q'][j],s['z'][j]) for s in strips for j,key in s.get('interior',{}).items()}
        q,junctions=local_line(way,[5,9] if way==464155348 else [],roots)
        first=roots[node(way,0)][1]
        last=roots[node(way,-1)][1]
        a,b={464155348:(.07,-.06),464155349:(-.068,-.058),464156009:(.054,-.055)}[way]
        add(way,1,first,last,a,b,q=q,width=2.64)
        strips[-1]['interior']=junctions
    return strips



def arrange(ro):
    # Match both sides of each portal exactly. Centre the opposing lanes in
    # their common bore, preserving the OSM order on each approach.
    ends=defaultdict(list)
    for v in ro:
        for i,k in zip((0,-1),v['ends']):
            ends[k].append((v,i))
    internal={k for v in ro for k in v.get("interior",{}).values()}
    for k,arms in ends.items():
        z=[v['z'][i] for v,i in arms]
        assert np.ptp(z)<.001,(k,z)
        if len(arms)!=2 or k in internal:
            continue
        (a,i),(b,j)=arms
        if b['kind'] in COVER:
            a,b,i,j=b,a,j,i
        if a['kind'] in COVER:
            diff=a['q'][i]-b['q'][j]
            assert length(diff)<1.
            b['q']+=diff*np.maximum(0,1-abs(b['d']-b['d'][j])/21.)[:,None]
            b['d']=smooth(b['q'])
    for v in ro:
        v['normal']=right(unit(np.gradient(v['q'],axis=0)))
    for k,arms in ends.items():
        if len(arms)!=2 or k in internal:
            continue
        (a,i),(b,j)=arms
        assert i!=j
        na,nb=a['normal'][i],b['normal'][j]
        assert na@nb>.67,(k,na@nb)
        # A miter shared between the cut and its cover. The middle two
        # directional ribbons instead share the normals of the common bore.
        normal=unit(na+nb)
        if a.get('middle') or b.get('middle'):
            normal=na if a.get('middle') else nb
        a['normal'][i]=b['normal'][j]=normal
    return ends


def graph(ro,ends):
    old={}
    internal={k for s in ro for k in s.get('interior',{}).values()}
    assert internal=={436850136,13711216359,13711217265,4593020343,4593020345,4593020370,4593029257,4593020368}
    # Each attachment has an incident OSM way AND the original endpoint
    # coordinates in the packed graph. No nearest-neighbour connections.
    for s in ro:
        i=s['way']
        for k,j in zip(s['ends'],(s['start'],s['end'])):
            if k in internal or k in TERMINALS:
                continue
            if len(ends[k])==1 or i in (142077711,37399752):
                old[k]=anchor(i,j)
    adjusted={}
    ramp=[]
    for s in ro:
        if s['way'] not in (142077711,37399752):
            continue
        a,b=(old[k] for k in s['ends'])
        for j,rank in ((a,0),(b,-1)):
            if abs(XYZ[j,2]-s['z'][rank])>.01:
                adjusted[j]=s['z'][rank]
        for v,w in ((a,b),(b,a)):
            pair=np.flatnonzero((FROM==v)&(EDGE['f0']==w))
            assert len(pair)==1 and EDGE['f5'][pair[0]]==s['way']
            ramp.append((int(pair[0]),s['width'],s['limit']/3.6,s['lanes']))
    # The original importer defaulted primary/tertiary links to two lanes.
    # Two have an explicit single lane. Model one lane per side for the
    # narrower untagged turnaround, fitting the road outside the excavation.
    frontage=[]
    for i in sorted(FRONTAGE):
        assert WAYS[i]['tags']['oneway']=='yes'
        for edge in np.flatnonzero(EDGE['f5']==i):
            frontage.append((int(edge),3.2,30/3.6,1))
    ramp.extend(frontage)
    # Only complete from/via/to relations can restrict an ordered movement.
    bans=[]
    for rel,tags,parts in S['restrictions']:
        if tags.get('restriction')!='no_left_turn':
            continue
        pair={r:k for k,typ,r in parts}
        if not all(k in pair for k in ('from','via','to')):
            continue
        way,other=pair['from'],pair['to']
        pts=WAYS[way if way in WAYS else other]['nodes']
        q=next(point[1:] for point in pts if point[0]==pair['via'])
        for a in np.flatnonzero(EDGE['f5']==way):
            if length(XYZ[EDGE['f0'][a],:2]-q)>.08:
                continue
            for b in np.flatnonzero((EDGE['f5']==other)&(FROM==EDGE['f0'][a])):
                bans.append((int(a),int(b),rel))
    assert {r for a,b,r in bans}=={12336735,12480477}
    added=[]
    edges=[]
    fixed=dict(old)
    def vertex(q,z,k=None):
        if k in fixed:
            j=fixed[k]
            u=XYZ[j] if j<N else added[j-N]
            assert length(u[:2]-q)<.08 and abs(adjusted.get(j,u[2])-z)<.03,(k,u,q,z)
            return j
        idx=N+len(added)
        added.append(np.array([*q,z]))
        if k is not None:
            fixed[k]=idx
        return idx
    # The through lane is centred on merges. Keep other vehicles in the
    # same lane through width changes rather than snapping sideways at a tile.
    for s in ro:
        if s['way'] in (37399752,142077711):
            continue
        pts=s['q']
        d=s['d']
        offset=np.ones(len(pts))
        for j,k in zip((0,-1),s['ends']):
            shared=len(ends[k])==2 and all(other['lanes']==s['lanes'] for other,_ in ends[k])
            # Undivided roads maintain their right-hand traffic even at a
            # boundary with the original graph, in both directions.
            if not shared and s['one']:
                t=np.minimum(1.,np.abs(d-d[j])/24.)
                offset*=t*t*(3.-2.*t)
        ids=[vertex(q,z,s['ends'][0] if j==0 else s['ends'][1] if j==len(pts)-1 else s.get('interior',{}).get(j))
             for j,(q,z) in enumerate(zip(pts,s['z']))]
        flags=64|4|16|(8 if s['one'] else 0)|(32 if s['kind'] in COVER else 0)|(2 if s['kind']==DECK else 0)
        for k,(a,b) in enumerate(zip(ids,ids[1:])):
            edges.append((a,b,s['width'],s['limit']/3.6,flags,s['lanes'],s['way'],offset[k],offset[k+1]))
            if not s['one']:
                edges.append((b,a,s['width'],s['limit']/3.6,flags,s['lanes'],s['way'],1.,1.))
    edges.sort(key=lambda v:v[0])
    # Prove every newly added vertex can enter and leave the previous
    # strongly connected component, following the actual one-way directions.
    for src,dst in [(0,1),(1,0)]:
        adj=defaultdict(list)
        for e in edges:
            adj[e[src]].append(e[dst])
        queue=list(old.values())
        reach=set(queue)
        for a in queue:
            for b in adj[a]:
                if b not in reach:
                    reach.add(b)
                    queue.append(b)
        assert all(i in reach for i in range(N,N+len(added)))
    assert len(set((a,b) for a,b,*_ in edges))==len(edges)
    buf=bytearray()
    def put(fmt,*values):
        buf.extend(struct.pack('<'+fmt,*values))
    bus=np.flatnonzero(np.isin(EDGE['f5'],S['bus_only']))
    put('9I',0x43524732,N,M,len(added),len(edges),len(adjusted),len(ramp),len(bans),len(bus))
    for ix in bus:
        put('i',ix)
    for q in added:
        put('3f',*q)
    for a,z in sorted(adjusted.items()):
        put('if',a,z)
    for row in ramp:
        put('iffi',*row)
    for a,b,rel in bans:
        put('2i',a,b)
    for row in edges:
        put('iiffiiQff',*row)
    meta=dict(original_nodes=N,original_links=M,appended_nodes=len(added),appended_links=len(edges),
              tie_points={k:[j,*np.round(XYZ[j,:2],3)] for k,j in old.items()},
              bus_only_arcs=len(bus),portal_levels=adjusted,existing_approaches=ramp,blocked_movements=bans)
    return buf,meta


def packed_roads(tile):
    data=raw(DB/(tile+'.bin'))
    n=50816
    def take(fmt):
        nonlocal n
        values=struct.unpack_from('<'+fmt,data,n)
        n+=struct.calcsize('<'+fmt)
        return values
    for _ in range(take('i')[0]):
        _,_,r,c,t=take('fiiii')
        n+=4*r+8*c+4*t
    roads=[]
    for _ in range(take('i')[0]):
        _,flags,_,pts=take('fiii')
        roads.append(np.frombuffer(data,'3f',pts,n)[:,:2].astype(float))
        n+=12*pts
    return roads


def retired(ro):
    """Remove only matching rendered spans. Bridge vertices in the city file
    include additional height stations, unlike the two-dimensional atlas."""
    paths=defaultdict(list)
    for s in ro:
        if s['kind'] not in COVER:
            paths[s['way']].append(g.LineString(line(s['way'],s['start'],s['end'])))
    cache={}
    result=[]
    for tile,j,k,w,n,speed,flags,kind,name,points in S['atlas']:
        if k not in paths:
            continue
        if tile not in cache:
            cache[tile]=packed_roads(tile)
        p=cache[tile][j]
        assert np.max(length(p[[0,-1]]-np.array(points)[[0,-1]]))<.04
        hit=[]
        for r,(a,b) in enumerate(zip(p,p[1:]),1):
            if any(g.distance(l,g.Point((a+b)*.5))<.04 for l in paths[k]):
                hit.append(r)
        if not hit:
            continue
        assert hit==list(range(hit[0],hit[-1]+1))
        result.append((*map(int,tile.split('_')),j,hit[0],hit[-1],*p[hit[0]-1],*p[hit[-1]],k))
    assert {r[-1] for r in result}==set(paths)
    return sorted(result)


def physical(ro):
    # One shell and a double yellow line on the middle passage at Sajik,
    # independent lanes in the directed network.
    shared=[s for s in ro if s.get('middle')]
    a,b=shared
    q=.5*(a['q']+b['q'][::-1])
    normal=(a['q']-b['q'][::-1])/3.2
    assert np.abs(length(normal)-1).max()<.0001
    spans=[v for v in ro if not v.get('middle')]
    spans.append(dict(a,q=q,normal=normal,z=(a['z']+b['z'][::-1])*.5,d=smooth(q),
                      one=False,width=6.4,lanes=2))
    for s in spans:
        s['edge']=s['width']/2+.47
        if s['way'] in SIDE_LINKS:
            s['edge']=1.435
            # Flare the two tight inside turns using the free corner
            # between the existing footprints. The normal's magnitude stores
            # the half-width multiplier for these single-lane sections only.
            normal=s['normal'].copy()
            junctions=dict(s['interior'])
            junctions.update({0:s['ends'][0],len(normal)-1:s['ends'][1]})
            for j,key in junctions.items():
                if key not in (4593020345,4593029257) or s["way"]==464155346:
                    continue
                peak,run=(.36,5.) if key==4593020345 else (.25,3.1)
                scale=1.+peak*np.maximum(0.,1.-abs(s['d']-s['d'][j])/run)
                normal*=scale[:,None]
            s['normal']=normal
        if s['way'] in (37399752,142077711):
            s['edge']=3.47
        if s['kind']==PLAZA:
            s['edge']=FAC[NAMES[3]]['width']/2
        if s['kind']==BORE:
            s['edge']=s['width']/2+.77
        if s['kind']==RAIL:
            s['edge']=s['width']/2+.64
    return spans


def opening_mesh(spans):
    """Clip the actual 10 m terrain grid at open ramps only. Preserve all
    original land over covered passages, plus the streets under each bridge."""
    areas=[]
    edges=[]
    for i,v in enumerate(spans):
        if v['kind']!=OPEN:
            continue
        q,n,z=v['q'],v['normal'],v['z']
        l=q-n*v['edge']
        r=q+n*v['edge']
        outline=g.Polygon(np.vstack([l,r[::-1]]))
        assert outline.is_valid
        areas.append(outline)
        for side in (l,r):
            for j,(a,b) in enumerate(zip(side,side[1:])):
                edges.append((a,b,z[j],z[j+1]))
    # Snap submillimetre roundoff before cutting cells on the same seam.
    combined=g.set_precision(g.union_all(areas,grid_size=.001),.001)
    tiles={}
    walls=[]
    def cell(x,y):
        return math.floor(x/1000),math.floor(y/1000)
    def get(key):
        return tiles.setdefault(key,dict(cells=[],faces=[],sides=[]))
    for shape in g.get_parts(combined):
        if shape.area<.1:
            continue
        ax,ay,bx,by=shape.bounds
        for y in range(int(ay//10)*10,math.ceil(by/10)*10,10):
            for x in range(int(ax//10)*10,math.ceil(bx/10)*10,10):
                if not shape.intersects(g.box(x,y,x+10,y+10)):
                    continue
                key=cell(x,y)
                chunk=get(key)
                k=int(x%1000//10+100*(y%1000//10))
                if k in chunk['cells']:
                    continue
                chunk['cells'].append(k)
                # Same diagonal as Builder::face, same UVs. Pin heights
                # to the original triangle planes for a watertight border.
                for src in ([(0,0),(10,0),(10,10)],[(0,0),(10,10),(0,10)]):
                    xy=np.array(src)+[x,y]
                    base=g.Polygon(xy)
                    part=g.difference(base,combined,grid_size=.001)
                    if part.area<1.e-6:
                        continue
                    coeff=np.linalg.solve(np.column_stack([xy,np.ones(3)]),land(xy))
                    triangles=g.constrained_delaunay_triangles(part)
                    assert abs(triangles.area-part.area)<.002
                    for triangle in g.get_parts(triangles):
                        a=np.array(triangle.exterior.coords[:3])
                        chunk['faces'].append(np.column_stack([a,a@coeff[:2]+coeff[2]]).ravel().tolist())
    # Do not put a retaining wall through the other half of a merge, or
    # across the portal. Only the side edges visible on the union survive.
    exterior=combined.boundary.buffer(.002,cap_style='flat')
    for a,b,za,zb in edges:
        seg=g.LineString([a,b])
        for sub in g.get_parts(seg.intersection(exterior)):
            if sub.length<.03:
                continue
            left,rightpt=(np.array(p) for p in (sub.coords[0],sub.coords[-1]))
            zz=np.array([interp(seg.project(g.Point(p),normalized=True),za,zb) for p in [left,rightpt]])
            top=land(np.array([left,rightpt]))
            vals=[*left,*rightpt,*zz,*top]
            walls.append(vals)
            get(cell(*((left+rightpt)/2)))['sides'].append(vals)
    return tiles,combined


def write_surfaces(spans,removed,tiles):
    buf=bytearray()
    def put(fmt,*values):
        buf.extend(struct.pack('<'+fmt,*values))
    put('4I',0x47524432,len(spans),len(removed),len(tiles))
    for s in spans:
        code=1 if s['facility']==NAMES[0] else 2 if s['facility']==NAMES[1] else 3 if s['facility']==NAMES[2] else 4 if s['kind']==PLAZA else 5 if s['kind']==RAIL else 0
        put('Q6i2f',s['way'],s['kind'],code,s['lanes'],s['limit'],s['one'],len(s['q']),s['width']*.5,s['edge'])
        buf.extend(np.column_stack([s['q'],s['normal'],s['z'],s['d']]).astype('<f4').tobytes())
    for row in removed:
        put('5i4fQ',*row)
    for (x,y),t in sorted(tiles.items()):
        put('5i',x,y,len(t['cells']),len(t['faces']),len(t['sides']))
        buf.extend(np.array(t['cells'],dtype='<i4').tobytes())
        for k in ('faces','sides'):
            buf.extend(np.asarray(t[k],dtype='<f4').tobytes())
    return buf


def build():
    ro=connections()
    ends=arrange(ro)
    net,meta=graph(ro,ends)
    removed=retired(ro)
    spans=physical(ro)
    tiles,holes=opening_mesh(spans)
    geometry=write_surfaces(spans,removed,tiles)
    info=[]
    for s in ro:
        i=s['way']
        source=g.LineString(line(i,s['start'],s['end']))
        offset=g.distance(g.points(s['q']),source)
        slope=np.abs(np.diff(s['z'])/np.diff(s['d']))
        assert offset.max()<=(2.6 if i in SIDE_LINKS else 1.55) and slope.max()<(.193 if i in SIDE_LINKS else .105),(i,offset.max(),slope.max())
        q=s['q']
        ends=s['ends']
        elevation=land(q)-s['z']
        records=[v for key in s['ref'].split() for v in S['national'][key]]
        limits={}
        if records:
            # Check the actual reconciled station positions against national
            # road centrelines. Lateral offsets at wide dispersals, split
            # points and the ends of ministry records need not equal zero.
            centre=g.union_all([g.LineString(v[2]) for v in records])
            delta=g.distance(g.points(q),centre)
            assert delta.mean()<10 and delta.max()<21,(i,delta.mean(),delta.max())
            limits=dict(its_kmh=records[0][1][2],its_directional_lanes=' '.join(str(r[1][0]) for r in records),
                        its_mean_gap_m=round(float(delta.mean()),3),its_max_gap_m=round(float(delta.max()),3))
        info.append(dict(way=i,start=ends[0],end=ends[1],highway=WAYS[i]['tags']['highway'],
            street=WAYS[i]['tags'].get('name',''),facility=s['facility'],type=['approach','viaduct','tunnel','underpass','rail'][s['kind']],
            length_m=round(s['d'][-1],3),lanes=s['lanes'],oneway=s['one'],kmh=s['limit'],national=s['ref'],osm_kmh=WAYS[i]['tags'].get('maxspeed',''),**limits,
            initial_z=round(s['z'][0],3),final_z=round(s['z'][-1],3),max_grade=round(slope.max(),5),
            max_offset_m=round(offset.max(),4),min_ground_minus_road=round(elevation.min(),3),max_ground_minus_road=round(elevation.max(),3)))
    fac=[]
    for v in spans:
        name=v['facility']
        if name not in FAC:
            continue
        f=FAC[name]
        q=v['q'][[0,-1]]
        delta=min((length(q-np.array(f['ends'])[::j]) for j in [1,-1]),key=np.sum)
        assert delta.max()<40.
        fac.append([name,v['way'],*np.round(delta,2)])
    meta.update(excluded=[dict(way=464156013,reason='unresolved building conflict')],length_m=round(sum(s['d'][-1] for s in spans),2),
                directed_tunnel_ways=len(TUBES),bores=sum(s['kind'] in COVER for s in spans),
                original_surface_ranges=len(removed),road_strips=len(spans),affected_ground_tiles=len(tiles),
                cut_cells=sum(len(t['cells']) for t in tiles.values()),excavation_m2=round(holes.area,2),
                opening_matches=fac,
                sources={p.name:digest(p) for p in (SOURCE,DB/'lanes.bin',DB/'world.bin')})
    for f,payload in [('Connections.bin',net),('GradedRoads.bin',geometry)]:
        meta[f]=hashlib.sha256(payload).hexdigest()
        (DB/f).write_bytes(payload)
    with (REF/'Links.csv').open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,list(info[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(info)
    (REF/'Checks.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2)+'\n')
    print(meta['appended_links'],'new directed segments,',len(meta['tie_points']),'previous network vertices,',
          meta['bores'],'covered road sections,',meta['cut_cells'],'terrain cells,',len(geometry),'bytes')


if __name__=='__main__':
    build()

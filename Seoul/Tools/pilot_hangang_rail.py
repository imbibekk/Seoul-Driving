"""Rebuild the Hangang railway crossing from OSM rail centrelines and structure records.
The section types, approach order and track positions are evidence. Truss proportions,
support positions, platform levels and paint shades are reconstructions. Preserve all
current road and river routes. Do not use the estimates for real traffic.
"""
import argparse,json,math,struct
from pathlib import Path
import numpy as np
import shapely as g
from connection_build import land,DB
from pilot_rules import graph
from footway_source import read_index,polygons
from pilot_seoripul import need
from pilot_visitor_lanes import digest,unit
from pilot_samil import meshes

GROUND={
   "Nodeul5": [
      "https://map.kakao.com/link/roadview/37.5170920,126.9454456",
      9
   ],
   "Nodeul6": [
      "https://map.kakao.com/link/roadview/37.5173255,126.9464543",
      98
   ],
   "Nodeul7": [
      "https://map.kakao.com/link/roadview/37.5170022,126.9480524",
      112
   ],
   "RailBefore": [
      "https://map.kakao.com/link/roadview/37.5167955,126.9484945",
      107
   ],
   "RailUnder": [
      "https://map.kakao.com/link/roadview/37.5166608,126.9489138",
      106
   ],
   "RailAfter": [
      "https://map.kakao.com/link/roadview/37.5159511,126.9498999",
      313
   ],
   "RailNodeul": [
      "https://map.kakao.com/link/roadview/37.5165530,126.9475877",
      95
   ],
   "RailNorth": [
      "https://map.kakao.com/link/roadview/37.5232993,126.9558390",
      239
   ],
   "RailNorth2": [
      "https://map.kakao.com/link/roadview/37.5237934,126.9561224",
      249
   ],
   "RailSouth": [
      "https://map.kakao.com/link/roadview/37.5162566,126.9494579",
      299
   ]
}
DATA=[
 'https://encykorea.aks.ac.kr/Article/E0060958',
 'https://archive.much.go.kr/data/JD008/folderView.do?idnbr=2016011660&jobdirSeq=247',
 'https://museum.yongsan.go.kr/articles/view?boardCode=webzine_new&category=C8002-1&id=305&volume=C8001-2',
 'https://fliphtml5.com/wiriw/eliz/127/',
 'https://www.openstreetmap.org/copyright']
TRACKS={'C':[299211069,315423454],'D':[37928390,311747058],'A':[311747034],'B':[298992058]}
OUTLINES={'C':880050987,'D':880050988,'A':880050989,'B':880050990}
def axes(r):
    track={}
    for key in (37928390,311747058,299211069,315423454,311747034,298992058):
        p=r[str(key)]['pts']
        track[key]=g.LineString(p if p[0][1]>p[-1][1] else p[::-1])
    def pair(a,b):
        z=np.linspace(0,1,11)
        return g.LineString(.5*(g.get_coordinates(g.line_interpolate_point(track[a],z,normalized=True))+g.get_coordinates(g.line_interpolate_point(track[b],z,normalized=True))))
    return dict(C=pair(299211069,315423454),D=pair(37928390,311747058),A=track[311747034],B=track[298992058])

def xy(p):return np.array(p.coords[0])
def cross(path,t):
    d=xy(path.interpolate(min(path.length,t+.4)))-xy(path.interpolate(max(0.,t-.4)))
    return d[::-1]*[-1,1]/np.linalg.norm(d)

def build(cache,source,walk,rail,out):
    details=json.loads(rail.read_bytes())
    need(details['pbf']==json.loads((cache/'tags.json').read_bytes())['pbf_sha256'],'Different bridge data vintage')
    r=details['ways']
    rails=axes(r)
    for c,ids in TRACKS.items():
        need(all(r[str(k)]['tags']['bridge:name']=='한강철교' and r[str(k)]['tags']['gauge']=='1435' and
            r[str(k)]['tags']['railway']=='rail' for k in ids),'Check track positions')
        need(r[str(OUTLINES[c])]['tags']['bridge:structure']=='truss','Check span type')
    n,e=graph(source)
    # Use the full in-game channel centre and local pavement outlines.
    b=(DB/'han.bin').read_bytes()
    count=struct.unpack_from('<i',b,24)[0]
    main=g.LineString(np.frombuffer(b,'<f4',2*count,32).reshape(count,2))
    need(count>15000,'Bad Han centreline')
    houses,props=read_index(walk/'blocks.npz')
    houses=polygons(houses)
    house=g.STRtree(houses)
    roadways=[]
    for tile in ('-3_6','-3_5','-2_5','-2_6'):
        for index,(w,f,l,t) in enumerate(meshes(tile)):
            if len(t)<2:continue
            # Include the actual eastbound four-lane expansion and both
            # branches in the pavement exclusion used for the supports.
            if tile=='-3_6' and index==71:
                roadmap=json.loads((out/'Olympic.json').read_bytes())
                need(roadmap['expanded_sha256']==digest(source/'graph.bin'),'Fit Olympic-daero first')
                for j,s in enumerate(roadmap['rows']):
                    a=np.array([s['ax'],s['ay']]);p=np.array([s['bx'],s['by']])
                    v=(p-a)[::-1]*[-1.,1.]/math.dist(p,a)
                    ln=g.LineString([a+v*s['start'],p+v*s['end']])
                    roadways.append(ln.buffer(1.6*s['count']))
            if tile=='-3_6' and index==32:w=3.2
            roadways.append(g.LineString(t[:,:2]).buffer(.5*w))
    roads=g.STRtree(roadways)
    drive=e[np.flatnonzero((n['p'][e['a']][:,0]>-3300)&(n['p'][e['a']][:,0]<-900)&
        (n['p'][e['a']][:,1]>4800)&(n['p'][e['a']][:,1]<7400))]
    segments=g.linestrings(n['p'][np.stack([drive['a'],drive['b']],axis=1)])
    edgeIndex=g.STRtree(segments)
    SPURS={
    'C':((299211068,45121376),(298992061,315423456)),
    'D':((380136001,380136002),(380135992,428890005)),
    'A':((380135996,),(405672578,)),
    'B':((380135995,),(405672584,))}
    def continuation(c,path,side):
        pt=path.interpolate(0 if side==0 else path.length)
        ll=[]
        for k in SPURS[c][side]:
            pts=r[str(k)]['pts']
            if g.Point(pts[-1]).distance(pt)<g.Point(pts[0]).distance(pt):pts=pts[::-1]
            ll.append(g.LineString(pts))
        return g.LineString(np.mean([g.get_coordinates(g.line_interpolate_point(p,np.arange(0,106,2.))) for p in ll],axis=0))
    ramps=[]
    summary=[];rows=[];constraints=[];piers=[];results=[]
    def floor(d):return -21.02-3.05*d/1114.
    for c,path in rails.items():
        shape=g.Polygon(r[str(OUTLINES[c])]['pts'])
        dist=path.length
        need(1100.<dist<1125.,'Bridge endpoints changed')
        measure=shape.area/(shape.length*.5)
        # Half widths and support offsets are derived from the railway
        # envelopes. The northern side has a shared A/B track corridor.
        width=min(11.86,max(10.74,measure))if c in 'CD'else min(7.31,max(6.36,measure))
        def half(at):
            if c not in 'AB' or at<855.:return width/2.
            other=rails['B' if c=='A'else 'A']
            return max(1.81,min(width/2.,.497*path.interpolate(at).distance(other)))
        def foundation(at):
            p=xy(path.interpolate(at));v=cross(path,at)
            radius=half(at)
            arm=radius*.79 if radius>=3. else radius*.62
            base=g.LineString([p-v*arm,p+v*arm]).buffer(1.53,cap_style='flat')
            navigable=base.distance(main)
            curb=base.distance(roadways[roads.nearest(base)])
            wall=base.distance(houses[house.nearest(base)])
            return min(navigable-6.2,curb-.83,wall-.15),dict(
                centre=[round(float(z),4)for z in p],axis=v.round(6).tolist(),half=round(arm,4),
                water_gap=round(navigable,3),street_gap=round(curb,3),building_gap=round(wall,3))
        # The south-bank run consists of ten truss bays. Keep one
        # opening clear of the river course. Never guess piers inside a road.
        lengths=[62.72]*10 if c in 'AB' else [55.,78.4,55.]*3+[62.]
        stops=list(np.r_[0.,np.cumsum(lengths)])
        stops.extend(np.linspace(stops[-1],dist,22)[1:])
        edges=[]
        for j,nominal in enumerate(stops):
            shift=0.;a=None
            if j==0:options=[0.]
            elif j==31:options=[-t*.5 for t in range(19)]
            elif j<10:options=[0.]+[d/4.*s for d in range(1,36) for s in (-1,1)]
            else:options=[0.]+[d/4.*s for d in range(1,47) for s in (-1,1)]
            for d in options:
                if nominal+d<0 or nominal+d>dist:continue
                if edges and nominal+d<edges[-1]+11.2:continue
                margin,p=foundation(nominal+d)
                if margin<-.0001:continue
                shift=d;a=p;break
            edges.append(nominal+shift)
            if a is not None:
                piers.append(dict(line=c,number=j,station=round(edges[-1],4),top=round(floor(edges[-1]),5),**a))
            else:
                constraints.append(dict(line=c,number=j,station=round(nominal,3),type='no room at grade'))
        for k,(a,h) in enumerate(zip(edges,edges[1:])):
            p,q=xy(path.interpolate(a)),xy(path.interpolate(h))
            if k<10:
                style=1 if c in 'AB' else 2
                panels=7 if style==1 else 9 if h-a>69. else 7
            else:style=0;panels=0
            rows.append(dict(line=c,idx=k,kind=style,panels=panels,
                x=p[0],y=p[1],X=q[0],Y=q[1],low=floor(a),high=floor(h),start=half(a),end=half(h)))
        # Carry the rail seats to a bank beyond the riverside roads. Do
        # not place a solid bridge end in the Icheon-ro carriageway.
        for side in (0,1):
            approach=continuation(c,path,side)
            end=dist if side else 0.
            base=path.interpolate(end)
            need(base.distance(approach.interpolate(0.))<.018,'Changed bank alignment')
            start=24 if side else 0
            for k in range(0,96,12):
                p=xy(approach.interpolate(k));q=xy(approach.interpolate(k+12))
                d=half(end)
                fixed=k>=start
                if fixed:
                    envelope=g.LineString([p,q]).buffer(d,cap_style='flat')
                    need(envelope.distance(roadways[roads.nearest(envelope)])>.4 and
                          envelope.distance(houses[house.nearest(envelope)])>.4,'Check the rail bank')
                ramps.append(dict(line=c,side=side,index=k//12,solid=int(fixed),
                    x=p[0],y=p[1],X=q[0],Y=q[1],z=floor(end),half=d))
        for j in sorted(edgeIndex.query(path,predicate='intersects')):
            at=g.intersection(path,segments[j])
            if not isinstance(at,g.Point):continue
            t=path.project(at)
            z=float(land(xy(at)))+.14
            gap=floor(t)-z
            need(gap>4.68,'Check model road clearance')
            results.append(dict(line=c,way=int(drive[j]['way']),at=round(t,2),gap=round(gap,3)))
        summary.append(dict(bridge=c,track_ids=TRACKS[c],outline=OUTLINES[c],mapped_metres=round(dist,3),
            footprint=round(shape.area,1),corridor=round(width,2),river=round(path.project(path.intersection(main)),2)))
    print('Road crossings',len(results),'minimum',min(a['gap']for a in results),'supports',len(piers),'held',constraints)
    need(len(results)==32 and len(rows)==124 and len(piers)>107,'Unexpected river crossing')
    out.mkdir(parents=True,exist_ok=True)
    report=dict(name='한강철교',data=DATA,observations=GROUND,
        extract=details['pbf'],roads=digest(source/'graph.bin'),
        summary=summary,spans=rows,approaches=ramps,spurs=SPURS,supports=piers,clearance=results,withheld=constraints,
        method='Modelled with six mapped 1,435 mm railway tracks on A, B, C and D. Each is built as ten southern metal trusses and a northern plate-girder run. A and B converging near the north bank are represented with narrower side girders.',
        limits='The top chords, beams, deck profile, individual pier sites and clearances are estimates in game coordinates. Supports are tested against the local street and footpath meshes, building outlines and navigation route. Do not infer actual headroom. No live rail movements.')
    (out/'Hangang railway.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    with (out/'MetroRailData.inl').open('w')as f:
        f.write('// Generated by Tools/pilot_hangang_rail.py. Six tracks on four lines.\n#pragma once\nnamespace SeoulRail {\n')
        f.write('struct Span {int line,id,kind,panels;double x,y,ex,ey,low,high,half,other;};\ninline constexpr Span spans[]={\n')
        def row(items):f.write(' {'+','.join(str(round(float(h),5))if type(h)!=int else str(h)for h in items)+'},\n')
        for s in rows:row(['ABCD'.index(s['line']),*list(s.values())[1:]])
        f.write('};\nstruct Support {int line,id;double x,y,ux,uy,r,top;};\ninline constexpr Support piers[]={\n')
        for s in piers:row(['ABCD'.index(s['line']),s['number'],*s['centre'],*s['axis'],s['half'],s['top']])
        f.write('};\nstruct Bank{int line,side,id,solid;double x,y,ex,ey,z,half;};\ninline constexpr Bank banks[]={\n')
        for s in ramps:row(['ABCD'.index(s['line']),*list(s.values())[1:]])
        f.write('};\n}\n')
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('cache','source','walk','rail','out'):parser.add_argument(k,type=Path)
    build(**vars(parser.parse_args()))

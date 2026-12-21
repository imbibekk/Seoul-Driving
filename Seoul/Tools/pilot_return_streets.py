"""Four repeatable failures on return drives. Match the exact public street and
signal records before writing any local corrections. Kakao links are for review.
No provider panoramas or API payloads are exported.
"""
import argparse
import json
import math
from pathlib import Path

import numpy as np
import shapely as g

from pilot_crossing_ground import RoadChecks, rows, book, project, LEGACY, available
from pilot_rules import graph
from pilot_samil import meshes
from pilot_visitor_clearance import load_poles
from pilot_visitor_lanes import Survey, digest, coords, unit

def need(ok,msg):
    if not ok:raise ValueError(msg)

def point(x,y):
    lat,lon=coords(x,y)
    return f'https://map.kakao.com/link/roadview/{lat},{lon}'

def corners(root,n,e):
    # Traffic replay wheel centre, yaw and edge immediately before the first
    # guard. Require the actual front sweep, not just a nearby lane centre.
    ref=[(4,8,73,9708,508831,129733412,4467.136,8268.306,.292,'강남대로96길','2026-06'),
         (-6,1,96,9200,214413,266954986,-5838.736,1068.970,1.957,'성산로6길','2026-07')]
    poles,ends,sha=load_poles(root/'Content/Metro/Alleys')
    prev=rows(root/'Reference/Pilot/UtilityClearance.csv')
    lookup={tuple(v[:2]):i for i,v in enumerate(poles)}
    prior={lookup[(float(v['x']),float(v['y']))]for v in prev}
    extra=set()
    checks=[]
    for x,y,slot,seed,index,way,px,py,yaw,name,date in ref:
        ids,=np.where((poles[:,5]==x)&(poles[:,6]==y)&(poles[:,7]==slot))
        need(len(ids)==1 and int(poles[ids[0],4])==seed and ids[0] not in prior,'Wrong estimated pole')
        k=ids[0];edge=e[index]
        need(edge['way']==way and not edge['flags']&2,'Wrong alley')
        link=g.LineString(n['p'][[edge['a'],edge['b']]])
        centre=np.array([px,py])
        tip=centre+1.49*np.array([math.cos(yaw),math.sin(yaw)])
        gap=np.linalg.norm(poles[k,:2]-tip)
        # Exact guard position is one time step ahead of the logged position.
        need(gap<1.09 and link.distance(g.Point(centre))<edge['width']*.5+.75,'No bumper conflict')
        extra.add(int(k))
        checks.append(dict(street=name,edge=index,way=way,tile=[x,y],slot=slot,seed=seed,
                           pole=poles[k,:2].tolist(),taps=int(poles[k,8]),car=[px,py],heading=yaw,
                           last_bumper_m=round(gap,4),month=date,view=point(px,py)))
    need(len(extra)==2,'Duplicate corner')
    lost=sum(1 for k,q in ends if not({k,lookup[q]}&prior) and {k,lookup[q]}&extra)
    return dict(source=sha,sites=checks,wires=lost,taps=sum(v['taps'] for v in checks),
                lights=sum(int(poles[k,4])%3!=0 for k in extra))

def gayang(cache,official,hd,manifest,root,n,e):
    data=official/'OA-23081-1.xlsx'
    shape=json.loads(manifest.read_text())
    need(digest(data)==shape['input_sha256'][data.name],'City register has changed')
    row=next(v for v in rows(LEGACY) if v['id']=='479')
    old='06-0000045337';current='06-0000012865'
    need(row['register']==old and row['pin']=='59' and row['tile']=='-12_0','Different legacy pin')
    city=[r for r in book(data) if r[2] in (old,current)]
    need(len(city)==1 and city[0][2]==current and city[0][5]=='유','Check which of the two pins is signalized')
    centre=project([city[0][7:9]])[0]
    pending=rows(root/'Reference/Footways/CrossingDecisions.csv')
    pin=next(v for v in pending if v['register']==current)
    need(pin['tile']=='-12_0' and pin['pin']=='2' and pin['signal']=='2','Changed assignment')
    p=np.array([float(pin[k])for k in ('east','south')])
    u=unit(np.array([[float(pin[k])for k in ('dy','dx')]])*[1.,-1.])[0]
    v=np.array([-u[1],u[0]])
    road=e[19560]
    need(road['way']==517278694==e[19564]['way'] and road['b']==e[19564]['b'] and
         n['signal'][road['b']]==7029 and math.dist(p,centre)<.8,'Wrong road or signal')
    for id in [19560,19564]:
        a,b=e[id]['a'],e[id]['b']
        need(abs(unit((n['p'][a]-n['p'][b])[None,:])[0]@u)>.9999,'Changed road bearing')
    h=road['width']*.5
    need(abs(h-10.1)<.005 and e[19564]['lanes']==road['lanes']==6,'Expected six lanes')
    depth=11.5
    test=RoadChecks(cache)
    exits=test.land(p,u,float(h),depth,(-1.04,1.04))
    need(exits is not None,'No unobstructed pedestrian path')
    banks=[g.LineString([p+side*v*depth+u*t for t in (min(-.72,side*1.04),max(.72,side*1.04))]) for side in (-1.,1.)]
    need(not any(available(test.space,test.walks,banks)),'Landing is missing')
    # The A2 attributes are reduced. Confirm direction only. The double
    # row width is a model estimate, not a measured lane or survey dimension.
    survey=Survey(hd,manifest)
    cuts=survey.index.query(g.Point(p),predicate='dwithin',distance=9.6)
    agree=sum(abs(survey.directions[k]@u)>.98 for k in cuts)
    need(agree>=4,'No independent directional support')
    line=test.roads.lines[next(i for i in test.roads.index.query(g.Point(p),predicate='dwithin',distance=.1)
                        if test.roads.way[i]==517278694 and test.roads.order[i]==57)]
    prior=[float(row['east']),float(row['south'])]
    return dict(workbook=digest(data),retired=old,signalized=current,location=city[0][6],
           district=city[0][1],old=prior,centre=p.tolist(),register=centre.tolist(),move_m=round(math.dist(prior,p),3),
           east_axis=u.tolist(),half=round(float(h),3),depth=depth,model_width=7.2,lanes=6,direction_refs=int(agree),
           station=line.project(g.Point(p)),fragment=line.length,landings=[list(b.coords)for b in banks],
           old_view=point(*prior),view=point(*p),month='2026-07')

def mokdong(official,n,e):
    # The through bridge and the descending approach join the same shared
    # node. These are not the four at-grade lanes crossing beneath them.
    wanted={'1140279802','1140279301','1140279201','1140279501'}
    links={}
    for line in (official/'roads.jsonl').open():
        if not any(k in line for k in wanted):continue
        _,data,wkb=json.loads(line)
        if data[0] in wanted:
            item=g.from_wkb(wkb)
            need(data[2]=='목동서로' and data[3]==50 and item.distance(g.Point(n['p'][136652]))<9.,'Check bridge name')
            links[data[0]]=dict(lanes=data[1],speed=data[3],updated=data[6])
    need(set(links)==wanted,'Missing national approach')
    roads=meshes('-9_3')
    refs={22:(14,2,18,219812223,275619),124:(6,4,11,474529132,276139),205:(6,3,5,1432508676,276322)}
    location=n['p'][136652]
    for j,(flags,lanes,count,way,k) in refs.items():
        w,f,l,xyz=roads[j]
        need(f==flags and l==lanes and count==len(xyz) and
             np.linalg.norm(xyz[0 if j==22 else -1,:2]-location)<.015 and
             e[k]['way']==way and 136652 in (e[k]['a'],e[k]['b']),'Different branch')
    def edge(i):
        w,_,_,xyz=roads[i]
        d=unit(np.diff(xyz[:,:2],axis=0))
        offset=.5*w*np.c_[-d[:,1],d[:,0]]
        return g.LineString(np.stack([xyz[:-1,:2]-offset,xyz[1:,:2]-offset],axis=1).reshape(-1,2))
    primary,ramp=edge(22),edge(205)
    tip=primary.intersection(ramp)
    need(tip.geom_type=='Point' and 14.<primary.project(tip)<16. and 15.<ramp.project(tip)<17.,'Unexpected gore')
    # Make the outside edges continuous too. The right shoulder of the
    # west lane and the far side of the return merge at the two existing
    # ends of the 13.8 m span. No horizontal snap of a traffic node.
    def normal(a):return a/np.linalg.norm(a)
    def right(a):return np.asarray([-a[1],a[0]])
    east=normal(roads[124][-1][-1,:2]-roads[124][-1][-2,:2])
    west=normal(roads[22][-1][1,:2]-roads[22][-1][0,:2])
    back=normal(roads[205][-1][-1,:2]-roads[205][-1][-2,:2])
    turn=right(east)*roads[124][0]*.5
    main_delta=turn-right(west)*roads[22][0]*.5
    ramp_delta=-turn-right(back)*roads[205][0]*.5
    need(3.5<np.linalg.norm(main_delta)<3.9 and 3.2<np.linalg.norm(ramp_delta)<3.7,'Unexpected taper')
    for way,lanes,width in ((1133042770,2,6.4),(664565816,1,3.84)):
        branches=e[e['way']==way]
        need(len(branches)==10 and (branches['lanes']==lanes).all() and
             np.max(np.abs(branches['width']-width))<.018,'Check low parking approach')
    return dict(links=links,node=136652,outer_west=main_delta.tolist(),outer_ramp=ramp_delta.tolist(),
        parking_way=664565816,turn_way=1133042770,parking_pin=6218236534,
        reference_views=['https://map.kakao.com/link/roadview/37.5387859,126.8848512',
                         'https://map.kakao.com/link/roadview/37.5388247,126.8848687',
                         'https://map.kakao.com/link/roadview/37.5390078,126.8853557',
                         'https://map.kakao.com/link/roadview/37.5389232,126.8851263',
                         'https://map.kakao.com/link/roadview/37.5388491,126.8851704'],
        notes='The two outside edges tie into the true width of the approach. The taper, curve in plan, divider paint, attenuation device and rails are reconstructed. No branch at grade connects to the deck.',centre=location.tolist(),z=float(n['z'][136652]),ways=[v[3]for v in refs.values()],
        tip=list(tip.coords[0]),open_until=primary.project(tip),open_from=ramp.project(tip),view=point(*location),month='2026-07')

def verify_sides(city,root):
    # Each archived marking was fitted to its broad road. Keep the source
    # record for review. Only one of the five IDs is in the August update.
    specified=[
        ('-4_-1',52,'06-0000049728',19.2,0.,'2015-05','A legacy strip spans the underpass. The old stream view does not show a road crossing. No current city point within 40 m.',["https://map.kakao.com/link/roadview/37.5825317,126.9369797","https://map.kakao.com/link/roadview/37.5829374,126.9367265"]),
        ('-9_7',45,'06-0000050581',19.2,0.,'2026-07','The obsolete district pin led into the wall of the elevated structure. The narrow street has an edge line and no spanning zebra.',["https://map.kakao.com/link/roadview/37.5066806,126.8752642","https://map.kakao.com/link/roadview/37.5066471,126.8753151"]),
        ('-9_3',57,'06-0000030996',9.6,6.4,'2026-07','Current two-part city record. Keep its crossing axis and centre on the two-lane turn.',["https://map.kakao.com/link/roadview/37.5386769,126.8847824","https://map.kakao.com/link/roadview/37.5387858,126.8848579"]),
        ('8_7',2,'06-0000034521',17.772052,0.,'2026-06','The older polygon crossed the through road. Views in both directions show a shorter crossing confined to a separate entrance. Keep that entrance unguessed.',["https://map.kakao.com/link/roadview/37.5073723,127.0678210","https://map.kakao.com/link/roadview/37.5075250,127.0676850","https://map.kakao.com/link/roadview/37.5075968,127.0678663"]),
        ('-10_5',102,'06-0000030072',7.3385187,0.,'2026-07','The older polygon leads into trees at a car park. The current frontage shows an access street and pavers without this crossing.',["https://map.kakao.com/link/roadview/37.5256080,126.8718072","https://map.kakao.com/link/roadview/37.5255002,126.8717392"])]
    archive=rows(root/'Reference/Footways/CrossingDecisions.csv')
    walkers=rows(LEGACY)
    current=[r for r in book(city) if len(r)>8 and all(str(v).replace('.','',1).isdigit()for v in r[7:9])]
    xy=project([r[7:9]for r in current])
    sites=[]
    for tile,pin,code,old,new,date,note,views in specified:
        a=next(r for r in archive if r['tile']==tile and int(r['pin'])==pin)
        need(a['register']==code and abs(float(a['length'])-old)<.003 and a['signal']=='1','Crossing changed')
        need(not any(r['register']==code or (r['tile']==tile and int(r['pin'])==pin)for r in walkers),
             'Update the actors with the marking')
        x,y=float(a['east']),float(a['south'])
        closest=np.linalg.norm(xy-[x,y],axis=1).min()
        if new:
            need(current[np.linalg.norm(xy-[x,y],axis=1).argmin()][2]==code and closest<.4,'Check turn crossing')
        else:
            need(not any(r[2]==code for r in current) and closest>30.,'Current record needs checking')
        sites.append(dict(tile=tile,pin=pin,register=code,xy=[x,y],axis=[float(a['dx']),float(a['dy'])],
            source=a['source'],old=old,new=new,closest_m=round(float(closest),3),date=date,note=note,views=views))
    return sites

def supports():
    # Fit the two visible crossheads under the span. The tags and visual
    # checks establish their presence, not surveyed pier centres. Require
    # a full ground-road and footway clearance around both modelled columns.
    roads=meshes('-9_3')
    line=g.LineString(roads[22][-1][:,:2])
    pieces=[]
    for station,offset in ((27.,-2.20),(47.25,0.)):
        a=np.asarray(line.interpolate(station).coords[0])
        axis=np.array(line.interpolate(station+.5).coords[0])-np.array(line.interpolate(station-.5).coords[0])
        right=np.array([-axis[1],axis[0]])
        centre=a+right*offset
        closest=100.
        for j,(width,flags,_,xyz)in enumerate(roads):
            if flags&2:continue
            half=.5*{175:3.84,198:6.4}.get(j,width)
            closest=min(closest,g.LineString(xyz[:,:2]).distance(g.Point(centre))-half)
        need(closest>2.20,'Mokdong column needs another site')
        pieces.append(dict(station=station,offset=offset,bearing=axis.tolist(),centre=centre.tolist(),
            min_edge_m=round(float(closest),3),model_radius_m=1.06))
    return pieces

def generate(cache,walk,official,city,hd,manifest,project,output):
    n,e=graph(cache)
    bridge=mokdong(official,n,e)
    bridge['columns']=supports()
    markings=verify_sides(city/'OA-23081-1.xlsx',project)
    curb=corners(project,n,e)
    cross=gayang(walk,city,hd,manifest,project,n,e)
    result=dict(mokdong=bridge,side_crossings=markings,gayang=cross,corners=curb,graph=digest(cache/'graph.bin'),hd=digest(manifest),
                limitations='The fork profile and zebra width are modelled. The curb objects were generated. No guessed new turn or crossing ID.')
    output.mkdir(exist_ok=True,parents=True)
    (output/'Return streets.json').write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n')
    lines=['// Generated by Tools/pilot_return_streets.py','#pragma once','namespace SeoulReturns {',
           'struct Corner {double x,y;int seed;};','inline constexpr Corner poles[]={']
    for r in curb['sites']:lines.append(' {'+','.join(map(str,[*r['pole'],r['seed']]))+'},')
    lines.append('};')
    for k in ('wires','taps','lights'):lines.append('inline constexpr int '+k+'='+str(curb[k])+';')
    for k,val in (('gx',cross['centre'][0]),('gy',cross['centre'][1]),('ux',cross['east_axis'][0]),('uy',cross['east_axis'][1]),
                  ('width',cross['model_width']),('station',cross['station']),('fragment',cross['fragment']),
                  ('mx',bridge['centre'][0]),('my',bridge['centre'][1]),('mz',bridge['z']),
                  ('throughEnd',bridge['open_until']),('rampStart',bridge['open_from']),('tipX',bridge['tip'][0]),('tipY',bridge['tip'][1]),
                  ('westDX',bridge['outer_west'][0]),('westDY',bridge['outer_west'][1]),
                  ('rampDX',bridge['outer_ramp'][0]),('rampDY',bridge['outer_ramp'][1])):
        lines.append('inline constexpr double '+k+'='+str(float(val))+';')
    lines+=['struct Pier {double station,offset,x,y;};','inline constexpr Pier piers[]={']
    for c in bridge['columns']:lines.append(' {'+','.join(map(str,[c['station'],c['offset'],*c['centre']]))+'},')
    lines+=['};','struct Paint {int tx,ty,pin;double x,y,prior,span;};','inline constexpr Paint changes[]={']
    for m in markings:lines.append(' {'+','.join(map(str,[*m['tile'].split('_'),m['pin'],*m['xy'],m['old'],m['new']]))+'},')
    lines+=['};']
    (output/'MetroReturnStreetsData.inl').write_text('\n'.join(lines+['}','']))
    print('Return street checks',cross['move_m'],cross['direction_refs'],curb['wires'],bridge['tip'])

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('cache','walk','official','city','hd','manifest','project','output'):
        parser.add_argument('--'+k,type=Path,required=True)
    generate(**vars(parser.parse_args()))

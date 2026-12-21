"""Check the westbound Jong-ro median bus service, Jonggak to Gwanghwamun.

Use boarding records for stop type, the ordered BIS leg for direction,
the surveyed innermost NGII A2 samples and the bus-only OSM carriageway.
Continue along the measured NGII centre markings when lane samples end.
Keep all services joined either side of the stops, including their signals.
"""
import argparse, csv, json
from pathlib import Path
import numpy as np
import shapely as g
from pilot_bus_records import originals,calls
from pilot_visitor_lanes import Survey, coords, digest, PIN
from pilot_rules import graph
from pilot_visitor_dividers import load_markings

def require(ok,reason):
    if not ok:raise ValueError(reason)

def smooth(u):
    t=np.clip(u,0.,1.)
    return t*t*(3.-2.*t)

def generate(root,cache,hd,manifest,output):
    metro=root/'Content/Metro'
    checks=root/'Reference/Pilot/BusChecks.csv'
    with checks.open(encoding='utf-8-sig') as src:
        stations={r['ars']:r for r in csv.DictReader(src)}
    pair=['01012','01010']
    for code in pair:require(stations[code]['category']=='중앙차로','not a median stop')
    require(all(stations[s]['category']=='일반차로'for s in ('01763','01118')),'curb service changed')
    siblings={k:(lab,xy,a,b,list(stops))for k,lab,xy,a,b,stops in originals(metro)if set(pair).intersection(lab[5:7])}
    legs={k:(lab,xy,a,b,list(stops))for k,lab,xy,a,b,stops in originals(metro)if lab[5:7]==pair}
    require(len(legs)==14 and 20 in legs and 194 not in legs,'unexpected service count')
    base=legs[20]
    require(all(v[1:]==base[1:]for v in legs.values()),'one route has its own path')
    selected=[]
    for route,seq,node,k,flags,section,data in calls(metro):
        if k not in siblings:continue
        lab=siblings[k][0]
        require([route,seq,node]==[int(lab[i])for i in (0,2,3)] and section>0 and len(data)>=16,'changed BIS sequence')
        points=np.frombuffer(data,'<f4').reshape(-1,2)
        if k in legs:require(points[0,0]-points[-1,0]>310.,'reversed bus link')
        selected.append(dict(leg=k,route=route,number=int(lab[1]),sequence=seq,section=section))
    require(sorted(r['leg']for r in selected)==sorted(siblings) and len(siblings)==40,'missing BIS shape')
    ahead,links=graph(cache)
    spans=links[links['way']==1205728389]
    require(len(spans)==8 and np.all(spans['flags']&128),'missing reserved carriageway')
    x,y=ahead['p'][spans['b'][np.argmin(np.abs(ahead['p'][spans['b'],0]-355.))]]
    require(abs(x-355.)<1 and abs(y-419.)<.5,'changed east bus approach')
    # Independent survey candidates, westbound, near the median side
    # between the protected platform and the last continuous A2 link.
    hdmap=Survey(hd,manifest)
    xs=np.arange(85.,232.,2.)
    track=[]
    for q in xs:
        p=g.Point(q,421.)
        ix=hdmap.index.query(p,predicate='dwithin',distance=1.4)
        rows=[]
        for k in ix:
            if hdmap.directions[k,0]>-.98:continue
            line=hdmap.lines[k];pt=line.interpolate(line.project(p))
            if abs(pt.x-q)<.14:rows.append(pt.y)
        require(rows and np.ptp(rows)<.28,'ambiguous centre lane')
        track.append(np.median(rows))
    require(max(abs(np.diff(track)))<.16,'discontinuous centre')
    fit=np.arange(len(xs))%6==0
    fit[-1]=True
    # B2 records provide the physical centre markings even where the
    # compact A2 export has no separate bus lane at the stop. Use only
    # the westbound side of the marked central divider.
    b2=load_markings(hd,manifest)
    b2=b2[(b2[:,4]==501)&np.isin(b2[:,5],[111,121])&(abs(b2[:,1]-423)<3.)&
          (abs(b2[:,3]-b2[:,1])<1.6)&(abs(b2[:,2]-b2[:,0])>.2)]
    samples=[]
    for q in np.arange(63.,480.,2.):
        cuts=b2[((b2[:,0]-q)*(b2[:,2]-q))<=0.]
        if not len(cuts):continue
        cuts=cuts[:,1]+(q-cuts[:,0])*(cuts[:,3]-cuts[:,1])/(cuts[:,2]-cuts[:,0])
        if np.ptp(cuts)<.42:continue
        samples.append([q,min(cuts),max(cuts)])
    gx,gy,opposite=np.array(samples).T
    require(np.all((opposite-gy>.42)&(opposite-gy<1.3)),'unexpected divider width')
    require(gx.min()<=77 and gx.max()>454 and max(np.diff(gx))<55,'insufficient centre divider')
    train=fit&(xs<182.)
    offset=float(np.median(np.interp(xs[train],gx,gy)-np.array(track)[train]))
    require(1.43<offset<1.97,'lane offset conflict')
    guideX=np.r_[gx[gx<xs.min()],xs[fit],gx[gx>xs.max()]]
    guideY=np.r_[gy[gx<xs.min()]-offset,np.array(track)[fit],gy[gx>xs.max()]-offset]
    require(abs(np.interp(x,guideX,guideY)-y)<3.,'separate OSM busway required')
    # A common longitudinal fit for all four path shapes. Preserve the
    # x station so both ends of each dwell use the same door projection.
    patterns={};profiles=[];pads={}
    for row in sorted(selected,key=lambda r:r['leg']):
        lab,xy,a,b,controls=siblings[row['leg']]
        key=tuple(lab[5:7])
        if key in patterns:
            i=patterns[key]
            require((xy,a,b,controls)==profiles[i]['source'],'shape differs by line')
            row['profile']=i;continue
        i=len(profiles)
        row['profile']=i;patterns[key]=i
        old=np.frombuffer(xy,'<f4').reshape(-1,2).astype(float)
        pos=old[:,0]
        # Average samples over the wheelbase. Keep transverse movement
        # smooth at the transition between busway and general traffic.
        median=np.mean([np.interp(pos+d,guideX,guideY) for d in np.arange(-3.,3.1,.5)],axis=0)
        weight=smooth((pos-43.)/25.)*smooth((490.-pos)/49.)
        if key[0]=='01010':
            weight[np.flatnonzero(pos<30.)[0]:]=0.
        if key[1]=='01012':weight[:np.flatnonzero(pos<491.)[0]]=0.
        require(np.max(abs(median-old[:,1])*weight)<9.,'different geometry near a stop')
        new=old.copy()
        new[:,1]+=weight*(median-old[:,1])
        def chord(v):return np.r_[0.,np.cumsum(np.linalg.norm(np.diff(v,axis=0),axis=1))]
        distances=chord(old);lengths=chord(new)
        def progress(s):return float(np.interp(s,distances,lengths))
        target=g.LineString(new)
        for name,s0 in zip(key,[a,b]):
            if name not in pair:continue
            v=progress(s0)
            p=np.array(target.interpolate(v).coords[0])
            axis=np.array(target.interpolate(v+4.).coords[0])-np.array(target.interpolate(v-4.).coords[0])
            axis/=np.linalg.norm(axis)
            # Keep the front door longitudinally registered to the pin.
            # Width here is modelled. Only use it between a verified
            # stop and its bus lane where no platform survey is available.
            nose=p+axis*4.56
            q=nose+np.array([-axis[1],axis[0]])*3.19
            pin=np.array([float(stations[name]['east']),float(stations[name]['south'])])
            require(abs((nose-pin)@axis)<.3 and np.linalg.norm(q-pin)<5.,'door outside stop')
            if name in pads:require(np.linalg.norm(q-pads[name][1])<.04,'through ride position jump')
            else:pads[name]=(int(stations[name]['node']),q,axis,pin)
        moved=np.flatnonzero(abs(new[:,1]-old[:,1])>.00001)
        require(np.max(abs(np.diff(new[:,1])[moved[:-1]]/np.diff(pos)[moved[:-1]]))<.23,'sharp lane change')
        profile=dict(key=key,source=(xy,a,b,controls),old=old,new=new,first=int(moved.min()),last=int(moved.max()),
                     a=progress(a),b=progress(b),stops=[(s,progress(s),group,phase)for s,group,phase in controls])
        profiles.append(profile)
    require(len(profiles)==4,'changed variants')
    line=profiles[patterns[tuple(pair)]]
    select=(xs>=153.)&~fit
    def error(pts):return np.abs(np.interp(xs[select],pts[::-1,0],pts[::-1,1])-np.array(track)[select])
    prior=error(line['old']);current=error(line['new'])
    require(current.max()<.1 and prior.max()>7.,'no verified improvement')
    record=dict(stops=[stations[k]for k in pair],services=selected,legs=len(selected),shared_services=len(legs),
                platforms=[dict(node=n,centre=q.round(3).tolist(),axis=d.round(6).tolist(),registration_gap_m=round(float(np.linalg.norm(q-p)),3))
                           for n,q,d,p in pads.values()],
                ignored_leg={'number':109,'reason':'regular kerb stops 01763 to 01118'},
                a2_source=PIN,a2_samples=len(xs),control_samples=int(fit.sum()),evaluation_samples=len(prior),
                b2_samples=len(gx),largest_b2_gap_m=round(float(max(np.diff(gx))),3),typical_separation_m=round(offset,3),
                along_x=[float(xs[select][0]),float(xs[select][-1])],osm_busway=1205728389,
                median_lateral_before_m=round(float(np.median(prior)),3),median_lateral_after_m=round(float(np.median(current)),3),
                max_lateral_before_m=round(float(prior.max()),3),max_lateral_after_m=round(float(current.max()),3),
                old_m=round(base[3]-base[2],3),new_m=round(line['b']-line['a'],3),stop_group=975,
                kakao='https://map.kakao.com/link/roadview/%.7f,%.7f'%coords(177.17,413.43),
                note='June 2026 Roadview review. NGII A2 anchors the west end. A model offset from B2 centre markings continues the lane across gaps. The door locations beside the two registered stops and island dimensions are estimates. Residuals use withheld samples from the same A2 export on the indicated interval only.',
                sources={f.name:digest(f)for f in (checks,metro/'Field/Bus.bin',metro/'transit.bin',metro/'services.txt')})
    output.mkdir(exist_ok=True,parents=True)
    (output/'Jongno buses.json').write_text(json.dumps(record,ensure_ascii=False,indent=2)+'\n')
    with (output/'MetroJongnoData.inl').open('w')as f:
        f.write('// Generated by Tools/pilot_jongno.py. Heights use the existing surface.\n')
        f.write('struct Service {int index,route,number,sequence,profile;};\ninline constexpr Service services[]={\n')
        for row in selected:f.write(' {%d,%d,%d,%d,%d},\n'%tuple(row[q]for q in ('leg','route','number','sequence','profile')))
        f.write('};\nstruct Station {double x,y,to;};\ninline constexpr Station pathPoints[]={\n')
        pcount=scount=0
        for p in profiles:
            p['index']=pcount
            for j in range(p['first'],p['last']+1):
                f.write(' {%.8f,%.8f,%.8f},\n'%(*p['old'][j],p['new'][j,1]))
                pcount+=1
        f.write('};\nstruct Control{double before,after;int group,phase;};\ninline constexpr Control controls[]={\n')
        for p in profiles:
            p['light']=scount
            for control in p['stops']:
                f.write(' {%.8f,%.8f,%d,%d},\n'%control)
                scount+=1
        f.write('};\nstruct Profile{int n,first,last,index,lights,light;double oldA,oldB,a,b;};\ninline constexpr Profile profiles[]={\n')
        for p in profiles:f.write(' {%d,%d,%d,%d,%d,%d,%.8f,%.8f,%.8f,%.8f},\n'%(len(p['old']),p['first'],p['last'],p['index'],len(p['stops']),p['light'],p['source'][1],p['source'][2],p['a'],p['b']))
        f.write('};\nstruct Island{int node;double x,y,ux,uy;};\ninline constexpr Island islands[]={\n')
        for n,q,d,_ in pads.values():f.write(' {%d,%.8f,%.8f,%.8f,%.8f},\n'%(n,*q,*d))
        f.write('};\nstruct Band{double x,axis,north,south;};\ninline constexpr Band bands[]={\n')
        for a0,b0,c0 in zip(gx,gy,opposite):
            if a0<71. or a0>443.:continue
            bus=float(np.interp(a0,guideX,guideY))
            require(1.24<b0-bus<2.16,'insufficient median clearance')
            f.write(' {%.6f,%.6f,%.6f,%.6f},\n'%(a0,bus,b0,c0))
        f.write('};\n')
    print('Matched',len(legs),'services',len(selected),'legs',len(xs),'A2 and',len(gx),'B2. Survey interval max',max(current))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ['root','cache','hd','manifest','output']:p.add_argument('--'+key,type=Path,required=True)
    generate(**vars(p.parse_args()))


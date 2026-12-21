"""Generate the Sinwol–Yeouido continuation after the Samil overlay.

Use a common source node to attach each approach. At Yeouido the national
road links put the underground fork closer to the Kakao directions instruction
than the shorter branch in the base map. Only the two ramps and four main
paths below are added. No intersections are inferred from crossing lines.
"""
import argparse, json, math, struct
from pathlib import Path
import numpy as np
import shapely as g
from connection_build import OPEN, PLAZA, land, opening_mesh, write_surfaces, smooth, unit
from pilot_passages import normals, Inventory
from pilot_samil import subset, meshes
from pilot_rules import graph
from pilot_visitor_lanes import digest, Survey, coords

# Ordered by road direction, never lexicographically by link number.
IDs={
    'east':['11402820'+j for j in ('01','07','06','05','04','03','02')],
    'west':['11402821%02d'%j for j in range(1,8)],
    'yeouiOut':['1180132601','1180132602'], 'yeouiIn':['1180132701','1180132702'],
    'olympicOut':['1180132401'], 'olympicIn':['1180132501']}
APRONS={
    931083421:[(-13,5,215)], 931083422:[(-13,5,216)],
    1413206563:[(-6,5,235)], 1413206564:[(-5,5,211)],
    931082548:[(-5,5,139),(-6,5,170)],
    931082549:[(-6,5,171)], 931082550:[(-6,5,172)]}
PATHS=[
    (40701,[931083421,862460944,1450944243,931083420,1413206563],688434),
    (40701,[931083421,862460944,1450944243,862460946,931082549],224035),
    (192046,[1413206564,931082548,931083419,1450944244,862460945,931083422],41740),
    (224016,[931082550,862460947,1450944244,862460945,931083422],41740)]
# These short approaches are in the graph already. Keep their original IDs.
EXISTING={931083422:[686855,686856,686857],1413206563:[688439,688440],931082549:[688436,688437,688438]}
TUBES={'east':862460944, 'west':862460945, 'yeouiOut':931083420, 'yeouiIn':931083419,
       'olympicOut':862460946,'olympicIn':862460947}
RAMP={931082549,931082550,862460946,862460947}
SPEED={862460944:80,862460945:80,931083421:60,931083422:50,931083419:60,
       931083420:60,1413206564:50,931082548:60,1413206563:60,862460946:50,
       862460947:50,931082550:50,931082549:50}
def ensure(ok,reason):
    if not ok:raise ValueError(reason)

def official(road_data,tunnels):
    records={}
    for row in (road_data/'roads.jsonl').open(encoding='utf-8'):
        if '신월여의지하도로' not in row:continue
        i,tag,hexstr=json.loads(row)
        ensure(tag[0] not in records,'Duplicate national road identifier')
        records[tag[0]]=(tag,g.from_wkb(hexstr))
    lines={};details={}
    for piece,ids in IDs.items():
        pts=[]
        for key in ids:
            h,line=records[key]
            ensure(h[1]==(1 if piece.startswith('olympic') else 2) and h[4]=='002','Check national lane counts and level')
            ensure(h[3]==(60 if piece.startswith('olympic')else 80),'Check speed change')
            part=list(line.coords)
            if pts:ensure(math.dist(pts[-1],part[0])<.02,'Disconnected national geometry')
            pts.extend(part[int(bool(pts)):])
            details[key]=dict(metres=round(line.length,2),lanes=h[1],limit=h[3],structure=h[4],date=h[-1])
        lines[piece]=np.array(pts)
    joins=[('east',-1,'yeouiOut',0),('east',-1,'olympicOut',0),
           ('west',0,'yeouiIn',-1),('west',0,'olympicIn',-1)]
    for a,i,b,j in joins:
        ensure(math.dist(lines[a][i],lines[b][j])<.02,'Recheck split node')
    inv=[t for t in Inventory(tunnels).records if t['name'].startswith('신월여의지하도로(')]
    ensure(len(inv)==2 and all(t['lanes']==2 and t['total_width_m']==6.5 for t in inv),'Check tunnel inventory')
    return lines,details,inv

def survey_joins(cache,n,l):
    keys={w for i,chain,j in PATHS for w in chain+[int(l['way'][i]),int(l['way'][j])]}
    tags=subset(cache/'ways.jsonl',keys)
    refs={w:v[0] for w,v in subset(cache/'refs.jsonl',keys).items()}
    for rid,rule,members,*_ in json.loads((cache/'tags.json').read_bytes())['turns']:
        if any(kind=='w' and k in keys for role,kind,k in members):
            raise ValueError('Reconcile restriction '+str(rid))
    def node(i,end):
        e=l[i];w=int(e['way']);target=n[e[end]]['p']
        hits=[r for r,p in zip(refs[w],tags[w][1])if math.dist(p,target)<.02]
        ensure(len(hits)==1,'Portal moved')
        return hits[0]
    result=[]
    for i,chain,j in PATHS:
        ensure(all(tags[k][0].get('oneway')=='yes' for k in chain),'Recheck traffic direction')
        ensure(node(i,'b')==refs[chain[0]][0] and node(j,'a')==refs[chain[-1]][-1],'Changed approach')
        for a,b in zip(chain,chain[1:]):
            ensure(refs[a][-1]==refs[b][0],'Source ways no longer joined')
        result.append(dict(incoming=i,source_ways=chain,outgoing=j,
                           joins=[node(i,'b')]+[refs[w][-1]for w in chain]))
    actual={k:np.flatnonzero(l['way']==k).tolist() for k in keys}
    for k in set(APRONS)|set(TUBES.values())|{1450944243,1450944244}:
        ensure(actual[k]==EXISTING.get(k,[]),'Check for a duplicate way '+str(k))
    return tags,result

def approach_shapes(tags):
    tiles={};retired=[];xyz={}
    for k,pieces in APRONS.items():
        parts=[]
        for tx,ty,idx in pieces:
            if (tx,ty)not in tiles:tiles[tx,ty]=meshes(f'{tx}_{ty}')
            width,flags,lanes,m=tiles[tx,ty][idx]
            pts=m[:,:2]
            ensure(flags in (8,12) and min(m[:,2])<-999 and len(pts)>1,'Unexpected mesh')
            if parts:ensure(math.dist(parts[-1],pts[0])<.02,'Mesh seam changed')
            parts.extend(pts[int(bool(parts)):])
            retired.append((tx,ty,idx,1,len(pts)-1,*pts[0],*pts[-1],k))
        ensure(g.hausdorff_distance(g.LineString(parts),g.LineString(tags[k][1]))<.02,'Mesh mismatch')
        xyz[k]=np.array(parts)
    return xyz,retired

def sampled(pts,step=5.5):
    return np.asarray(g.segmentize(g.LineString(pts),step).coords)

def blend(t):
    t=np.clip(t,0.,1.)
    return (3.-2.*t)*t*t


def bend(raw,a,b,ta,tb):
    """Keep the measured curve with a smooth, short tie to each game opening."""
    v=raw.copy()
    d=smooth(v)
    for end,point,axis in [(0,a,ta),(-1,b,tb)]:
        local=d if end==0 else d[-1]-d
        r=max(100.,min(220.,5.*math.dist(v[end],point)))
        # Some recorded motorway links include the first part of the open cut.
        # Trim at the physical portal before blending over the landing.
        v+=np.outer(1.-blend(local/r),point-v[end])
    # Cubic Hermite interpolation following the measured endpoint headings.
    # Resample by chainage to avoid a near-duplicate source vertex producing a kink.
    take=np.r_[True,np.diff(smooth(v))>2.]
    if not take[-1]:take[-2]=False;take[-1]=True
    v=v[take]
    d=smooth(v)
    direction=unit(np.diff(v,axis=0))
    tangents=unit(np.vstack([ta,direction[:-1]+direction[1:],tb]))
    length=d[-1]
    distance=np.linspace(0.,length,math.ceil(length/5.75)+1)
    j=np.minimum(d.searchsorted(distance,side='right')-1,len(v)-2)
    h=(d[j+1]-d[j])[:,None]
    t=(distance[:,None]-d[j,None])/h
    q=v[j]+blend(t)*(v[j+1]-v[j])+t*(1.-t)*h*((1.-t)*tangents[j]-t*tangents[j+1])
    return q

def river_fork(lines,xyz):
    # Both bores lead to the same official split. The intersection of
    # the two westbound approach centrelines farther east has no shared
    # node and needs a vertical separation.
    start=lines['east'][-1]
    finish=lines['west'][0]
    eb=unit(lines['east'][-1]-lines['east'][-2])
    wb=unit(lines['west'][1]-lines['west'][0])
    tangent_in=lambda key:unit(xyz[key][-1]-xyz[key][-2])
    tangent_out=lambda key:unit(xyz[key][1]-xyz[key][0])
    raw=lines['olympicOut']
    ramp_exit=xyz[931082549][0]
    projected=g.LineString(raw).project(g.Point(ramp_exit))
    from shapely.ops import substring
    cut=np.array(substring(g.LineString(raw),0,projected).coords)
    shapes={
        'east':bend(lines['east'],xyz[931083421][-1],start,tangent_in(931083421),eb),
        'west':bend(lines['west'],finish,xyz[931083422][0],wb,tangent_out(931083422)),
        'yeouiOut':bend(lines['yeouiOut'],start,xyz[1413206563][0],eb,tangent_out(1413206563)),
        'yeouiIn':bend(lines['yeouiIn'],xyz[931082548][-1],finish,tangent_in(931082548),wb),
        'olympicOut':bend(cut,start,ramp_exit,eb,tangent_out(931082549)),
        'olympicIn':bend(lines['olympicIn'],xyz[931082550][-1],finish,tangent_in(931082550),wb)}
    records={}
    for main,side,reverse in [('yeouiOut','olympicOut',False),('yeouiIn','olympicIn',True)]:
        m=shapes[main];r=shapes[side]
        if reverse:m=m[::-1];r=r[::-1]
        direction=normals(m)*(-1 if reverse else 1)
        # Interpolate common radial sections at the fork. The outer
        # wall of the chamber follows the diverging lane until the two
        # shoulders separate. Do not put a concrete wall across either exit.
        along=smooth(m);rline=g.LineString(r)
        delta=g.distance(g.points(m),rline)
        clearance=6.435
        split=int(np.argmax(delta>clearance))
        ensure(4<=split<=40,'Check mouth width')
        length=along[split]
        proposed=np.clip(along[:split+1]/length,0.,1.)
        gap=clearance*proposed
        pos=m[:split+1]+direction[:split+1]*gap[:,None]
        past=rline.project(g.Point(pos[-1]))
        j=np.searchsorted(smooth(r),past+2.)
        # Round sub-metre mismatch where separated sections begin.
        adjust=pos[-1]-np.asarray(rline.interpolate(past).coords[0])
        after=r[j:]+np.outer(1.-blend((smooth(r)[j:]-past)/45.),adjust)
        final=np.vstack([pos,after])
        shapes[side]=final[::-1] if reverse else final
        records[side]=dict(pair=main,reverse=reverse,split=split,shoulder_gap=gap.tolist(),
                           chamber_m=round(length,2))
    return shapes,records

def profile_at(t,x,z,slope):
    t=np.clip(t,0.,x[-1])
    i=np.minimum(np.asarray(x).searchsorted(t,side='right')-1,len(x)-2)
    x,z,slope=map(np.asarray,(x,z,slope))
    h=x[i+1]-x[i];a=(t-x[i])/h
    return z[i]+blend(a)*(z[i+1]-z[i])+a*(1-a)*h*((1-a)*slope[i]-a*slope[i+1])

def profiles(xyz,tubes,mouths,n,l):
    # Level choices are modelling estimates. The civil-road register gives
    # plan geometry and lane counts. It does not include tunnel track Z.
    # Leave at least 4.8 m of terrain above the driving surface at a portal.
    grade={}
    lips={'east':(0,931083421),'west':(-1,931083422),'yeouiOut':(-1,1413206563),
          'yeouiIn':(0,931082548),'olympicOut':(-1,931082549),'olympicIn':(0,931082550)}
    cap={}
    for name,q in tubes.items():
        edge=2.405 if name.startswith('olympic')else 4.03
        axis=normals(q)
        cap[name]=np.min([land(q+axis*r)for r in (-edge,0.,edge)],axis=0)
    levels={}
    for name,(i,way)in lips.items():
        q=tubes[name]
        length=smooth(q);d=length if i==0 else length[-1]-length
        levels[way]=float(np.min(cap[name][d<150]+np.minimum(d[d<150]*.022,3.3)))-5.04
    # Limit disturbances where a new cut runs alongside an existing road.
    ramps={way:sampled(shape,4.)for way,shape in xyz.items()}
    for k,ids in EXISTING.items():
        q=ramps[k];d=smooth(q);original=smooth(xyz[k])
        v=[int(l['a'][ids[0]])]+[int(l['b'][ix]) for ix in ids]
        ensure(np.max(np.abs(n['p'][v]-xyz[k]))<.03,'Check existing ramp anchors')
        z=list(map(float,n['z'][v]));z[0]=levels[k]
        if k==931083422:
            z[1]=float(z[0]+(z[2]-z[0])*original[1]/original[2])
        elif k==1413206563:z[1]=float(z[0]+(z[2]-z[0])*original[1]/original[2])
        elif k==931082549:z[1]=float(min(z[1],z[2])-1.24)
        grade[k]=np.interp(d,original,z)
    for k,entry,flat in [(931083421,19462,43.),(931082550,109883,48.)]:
        q=ramps[k];d=smooth(q);g0=float(n['z'][entry])
        start=land(q);start[0]=g0
        seam=float(np.interp(flat,d,start))
        rate=(levels[k]-seam)/(d[-1]-flat-8.)
        down=profile_at(np.maximum(0.,d-flat),[0.,16.,d[-1]-flat],[seam,seam+rate*8.,levels[k]],[0.,rate,rate])
        grade[k]=np.where(d<flat,start,down)
    # The north approach remains flush with the five-lane surface through the painted nose.
    grade[1413206564]=land(ramps[1413206564])
    grade[1413206564][0]=n['z'][94588]
    d=smooth(ramps[931082548])
    z0=grade[1413206564][-1]
    rate=(levels[931082548]-z0)/(d[-1]-9.)
    grade[931082548]=profile_at(d,[0.,18.,d[-1]],[z0,z0+rate*9.,levels[931082548]],[0.,rate,rate])
    # Smooth grade transitions. Inside each branch chamber the section
    # has exactly the same normal and road level on both travel paths.
    for name,k,zj in [('east',931083421,-65.),('west',931083422,-65.)]:
        q=tubes[name];d=smooth(q);dist=d if name=='east' else d[-1]-d
        grade[TUBES[name]]=profile_at(dist,[0.,1700.,3760.,d[-1]-1450.,d[-1]],
                  [levels[k],-85.,-89.,-87.,zj],[-.040,-.01,0.,.008,.026])
    for name in ['yeouiOut','yeouiIn','olympicOut','olympicIn']:
        q=tubes[name];d=smooth(q);i,k=lips[name]
        dist=d if i==-1 else d[-1]-d
        if name.startswith('olympic'):
            j=mouths[name]['split'];by=mouths[name]['pair'];rear=mouths[name]['reverse']
            z=grade[TUBES[by]][::-1]if rear else grade[TUBES[by]]
            r=smooth(q[::-1]if rear else q)
            mid=r[j]
            floor=profile_at(r,[0.,mid,r[-1]],[z[0],z[j],levels[k]],[.026,.024,.038])
            floor[:j+1]=z[:j+1]
            grade[TUBES[name]]=floor[::-1]if rear else floor
        else:
            grade[TUBES[name]]=profile_at(dist,[0.,d[-1]*.54,d[-1]],[-65.,-53.6,levels[k]],[.026,.014,.036])
    allq={**ramps,**{TUBES[k]:v for k,v in tubes.items()}}
    info={k:dict(way=k,q=pts,normal=normals(pts),z=grade[k],d=smooth(pts),
                 kind=OPEN if k in ramps else PLAZA,edge=2.405 if k in RAMP else 4.03,
                 width=3.2 if k==931082549 else 6.4 if k in EXISTING else 3.25 if k in RAMP else 6.5,
                 one=True,lanes=1 if k in RAMP else 2,limit=SPEED[k],facility='')for k,pts in allq.items()}
    for nm,(i,k) in lips.items():
        a=info[k];b=info[TUBES[nm]]
        back=-1 if i==0 else 0
        ensure(math.dist(a['q'][back],b['q'][i])<.01 and abs(a['z'][back]-b['z'][i])<.01,'Level seam')
        ensure(a['normal'][back]@b['normal'][i]>.98,'Portal tangent')
        a['normal'][back]=b['normal'][i]=unit(a['normal'][back]+b['normal'][i])
    for a,b in [(1413206564,931082548),(862460944,931083420),(931083419,862460945)]:
        ensure(math.dist(info[a]['q'][-1],info[b]['q'][0])<.01,'Section seam')
        info[a]['normal'][-1]=info[b]['normal'][0]=unit(info[a]['normal'][-1]+info[b]['normal'][0])
    for name,mouth in mouths.items():
        j=mouth['split'];k=TUBES[name];primary=TUBES[mouth['pair']]
        sl=slice(-1,-j-2,-1)if mouth['reverse']else slice(0,j+1)
        info[k]['normal'][sl]=info[primary]['normal'][sl]
    return info,cap

def inspect(info,raw,mouths,cap,survey):
    metrics=[]
    for k,v in info.items():
        q,d,h=v['q'],v['d'],v['z']
        grade=np.max(np.abs(np.diff(h)/np.diff(d)))
        ensure(grade<.063 and .16<np.min(np.diff(d))<=np.max(np.diff(d))<7.,'Bad station or grade')
        ensure(len(q)<=2000,'Station budget')
        item=dict(way=k,length_m=round(float(d[-1]),3),start_m=round(float(h[0]),3),
                  end_m=round(float(h[-1]),3),limit_kmh=int(v['limit']),lanes=v['lanes'],
                  width_m=v['width'],grade_max=round(float(grade),5),stations=len(q))
        if k in APRONS:
            same,_=survey.check(.5*(q[1:]+q[:-1]),unit(np.diff(q,axis=0)))
            item.update(level='approach',surveyed_2d_6m=int((same<=6).sum()),samples=len(same))
        else:
            key=next(key for key,way in TUBES.items()if way==k)
            below=cap[key]-h
            dev=g.distance(g.points(q),g.LineString(raw[key]))
            item.update(level='tunnel',group=key,min_cover_m=round(float(min(below)),3),
                        max_depth_m=round(float(max(below)),3),
                        offset_p95_m=round(float(np.percentile(dev,95)),3),
                        offset_max_m=round(float(max(dev)),3))
            ensure(min(below)>4.80 and max(dev)<17.,'Review cover or alignment '+str(item))
        metrics.append(item)
    # The inbound Olympic ramp crosses the Yeoui drive without
    # connecting. Check the whole road width along their closest parts.
    a,b=[info[TUBES[q]] for q in ('olympicIn','yeouiIn')]
    x,y=[g.LineString(q['q'])for q in (a,b)]
    crosses=[p for p in g.get_parts(x.intersection(y))if p.geom_type=='Point' and x.project(p)<x.length-50.]
    ensure(len(crosses)==1,'Check crossing count')
    p=crosses[0]
    elev=lambda q,t:np.interp(t,q['d'],q['z'])
    height=float(elev(a,x.project(p))-elev(b,y.project(p)))
    s=np.arange(max(0.,x.project(p)-120.),x.project(p)+120.,.5)
    pts=g.line_interpolate_point(x,s)
    within=g.distance(pts,y)<(a['edge']+b['edge']+.35)
    vertical=elev(a,s)-elev(b,g.line_locate_point(y,pts))
    ensure(np.min(vertical[within])>5.5 and height>7.,'Recheck vertical clearance')
    return metrics,dict(east=round(p.x,3),south=round(p.y,3),modelled_separation_m=round(height,3),
                        minimum_across_width_m=round(float(min(vertical[within])),3))

def encode(info,n,l,source,tags,expanded):
    N,M=len(n),len(l)
    vertices=[];edges=[];pin={};keep=[]
    def point(xy,z):
        idx=N+len(vertices)
        vertices.append((*xy,z))
        return idx
    for way,ids in EXISTING.items():
        q=info[way];idx=[int(l[ids[0]]['a'])]+[int(l[j]['b'])for j in ids]
        for t,node in enumerate(idx):
            src=n['p'][node]
            j=np.argmin(np.linalg.norm(q['q']-src,axis=1))
            ensure(math.dist(src,q['q'][j])<.02,'Unmatched landing')
            z=float(np.float32(q['z'][j]))
            if t+1<len(idx):
                exits=set(np.flatnonzero((l['a']==node)|(l['b']==node)))
                ensure(exits<=set(ids) and n['signal'][node]<0,'External road on cut')
                keep.append((ids[t],node,idx[t+1],way,float(n['z'][node]),z,SPEED[way]))
                n['z'][node]=z
                l['flags'][ids[t]]|=64
                l['speed'][ids[t]]=SPEED[way]/3.6
            else:ensure(abs(n['z'][node]-z)<.025,'Displaced landing')
    def add(origin,end,parts):
        if isinstance(origin,str):origin=pin[origin]
        at=origin
        for part,k in enumerate(parts):
            v=info[k]
            source_p=n['p'][at]if at<N else vertices[at-N][:2]
            source_h=n['z'][at]if at<N else vertices[at-N][2]
            ensure(math.dist(v['q'][0],source_p)<.025 and abs(v['z'][0]-source_h)<.025,'Entry changed')
            for j in range(1,len(v['q'])):
                p=v['q'][j];z=v['z'][j]
                terminal=part+1==len(parts)and j+1==len(v['q'])
                if terminal and isinstance(end,int):dest=end
                elif terminal and end in pin:dest=pin[end]
                else:
                    dest=point(p,z)
                    if terminal:pin[end]=dest
                if terminal:
                    cp=n['p'][dest]if dest<N else vertices[dest-N][:2]
                    ch=n['z'][dest]if dest<N else vertices[dest-N][2]
                    ensure(math.dist(cp,p)<.025 and abs(ch-z)<.025,'Exit changed')
                flags=64|(24 if k in RAMP else 28)|(0 if k in APRONS else 32)
                edges.append((at,dest,k,v['width'],v['limit']/3.6,flags,v['lanes']))
                at=dest
    add(19462,'fork',[931083421,862460944])
    add('fork',345406,[931083420])
    add('fork',345403,[862460946])
    add(94588,'merge',[1413206564,931082548,931083419])
    add('merge',343888,[862460945])
    add(109883,'merge',[931082550,862460947])
    edges.sort(key=lambda e:e[0])
    ensure(len(edges)==len(vertices)+4,'Check branch count')
    extra=np.empty(len(vertices),dtype=n.dtype)
    buf=bytearray(struct.pack('<5i',0x3158504c,N,M,len(vertices),len(edges)))
    for j,v in enumerate(vertices):
        buf.extend(struct.pack('<fff',*v))
        extra[j]=(np.float32(v[:2]),np.float32(v[2]),-1)
    for a,b,way,width,speed,flags,lanes in edges:
        # Feeders use a bounded speed field. Restore the posted motorway
        # limit only on the two reviewed covered motorway ways in C++.
        buf.extend(struct.pack('<iiffiiQ',a,b,width,min(20.,speed),flags,lanes,way))
    touched={}
    for key in info:
        group=[j+M for j,e in enumerate(edges)if e[2]==key]
        if group:
            intervals=[]
            for link_id in group:
                if intervals and intervals[-1][1]+1==link_id:
                    intervals[-1][1]=link_id
                else:
                    intervals.append([link_id,link_id])
            touched[key]=intervals
    before=json.loads((source/'matched.json').read_bytes())
    for k in info:
        tag=tags[k][0].copy()
        if k in RAMP:
            tag.setdefault('name','신월여의지하도로')
        before[str(k)]=tag
    expanded.mkdir(parents=True,exist_ok=True)
    with (expanded/'graph.bin').open('wb')as f:
        f.write(struct.pack('<ii',N+len(vertices),M+len(edges)))
        for a in (n,extra,l,np.asarray(edges,dtype=l.dtype)):a.tofile(f)
    (expanded/'matched.json').write_text(json.dumps(before,ensure_ascii=False,separators=(',',':')))
    return buf,keep,dict(nodes=N,edges=M,added_nodes=len(vertices),added_edges=len(edges),
                  inclusive_edge_ranges=touched,changes=keep,**pin)

def generate(cache,source,official_dir,tunnel_file,hd,manifest,output,expanded):
    ensure(expanded.resolve()not in (cache.resolve(),source.resolve()),'Keep source caches isolated')
    output.mkdir(parents=True,exist_ok=True)
    n,l=graph(source)
    n=n.copy();l=l.copy()
    tags,joins=survey_joins(cache,n,l)
    lines,national,inventory=official(official_dir,tunnel_file)
    xyz,retired=approach_shapes(tags)
    tubes,mouths=river_fork(lines,xyz)
    info,cap=profiles(xyz,tubes,mouths,n,l)
    records,crossing=inspect(info,lines,mouths,cap,Survey(hd,manifest))
    cells,holes=opening_mesh(list(info.values()))
    packet=write_surfaces(list(info.values()),retired,cells)
    network,old,ids=encode(info,n,l,source,tags,expanded)
    by={f['way']:f['length_m'] for f in records}
    routes=[]
    for (k,v) in [('east',[862460944,931083420]),('west',[931083419,862460945]),
                  ('olympic_to_sinwol',[862460947,862460945]),('sinwol_to_olympic',[862460944,862460946])]:
        routes.append(dict(name=k,covered_m=round(sum(by[i]for i in v),3),parts=v))
    report=dict(source_graph=digest(source/'graph.bin'),expanded_sha256=digest(expanded/'graph.bin'),
        national_sha256=digest(official_dir/'roads.jsonl'),inventory_sha256=digest(tunnel_file),
        covered_routes=routes,official=national,registered=inventory,approach_nodes=joins,
        crossing=crossing,segments=records,mesh_spans=retired,graph=ids,terrain_cut_m2=round(holes.area,2),
        chambers={k:{i:v for i,v in r.items()if i!='shoulder_gap'}for k,r in mouths.items()},
        sources=['https://news.seoul.go.kr/safe/archives/506675',
            'https://www.sisul.or.kr/open_content/skydome/bbs/bbsMsgDetail.do?bcd=faq&msg_seq=528',
            'https://www.data.go.kr/data/15081955/fileData.do','https://www.its.go.kr/nodelink/nodelinkRef',
            'https://www.openstreetmap.org/copyright',
            'https://map.kakao.com/link/roadview/37.5262278,126.8396521',
            'https://map.kakao.com/link/roadview/37.5230658,126.9198303',
            'https://map.kakao.com/link/roadview/37.5251588,126.9059345'],
        limits='Mapped ramp openings, source node IDs and directional ITS links. Profiles, tapers, shoulder widths, materials, lighting and fittings are estimates. The posted limits on individual ramps can differ from national link metadata. The game uses conservative limits on the approaches. Kakao Roadview is a visual cross-check. Sign placement and messages are illustrative. The annual inventory and the civil route use different endpoints. The 6 m NGII test describes plan proximity on approaches only.')
    (output/'Sinwol.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    with (output/'MetroSinwolData.inl').open('w')as f:
        f.write('// Generated with Tools/pilot_sinwol.py. Map and level IDs follow the Samil supplement.\nnamespace SeoulSinwol {\n')
        f.write('inline constexpr int base=%d,first=%d,points=%d,count=%d,forkNode=%d,mergeNode=%d;\n'%tuple(ids[i]for i in ['nodes','edges','added_nodes','added_edges','fork','merge']))
        f.write('struct Tie {int edge,from,to;uint64_t way;double original,z;int limit;};\ninline constexpr Tie ties[]={\n')
        for row in old:f.write(' {%d,%d,%d,%d,%.9f,%.9f,%d},\n'%row)
        f.write('};\n')
        for var,raw in [('roadData',packet),('linkData',network)]:
            f.write('inline constexpr uint8_t '+var+'[]={\n')
            for j in range(0,len(raw),36):f.write(' '+','.join(map(str,raw[j:j+36]))+',\n')
            f.write('};\n')
        for k,v in mouths.items():
            f.write('inline constexpr double '+k+'Gap[]={'+','.join('%.7f'%e for e in v['shoulder_gap'])+'};\n')
        f.write('}\n')
    print('Sinwol',ids['added_edges'],'links,',len(records),'strips,',crossing,
          'coverage',[(x['name'],x['covered_m'])for x in routes])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('cache','source','official','tunnels','hd','manifest','output','expanded'):
        p.add_argument('--'+k,required=True,type=Path)
    a=p.parse_args()
    generate(a.cache,a.source,a.official,a.tunnels,a.hd,a.manifest,a.output,a.expanded)

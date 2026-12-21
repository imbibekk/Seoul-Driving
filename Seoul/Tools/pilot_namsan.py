"""Noksapyeong-daero through Namsan 3 and the Itaewon underpass.

Only connect original end nodes shared by the open road and the passage.
Retain the surface street graph, the national directions, and the tile
intervals replaced by each graded approach. No map tiles or panoramas.
"""
import argparse
import json
import math
import struct
from pathlib import Path

import numpy as np
import shapely as g

from connection_build import DB, OPEN, BORE, land, unit, smooth, sample_xy, opening_mesh, write_surfaces
from pilot_passages import Inventory, normals
from pilot_rules import graph, classify, EXCLUDED, UNCERTAIN
from pilot_samil import subset, meshes
from pilot_seoripul import need
from pilot_sinwol import profile_at
from pilot_visitor_lanes import Survey, digest

S, N, I = 37930783, 379943301, 229955888
# North approach, south approach, and underpass, in travel order.
SOUTH = [383097721,468186050,383097718,468186051,383097717,S,379943272]
NORTH = [379943273,N,383097715,468186048,383097716,379943280,468186049]
UNDER = [516163752,I,229955889]
CHAINS = [SOUTH,NORTH,UNDER]
BEGIN = [144829,196758,148456]
END = [346253,144847,197365]
# Unchanged graph links whose existing road grade is to be replaced.
# Each row runs between *two consecutive vertices* in the rendered mesh.
GRADES = {
    379943272:[689356,689357,689358,689359,689360,691832,691833],
    383097715:[689350],468186048:[689351,689120,689121],
    383097716:[689119],379943280:[689117],468186049:[689118],
    516163752:[298135,299208,299210,299212,299214],
    229955889:[298157,298159,396544],
}
BACK = {516163752:[299207,299209,299211,299213,299215],229955889:[298158,396543,396545]}
# Tile indices, rendered way ordinal, first and last original segment (inclusive).
CUT = {
    383097721:[(0,1,129,1,2)],468186050:[(0,1,160,1,1)],383097718:[(0,1,126,1,1)],
    468186051:[(0,1,161,1,2),(0,2,102,1,1)],383097717:[(0,2,38,1,1)],
    379943272:[(0,3,61,1,4),(1,3,60,1,3)],
    379943273:[(1,3,61,4,10)],
    383097715:[(0,2,37,1,1)],468186048:[(0,2,101,1,1),(0,1,158,1,2)],
    383097716:[(0,1,125,1,1)],379943280:[(0,1,110,1,1)],468186049:[(0,1,159,1,1)],
    516163752:[(0,4,122,1,5)],229955889:[(0,4,14,1,1),(1,4,40,1,2)],
}
ITS = {
    S:['1010021200','1020021102','1020021104','1020021105'],
    N:['1020021202','1020021203','1020021204','1010021100'],
    I:['1020040300','1020040400'],
}
KMH=50

def read(cache,n,e):
    keys=set(sum(CHAINS,[]))
    ways=subset(cache/'ways.jsonl',keys)
    refs={k:v[0] for k,v in subset(cache/'refs.jsonl',keys).items()}
    controls={}
    retired=[]
    tile={}
    data=json.loads((cache/'tags.json').read_bytes())
    for rel in data['turns']:
        need(not any(t=='w' and w in keys for _,t,w in rel[2]),'Review connecting turn '+str(rel))
    # This toll island was marked motor_vehicle=no. Both neighbouring
    # through lanes are in service in the Seoul facilities guide and in
    # the June images. Keep it as a solid island between the two lanes.
    observed={str(node):row for node,row in data['barriers'].items() if keys.intersection(row[-1])}
    need(observed=={'3832844750':[[535.141,1934.23],'toll_booth','no',[383097718,468186050]]},
         'Recheck toll island and access before rebuilding')
    for chain,start,stop in zip(CHAINS,BEGIN,END):
        for j,k in enumerate(chain):
            tag,p=ways[k]
            need(tag.get('name') in ['소공로','녹사평대로'] and tag['highway']=='primary' and
                 not classify(tag)&(UNCERTAIN|EXCLUDED),'Review access '+str(k))
            need(len(p)==len(refs[k]) and (tag.get('oneway')=='yes')==(chain!=UNDER) and
                 (tag.get('tunnel')=='yes')==(k in ITS),'Check passage type')
            if j:
                prev=chain[j-1]
                need(refs[prev][-1]==refs[k][0] and math.dist(ways[prev][1][-1],p[0])<.003,'Changed road join')
            if k in ITS:
                need(not np.any(e['way']==k),'Tunnel already present')
                controls[k]=np.array(p,dtype=float)
                continue
            pts=[]
            for x,y,road,first,last in CUT[k]:
                if (x,y) not in tile:
                    tile[x,y]=meshes(f'{x}_{y}')
                width,flags,lanes,mesh=tile[x,y][road]
                q=mesh[first-1:last+1,:2]
                need(flags==(4 if chain==UNDER else 12) and len(q)==last-first+2,'Changed ramp mesh')
                if pts:
                    need(math.dist(pts[-1],q[0])<.003,'Disjoint tiles')
                    pts.pop()
                pts.extend(q)
                retired.append((x,y,road,first,last,*q[0],*q[-1],k))
            pts=np.array(pts)
            # Some original ways are clipped by a tile seam or a junction.
            # Compare the whole selected range, including those extra points.
            line=g.LineString(p)
            need(np.max(g.distance(line,g.points(pts)))<.035,'Changed street shape '+str(k))
            if k in GRADES:
                need(len(pts)-1==len(GRADES[k]),'Ramp topology changed')
                for rev,ids in enumerate([GRADES[k],BACK.get(k,[])]):
                    for i,arc in enumerate(ids):
                        edge=e[arc]
                        xy=n['p'][[edge['a'],edge['b']]]
                        need(edge['way']==k and edge['flags'] in (12,20,28) and
                             np.max(np.abs(xy-pts[i:i+2][::-1 if rev else 1]))<.023,'Stale link '+str(arc))
            elif k!=379943273:
                need(not np.any(e['way']==k),'Approach already connected')
            controls[k]=pts
        need(math.dist(controls[chain[0]][0],n['p'][start])<.021 and
             math.dist(controls[chain[-1]][-1],n['p'][stop])<.021,'Attachment moved')
        for a,b in zip(chain,chain[1:]):
            need(math.dist(controls[a][-1],controls[b][0])<.021,'Road vertex gap')
            controls[a][-1]=controls[b][0]
    return ways,controls,retired

def evidence(official,tunnels,controls):
    inv=[r for r in Inventory(tunnels).records if r['name'] in ['남산3호터널','이태원지하차도']]
    need({(r['name'],r['length_m'],r['lanes']) for r in inv}==
         {('남산3호터널',1280.,2),('이태원지하차도',150.,4)},'Review road facility register')
    ids=set(sum(ITS.values(),[]))
    parts={}
    for raw in (official/'roads.jsonl').open(encoding='utf-8'):
        if '녹사평대로' not in raw:continue
        _,tag,wkb=json.loads(raw)
        if tag[0] in ids:
            need(tag[0] not in parts and tag[1:4]==[2,'녹사평대로',KMH],'Changed ITS direction')
            parts[tag[0]]=tag,g.from_wkb(wkb)
    need(parts.keys()==ids,'Missing national street')
    audit=[]
    for k in (S,N,I):
        for rev,keys in enumerate(([ITS[k]] if k!=I else [[v] for v in ITS[I]])):
            pts=[]
            for v in keys:
                tag,line=parts[v]
                need(tag[4]==('002' if k==I else '004'),'Road category mismatch')
                if pts:need(math.dist(pts[-1],line.coords[0])<.02,'National join changed')
                pts.extend(list(line.coords)[int(bool(pts)):])
            q=sample_xy(controls[k][::-1 if rev else 1],2.)
            if k==I:q+=3.4*normals(q)
            national=g.LineString(pts)
            direct=unit(np.subtract(pts[-1],pts[0]))
            a,b=(national.project(g.Point(v)) for v in q[[0,-1]])
            chord=np.subtract(national.interpolate(b).coords[0],national.interpolate(a).coords[0])
            need(b-a>.90*smooth(q)[-1] and unit(q[-1]-q[0])@unit(chord)>.982,'Direction mismatch')
            # Inventory stop points and mapped mouths can differ. Measure the
            # shared length only, and also report the offset at the endpoints.
            inside=(q-pts[0])@direct>=0
            inside&=(q-pts[-1])@direct<=0
            delta=g.distance(g.points(q),national)
            need(inside.mean()>.94 and np.max(delta[inside])<13.2,'Review national alignment '+str(k))
            audit.append(dict(way=k,links=keys,kmh=KMH,lanes=2,reference_m=round(national.length,2),
                    at_start_end_m=delta[[0,-1]].round(2).tolist(),checked=int(inside.sum()),samples=len(q),
                    mean_offset_m=round(float(delta[inside].mean()),3),max_offset_m=round(float(max(delta[inside])),3),
                    dates=sorted(set(parts[i][0][-1] for i in keys))))
    return inv,audit

def construct(n,controls,survey):
    spans=[]
    expanded={}
    reports=[]
    # Local game elevations in metres. Match the untouched street at each
    # end. Neither the registry nor ITS gives a measured longitudinal grade.
    for chain,start,stop in zip(CHAINS,BEGIN,END):
        parts=[]
        for k in chain:
            p=controls[k]
            if k in GRADES:
                points=[p[0]]
                cuts=[0]
                for a,b in zip(p,p[1:]):
                    steps=math.ceil(math.dist(a,b)/3.1)
                    points.extend(np.linspace(a,b,steps+1)[1:])
                    cuts.append(len(points)-1)
                q=np.array(points)
                expanded[k]=cuts
            else:
                q=sample_xy(p,2.95)
            d=smooth(q)
            lanes=4 if chain==UNDER else 2
            # Two central through lanes in each direction. The booths
            # sit on the islands between them.
            width=13.8 if chain==UNDER else 7.52 if k in (383097721,468186050,383097718,
                               468186051,468186048,383097716,379943280) else 7.0
            outer=7.65 if chain==UNDER else 4.6
            if k in (383097721,468186050,383097718,468186051,468186048,383097716,379943280):outer=9.35
            section=dict(way=k,kind=BORE if k in ITS else OPEN,one=chain!=UNDER,lanes=lanes,
                         facility='',limit=30 if k in (468186050,383097718,379943280,383097716) else KMH,width=width,edge=outer,q=q,d=d,normal=normals(q))
            parts.append(section)
        for a,b in zip(parts,parts[1:]):
            a['normal'][-1]=b['normal'][0]=unit(a['normal'][-1]+b['normal'][0])
        heights=[float(n['z'][start]),float(n['z'][stop])]
        distances=np.r_[0.,np.cumsum([s['d'][-1] for s in parts])]
        if chain==SOUTH:
            x=distances[[0,2,3,5,6,7]]
            z=[heights[0],21.4,21.8,22.83,19.45,heights[1]]
            m=[.079,.026,.014,.0,-.004,-.051]
        elif chain==NORTH:
            x=distances[[0,1,2,4,5,6,7]]
            z=[heights[0],19.48,22.83,21.82,21.4,20.98,heights[1]]
            m=[.043,.003,.0,-.018,-.012,-.018,-.045]
        else:
            x=distances
            z=[heights[0],-5.02,-3.24,heights[1]]
            m=[.003,-.004,.017,.001]
        for i,section in enumerate(parts):
            k=section['way']
            q,t,normal=section['q'],section['d'],section['normal']
            h=section['z']=profile_at(t+distances[i],x,z,m)
            slope=float(np.max(np.abs(np.diff(h)/np.diff(t))))
            need(slope<.089,'Infeasible slope '+str(k))
            cover=min(float(np.min(land(q+normal*f)-h))for f in np.linspace(-section['edge'],section['edge'],7))
            if k in ITS:need(cover>6.3,'Insufficient cover '+str(k))
            tangent=np.column_stack((normal[:,1],-normal[:,0]))
            stats=[]
            for u in range(section['lanes']):
                delta=section['width']*((u+.5)/section['lanes']-.5)
                sign=1 if section['one'] or delta>=0 else -1
                errors,_=survey.check(q+normal*delta,tangent*sign)
                stats.append(dict(offset_m=round(delta,3),total=len(q),within6=int(np.sum(errors<=6.))))
            deviation=g.distance(g.LineString(controls[k]),g.points(q))
            need(float(max(deviation))<.67,'Off axis')
            reports.append(dict(way=k,start_z=round(float(h[0]),4),end_z=round(float(h[-1]),4),
                       length_m=round(float(t[-1]),3),width_m=section['width'],lanes=section['lanes'],
                       max_grade=round(slope,5),min_cover_m=round(cover,3),a2=stats,
                       max_horizontal_change_m=round(float(max(deviation)),4)))
        spans.extend(parts)
    return spans,expanded,reports

def encode(spans,cuts,n,e,source,expanded,ways):
    N0,M=len(n),len(e)
    rows=[]
    add=[]
    arcs=[]
    moved={}
    inspected=set()
    sections={s['way']:s for s in spans}
    for k,ids in GRADES.items():
        s=sections[k]
        for rev,links in enumerate([ids,BACK.get(k,[])]):
            for j,index in enumerate(links):
                edge=e[index]
                first,last=cuts[k][j:j+2]
                h=s['z'][first:last+1][::-1 if rev else 1]
                a,b=int(edge['a']),int(edge['b'])
                for node,height in [(a,h[0]),(b,h[-1])]:
                    need(abs(n['z'][node]-height)<16.9,'Vertical displacement')
                    need(abs(moved.setdefault(node,height)-height)<.002,'End level conflict')
                edge['flags']|=64
                edge['lanes']=s['lanes']
                edge['width']=s['width']
                if index in (689119,689117):edge['speed']=30/3.6
                steps=len(h)-1
                row=bytearray(struct.pack('<iiiQfffii',index,a,b,k,h[0],h[-1],s['width'],s['lanes'],steps-1))
                for u in range(1,steps):row.extend(struct.pack('<ff',u/steps,h[u]))
                rows.append((index,row))
                inspected.add(index)
    shifted=[k for k,z in moved.items() if abs(n['z'][k]-z)>.022]
    other=set(np.flatnonzero(np.isin(e['a'],shifted)|np.isin(e['b'],shifted)))-inspected
    need(not other and np.all(n['signal'][shifted]<0),'Would move an unrelated road')
    for k,z in moved.items():n['z'][k]=z
    grades=struct.pack('<4I',0x31525750,N0,M,len(rows))+b''.join(row for _,row in sorted(rows))
    # New nodes only within a verified run. A surface crossing is never
    # a graph join. The side streets keep their own IDs and heights.
    joins=[]
    for run,start,stop in [(SOUTH[:-1],BEGIN[0],346248),(NORTH[:2],BEGIN[1],346242),([I],148952,148466)]:
        a=start
        for k in run:
            s=sections[k]
            flags=84+(8 if s['one'] else 0)+(32 if k in ITS else 0)
            if a==start:
                need(math.dist(n['p'][a],s['q'][0])<.023 and abs(n['z'][a]-s['z'][0])<.001,'Bad tie in')
            for j in range(1,len(s['q'])):
                if k==run[-1] and j==len(s['q'])-1:
                    b=stop
                    need(math.dist(n['p'][b],s['q'][j])<.023 and abs(n['z'][b]-s['z'][j])<.001,'Bad tie out')
                else:
                    b=N0+len(add)
                    add.append((np.float32(s['q'][j]),np.float32(s['z'][j]),-1))
                for u,v in ([(a,b)] if s['one'] else [(a,b),(b,a)]):
                    kmh=30 if k in (468186050,383097718) else KMH
                    arcs.append((u,v,k,s['width'],kmh/3.6,flags,s['lanes']))
                a=b
        joins.append([start,stop])
    arcs.sort()
    lanes=np.array(arcs,dtype=e.dtype)
    points=np.array(add,dtype=n.dtype)
    buf=bytearray(struct.pack('<5I',0x3158504c,N0,M,len(points),len(lanes)))
    for node in points:buf.extend(struct.pack('<3f',*node['p'],node['z']))
    for a,b,k,width,speed,flags,count in arcs:buf.extend(struct.pack('<iiffiiQ',a,b,width,speed,flags,count,k))
    expanded.mkdir(parents=True,exist_ok=True)
    with (expanded/'graph.bin').open('wb')as f:
        f.write(struct.pack('<ii',N0+len(points),M+len(lanes)))
        for block in (n,points,e,lanes):block.tofile(f)
    tags=json.loads((source/'matched.json').read_bytes())
    for k in sum(CHAINS,[]):
        if any(a[2]==k for a in arcs):tags[str(k)]=ways[k][0]
    (expanded/'matched.json').write_text(json.dumps(tags,ensure_ascii=False,separators=(',',':')))
    info=dict(nodes=N0,edges=M,added_nodes=len(points),added_edges=len(lanes),joins=joins,
              revised=sorted(inspected),moved=sorted(shifted),gates=[689117,689119])
    return grades,buf,info

def crossings(spans):
    checks=[]
    for s in spans:
        k=s['way']
        if k not in ITS:continue
        axis=g.LineString(s['q'])
        for x,y in sorted(set((int(a//1000),int(b//1000)) for a,b in s['q'])):
            for j,(width,flags,_,path) in enumerate(meshes(f'{x}_{y}')):
                if len(path)<2:continue
                cross=axis.intersection(g.LineString(path[:,:2]))
                for point in g.get_parts(cross):
                    if point.is_empty:continue
                    need(point.geom_type=='Point','Reinspect overlapping geometry')
                    at=axis.project(point)
                    if min(at,axis.length-at)<.07:continue
                    gap=land(np.array(point.coords))[0]-np.interp(at,s['d'],s['z'])
                    need(gap>6.3,'Obstructed surface crossing')
                    checks.append(dict(way=k,tile=f'{x}_{y}',road=j,foot=bool(flags&1),at_m=round(at,3),
                                 gap_to_land_m=round(float(gap),3),flags=flags))
    return checks

def isugyo(n,e,official,survey):
    # The lower span through Isu is discontinuous in the terrain fit.
    # Preserve the merge at 152028, the preceding fork, and the flyover above.
    ids=[304149,304286,304287,304288,304289,304290,304291,304284,*range(304292,304307)]
    edges=e[ids]
    need(np.all(edges['a'][1:]==edges['b'][:-1]) and list(edges['way'])==
         [1028466478]*4+[1028466479]*19,'Changed Isu ramp')
    refs=np.r_[edges['a'][0],edges['b']]
    need(list(refs[[0,7,-1]])==[151949,152028,151904],'Changed merge')
    pivots=np.delete(refs,[0,7,len(refs)-1])
    need(not (set(np.flatnonzero(np.isin(e['a'],pivots)|np.isin(e['b'],pivots)))-set(ids))
         and np.all(n['signal'][pivots]<0),'A joining street would move')
    mesh=meshes('0_8')
    xy=n['p'][refs].astype(float)
    need(np.max(abs(xy-np.vstack([mesh[160][3][2:-1,:2],mesh[161][3][:,:2]])))<.015,'Isu rendering changed')
    z=n['z'][refs].copy()
    station=smooth(xy)
    # Separate from the descending 801468099 ramp before its retaining
    # wall starts. Both are still at the original common grade at the fork.
    knots=[0,2,5,7,len(refs)-1]
    level=profile_at(station,station[knots],[z[0],-22.36,-21.69,z[7],z[-1]],[.091,.066,.007,.029,0.])
    slope=np.diff(level)/np.diff(station)
    need(np.max(abs(level-z))<3 and np.all(slope>=0) and max(slope)<.097,'Check deck')
    upper=[record for record in json.loads((DB.parents[1]/'Reference/Pilot/BridgePairs.json').read_bytes())['pairs']
          if record.get('lower_way')==1028466479 and record.get('upper_way')==218870942]
    need(upper,'No measured overhead crossing')
    evidence=[]
    for row in (official/'roads.jsonl').open(encoding='utf-8'):
        if '동작대로' not in row:continue
        _,tag,hexstr=json.loads(row)
        if tag[0] not in ['1190021800','1190044700']:continue
        line=g.from_wkb(hexstr)
        need(tag[1:5]==[2,'동작대로',60,'001'],'Isu lane evidence changed')
        gap=float(line.distance(g.Point(xy[5])))
        need(gap<6. and line.project(g.Point(xy[6]))>line.project(g.Point(xy[5])),'Isu orientation')
        evidence.append(dict(id=tag[0],gap_m=round(gap,3),lanes=tag[1],date=tag[-1]))
    need(len(evidence)==2,'Missing deck')
    check=[]
    for j in range(4,7):
        a,b=xy[j:j+2]
        q=np.linspace(a,b,41)
        norm=normals(q)
        for shift in [-1.6,1.6]:
            gap,_=survey.check(q+norm*shift,np.repeat(unit(b-a)[None,:],len(q),axis=0))
            check.append(dict(link=ids[j],offset=shift,total=len(q),within6=int(np.sum(gap<=6.))))
    n['z'][refs]=level
    e['lanes'][ids[4:7]]=2
    e['width'][ids[4:7]]=6.4
    return dict(reopened=304290,ids=ids,vertices=refs.tolist(),original_z=z.tolist(),levels=n['z'][refs].tolist(),
        length_m=round(float(station[-1]),3),max_grade=round(float(max(slope)),5),
        restrictions='The previous fit classified one deck link as water. Restore the through movement only on the deck, including the two lanes up to the side merge. Preserve the upper Isu flyover and the grade at the lower merge.',
        official=evidence,overhead=upper,a2=check)

# At the upper end of 녹사평보도육교 the hillside street actually meets
# the deck. The older 50 m relief data smoothed the whole embankment away.
# Bracket the correction between unchanged junctions and raise the short
# service spur at the same junction. All offsets are estimated metres.
def high_street(n,e):
    groups = [(list(range(148433,148445)),[0.,2.74,4.52,5.42,5.56,5.24,5.11,4.67,3.77,2.76,1.54,0.]),
              ([148438]+list(range(148788,148793)),[5.24,5.16,5.09,3.86,2.17,0.])]
    lane=[298099,298101,298102,298103,298104,298105,298107,298108,298109,298110,298111]
    road=meshes('0_4')
    checks=[]
    for (nodes,delta),(idx,start,way) in zip(groups,[(5,3,184441588),(61,0,330306107)]):
        pts=n['p'][nodes]
        need(np.max(abs(pts-road[idx][3][start:start+len(nodes),:2]))<.014,'Changed hillside geometry')
        high=n['z'][nodes]+np.array(delta)
        need(np.max(abs(np.diff(high))/np.linalg.norm(np.diff(pts,axis=0),axis=1))<.092,'High street too steep')
        checks.append([[id,*[round(float(x),4) for x in p],float(d),float(z)] for id,p,d,z in zip(nodes,pts,delta,high)])
        middle=nodes[1:-1]
        linked=np.isin(e['a'],middle)|np.isin(e['b'],middle)
        need(set(e[linked]['way'].tolist())<={184441588,330306107} and np.all(n['signal'][middle]<0),'Unexpected junction')
    for records in checks:
        for node,_,_,_,z in records:n['z'][node]=z
    for j,idx in enumerate(lane):
        edge=e[idx]
        need((edge['a'],edge['b'],edge['way'],edge['lanes'])==(148433+j,148434+j,184441588,3)
             and abs(edge['width']-9.6)<.01,'Changed hill lanes')
    e['width'][lane]=3.84
    e['lanes'][lane]=1
    e['speed'][lane]=30./3.6
    return dict(runs=checks, lane_ids=lane,
                width_m=3.84, limit_kmh=30, raised_landing_m=round(n['z'][148439]+.137,3),
                evidence=['https://map.kakao.com/link/roadview/37.5350402,126.9872915',
                          'https://map.kakao.com/link/roadview/37.5353367,126.9871895',
                          'https://map.kakao.com/link/roadview/37.5348246,126.9874275'],
                method='July 2026 views show one lane, a 30 km/h marking and a level connection with the footbridge. The width and height profile are estimates. Keep the mapped one-way direction and school spur.')

def write_hill(out,hill):
    out.write('struct HillNode{int id;double x,y,lift,height;};\n')
    for name,run in zip(['street','spur'],hill['runs']):
        out.write('inline constexpr HillNode '+name+'[]={\n')
        for row in run:out.write(' {'+','.join(map(str,row))+'},\n')
        out.write('};\n')
    out.write('inline constexpr int hillLanes[]={'+','.join(map(str,hill['lane_ids']))+'};\n')

def cut_geometry(spans):
    """Taper the existing excavation at the four transitions to the plaza.
    Match thirdStrip at every station, including the shared normal. The two
    through lanes and the collision limits remain inside the narrowest cut."""
    def edge(s):
        way = s['way']
        d = s['d']
        if way in (468186051, 379943280):
            d = d[-1] - d
        elif way not in (468186048, 383097721):
            return s['edge']
        length = 19.0 if way == 379943280 else 28.0
        f = np.clip(d / length, 0., 1.)
        return (4.6 + (s['edge'] - 4.6)*f*f*(3. - 2.*f))[:,None]
    tapered = [dict(s,edge=edge(s)) for s in spans]
    for a, b in zip(tapered,tapered[1:]):
        if np.linalg.norm(a['q'][-1]-b['q'][0]) > .02:continue
        need(abs(np.ravel(a['edge'])[-1]-np.ravel(b['edge'])[0])<.001,'Unsealed shoulder')
    return opening_mesh(tapered)

def generate(cache,source,official,tunnels,hd,manifest,output,expanded,walk,access):
    from pilot_access_roads import access_roads
    need(expanded.resolve() not in (source.resolve(),cache.resolve()),'Use a fresh graph folder')
    n,e=graph(source)
    n,e=n.copy(),e.copy()
    ways,controls,retired=read(cache,n,e)
    inv,records=evidence(official,tunnels,controls)
    survey=Survey(hd,manifest)
    deck=isugyo(n,e,official,survey)
    hill=high_street(n,e)
    spans,cuts,reports=construct(n,controls,survey)
    overhead=crossings(spans)
    cells,holes=cut_geometry(spans)
    surface=write_surfaces(spans,retired,cells)
    service=access_roads(n,e,source,walk,access,output)
    grades,links,info=encode(spans,cuts,n,e,source,expanded,ways)
    result=dict(service=service,source_graph=digest(source/'graph.bin'),expanded_sha256=digest(expanded/'graph.bin'),
        inventory_sha256=digest(tunnels),national_sha256=digest(official/'roads.jsonl'),
        name='남산3호터널 · 이태원지하차도',graph=info,isugyo=deck,high_street=hill,official=records,inventory=inv,sections=reports,
        overhead=overhead,retired=retired,cut_area_m2=round(holes.area,2),
        gate=dict(tile='0_1',block=1400,name='남산3호터널요금소',area_m2=382.16,
             south_island_node=3832844750,gate_kmh=30,original_node_motor_vehicle='no'),
        sources=['https://www.sisul.or.kr/open_content/traffic/toll/guide.jsp',
                 'https://map.kakao.com/link/by/car/Start,37.4846557,126.9697688/Exit7,37.5609880,126.9853360',
                 'https://map.kakao.com/link/by/car/Start,37.499352,126.9915973/Exit7,37.5609880,126.9853360',
                 'https://map.kakao.com/link/roadview/37.5002936,126.9846279',
                 'https://map.kakao.com/link/roadview/37.5011290,126.9833358',
                 'https://map.kakao.com/link/roadview/37.5185652,126.9834378',
                 'https://archives.seoul.go.kr/item/2639','https://www.data.go.kr/data/15081955/fileData.do',
                 'https://www.its.go.kr/nodelink/nodelinkRef','https://www.openstreetmap.org/copyright',
                 'https://www.data.go.kr/data/15059912/fileData.do',
                 'https://map.kakao.com/link/by/car/Start,37.4846557,126.9697688/Approach,37.5608692,126.9853574',
                 'https://map.kakao.com/link/by/car/Sogong,37.55844,126.98296/Noksapyeong,37.53800,126.98681',
                 'https://map.kakao.com/link/roadview/37.5571117,126.9831091',
                 'https://map.kakao.com/link/roadview/37.5558990,126.9829731',
                 'https://map.kakao.com/link/roadview/37.5438706,126.9885269',
                 'https://map.kakao.com/link/roadview/37.5352109,126.9869854',
                 'https://map.kakao.com/link/roadview/37.5332885,126.9888102',
                 'https://map.kakao.com/link/roadview/37.5343665,126.9874841',
                 'https://map.kakao.com/link/roadview/37.5568063,126.9830638',
                 'https://map.kakao.com/link/roadview/37.5564650,126.9833698',
                 'https://map.kakao.com/link/roadview/37.5520273,126.9845939'],
        method='Connect only the shared mapped end nodes. The ten ITS directional links support two lanes per direction. Use the Seoul facilities guide, Kakao directions in both directions and June 2026 Roadview at the disputed southbound toll point. Keep a physical island there and put the through lanes on its two sides. The northbound canopy keeps its mapped polygon. July 2026 Roadview shows the Itaewon median and both surface branches.',
        limits='The marks through the tunnels, longitudinal levels, gantry and booths are reconstructions. The one available Namsan register entry is 1,280 m. Seoul lists directional lengths of 1,260 and 1,280 m. The ITS and map portals use different limits. The route follows the mapped entrances. NGII A2 can refer to adjacent or overhead streets. It is not a survey of the inside of either tunnel. No toll is collected in the game.')
    output.mkdir(exist_ok=True,parents=True)
    (output/'Namsan.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
    with (output/'MetroNamsanData.inl').open('w') as out:
        out.write('// Generated by Tools/pilot_namsan.py from verified road endpoints.\n#pragma once\nnamespace SeoulNamsan {\n')
        for key,name in [('edges','first'),('nodes','base'),('added_nodes','points'),('added_edges','count')]:
            out.write(f'inline constexpr int {name}={info[key]};\n')
        for typ,name,col in [('int','deckIds','ids'),('int','deckNodes','vertices'),('double','deckZ','levels')]:
            out.write('inline constexpr '+typ+' '+name+'[]={'+','.join(map(str,deck[col]))+'};\n')
        write_hill(out,hill)
        for name,packet in [('roadData',surface),('linkData',links),('grades',grades)]:
            out.write('inline constexpr unsigned char '+name+'[]={\n')
            for j in range(0,len(packet),36):out.write(' '+','.join(map(str,packet[j:j+36]))+',\n')
            out.write('};\n')
        out.write('}\n')
    print(result['name'],info['added_edges'],'new links and',len(overhead),'surface crossings')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('cache','source','official','tunnels','hd','manifest','output','expanded','walk','access'):
        parser.add_argument('--'+key,required=True,type=Path)
    generate(**vars(parser.parse_args()))


"""Build bounded, variable-width street surfaces for reviewed Seoul streets.

The route graph, speed limits, access permissions, source footprints and
additive road layers are immutable inputs. Only local rendered strips and
their matching street queries change. See StreetEvidence.json for decisions.
"""
import argparse
from collections import defaultdict
from pathlib import Path
import json
import math

import numpy as np
import shapely as g
from pilot_city_model import P, ROOT, read, csvrows, lines, sha
from pilot_ground_conflicts import overlays

# Distances along the imported street and signed transverse edges in metres.
# The two short ties are fits to the gaps in the local footprint register.
# Preserve both sides and connect the lateral roads within the junctions.
SPECIAL = {
    'b:3_-7:2629': ('3_-7',199,380822915,[
        (0,-2.88,2.88),(6,-2.8,2.88),(11,-1.28,2.84),(17,-1.1,2.83),
        (21,.2,2.93),(23.5,.79,2.82),(26.2,2.51,4.53),
        (28,2.51,4.53),(32,2.39,4.64),(36,2.38,4.68),(39.9,2.44,4.72),(40.7,2.44,4.73),
        (42.2,1.1,4.76),(46,-.46,3.24),(51,-2.36,3.08),(60,-2.88,2.88)]),
    'b:2_9:576': ('2_9',44,317946769,[
        (0,-2.88,2.88),(3,-1.56,4.21),(8,1.68,7.44),(11.2,3.46,9.22),
        (15,3.82,9.58),(31,3.68,9.44),(48.4,3.38,9.14),(53,3.04,8.80),
        (57,2.44,8.2),(66,1.81,7.57),(85,1.79,7.55),(103,1.6,7.36),
        (121,-2.88,2.88)])
}
def stations(row):
 raw=np.asarray(row[-1],float)
 nominal=row[3]/2
 d=raw[1:]-raw[:-1]
 length=np.linalg.norm(d,axis=1)
 left=np.stack([-d[:,1],d[:,0]],axis=1)/np.maximum(length[:,None],1.e-8)
 out=[]
 for j,(a,v,L,u) in enumerate(zip(raw,d,length,left)):
  if L<=.08:continue
  def join(i):
   if i<0 or i>=len(left) or L<nominal*.53:return u
   w=left[i];dot=u@w
   return u if dot<.21 else (u+w)/(1+dot)
  n=max(2,math.ceil(L/.80));f=np.linspace(0,1,n+1)[:,None]
  centre=a+f*v;axis=(1-f)*join(j-1)+f*join(j+1)
  out.append((j+1,L,centre,axis))
 return out

# Only these surveyed gaps have spare room on the opposite side of
# the original carriageway. The cap limits that additional width.
SPARE = {382947009:1.65,250073620:.66,1118866490:1.36,1214479776:3.6,252995416:1.8}
# Match both edges through the tile boundary despite the different
# widths in the source records. Tuples are signed lateral coordinates.
JOINS = (
    (('-4_-2',359),('-3_-2',218),(-5.62,.61)),
    (('-3_-2',218),('-3_-3',300),(-6.20,.01)),
    (('-8_9',16),('-8_10',12),(-4.31,.13)),
)
# These ends meet a through street. Taper inside the junction only.
STARTS = {('11_7',65),('4_0',15),('7_2',62),('-7_12',115)}
ENDS = {('14_11',197),('4_-1',17),('1_0',198),('4_6',156),('1_8',64),
        ('9_-9',8),('0_8',15),('1_10',11)}

def local_range(centre,axis,half,shape,side,stop):
 # Sample the swept trapezoid with an 11 cm grid. The conservative offset
 # covers interpolation between cross sections and the 4 cm asphalt seam.
 dd=np.arange(-half-.5,half+.5+.06,.11)
 scan=centre[:,None,:]+axis[:,None,:]*dd[None,:,None]
 inflated=shape.buffer(.52,join_style='mitre')
 g.prepare(inflated)
 hit=g.contains_xy(inflated,scan[...,0],scan[...,1])
 bounds=np.max(hit*(half+side*dd),axis=1)
 return np.clip(bounds,0,stop)
def extend(d,a,slope):
 result=a.copy()
 for j in range(1,len(a)):result[j]=max(result[j],result[j-1]-slope*(d[j]-d[j-1]))
 for j in reversed(range(len(a)-1)):result[j]=max(result[j],result[j+1]-slope*(d[j+1]-d[j]))
 return result
def min_width(r):
 w=r[3]
 return 2.36 if w<=6.6 else (3.12 if w<=11 else 5.32)
def buildone(row,observations,freeA=False,freeB=False,profile=None):
 strips=stations(row)
 half=row[3]/2;wmin=min_width(row)
 extra=SPARE.get(row[2],0.)
 if row[2]==1214479776:wmin=6.06
 if row[2]==252995416:wmin=4.12
 start=end=None
 for src,dst,pair in JOINS:
  if tuple(row[:2])==src:end=pair;freeB=True
  if tuple(row[:2])==dst:start=pair;freeA=True
 distances=np.concatenate([np.linspace(0,L,len(c))+sum(o[1] for o in strips[:j]) for j,(_,L,c,u) in enumerate(strips)])
 axis=np.concatenate([u for _,L,c,u in strips])
 centre=np.concatenate([c for _,L,c,u in strips])
 targets=[np.zeros(len(centre)) for _ in (0,1)]
 for j,p in observations:
  # Orient offset to keep the original open side. Check every viable
  # path on this segment separately after reconstruction.
  s0,L,c,u=next(r for r in strips if r[0]==j)
  a=c[0]
  side=np.array([-(c[-1]-a)[1], (c[-1]-a)[0]])/L
  across=(np.asarray(p.centroid.coords[0])-a)@side
  which=0 if across<0 else 1
  dist=g.distance(g.points(centre),p)
  near=dist<half*1.4+1
  bound=local_range(centre[near],axis[near],half,p,1 if which==0 else -1,half*2-wmin+extra)
  targets[which][near]=np.maximum(targets[which][near],bound)
 left,right=[extend(distances,t,.39) for t in targets]
 tie=np.minimum(distances if not freeA else np.inf,distances[-1]-distances if not freeB else np.inf)
 taper=np.minimum(1.,.52*tie/np.maximum(.001,left+right))
 scale=np.minimum(taper,(half*2-wmin+extra)/np.maximum(.001,left+right))
 left*=scale;right*=scale
 if extra:
  over=np.maximum(left+right-(half*2-wmin),0)
  a=left>right
  left-=extend(distances,over*(~a),.34)
  right-=extend(distances,over*a,.34)
 for pair,ds in ((start,distances),(end,distances[-1]-distances)):
  if pair is None:continue
  weight=np.clip(1.-ds/4.5,0.,1.)
  left=left*(1.-weight)+(half+pair[0])*weight
  right=right*(1.-weight)+(half-pair[1])*weight
 if profile is not None:
  xs,ys,zs=zip(*profile)
  left=half+np.interp(distances,xs,ys)
  right=half-np.interp(distances,xs,zs)
 left=np.round(left,3);right=np.round(right,3)
 lower=centre-axis*(half-left)[:,None];upper=centre+axis*(half-right)[:,None]
 mid=(lower+upper)*.5
 new=g.LineString(mid)
 quads=g.polygons(np.stack([lower[:-1],lower[1:],upper[1:],upper[:-1]],axis=1))
 mesh=g.union_all(g.buffer(quads,0))
 out=[]
 begin=0
 for i,L,c,u in strips:
  end=begin+len(c)
  m,l=left[begin:end],right[begin:end]
  if max(abs(m).max(),abs(l).max())>.0001:
   out.append([i,c[0].tolist(),c[-1].tolist(),np.round(np.column_stack((m,l)),3).tolist()])
  begin=end
 return out,new,mesh,mid,lower,upper

def generate(atlas):
    cfg=read(P/'StreetEvidence.json')
    assert cfg['queue_sha256']==sha(P/'YonseiReviewQueue.csv')
    assert sha(atlas/'blocks.jsonl')==read(P/'Footprints.json')['blocks_sha256']
    sites=cfg['observations']
    queue=list(csvrows(P/'YonseiReviewQueue.csv'))
    selected={int(r['way']) for r in queue}|{t[2] for t in SPECIAL.values()}
    roads={tuple(r[:2]):r for r in lines(atlas/'roads.jsonl') if r[2] in selected}
    by_way=defaultdict(list)
    for address,r in roads.items():by_way[r[2]].append(address)
    blocks={};patch=overlays()
    for b in lines(atlas/'blocks.jsonl'):
        key=f'b:{b[0]}:{b[1]}'
        if key in sites:
            assert sites[key]['source']==b[2]
            blocks[key]=b
    assert set(blocks)==set(sites)
    def polygon(key):
        b=blocks[key]
        return patch.get(tuple(b[:2]),g.Polygon(*b[-2:]).buffer(0))
    def segment(r):
        p=polygon(r['building_id'])
        candidates=[]
        for t in by_way[int(r['way'])]:
            b=roads[t]
            for j,(a,z) in enumerate(zip(b[-1],b[-1][1:]),1):
                d=p.intersection(g.LineString([a,z])).length
                candidates.append((abs(d-float(r['overlap_m'])),t,j))
        diff,t,j=min(candidates)
        if diff>.055:raise ValueError((r['building_id'],diff))
        return t,j

    groups=defaultdict(list)
    chosen={}
    for n,r in enumerate(queue):
        key=r['building_id']
        t,j=segment(r)
        chosen[n]=(t,j)
        if sites[key]['action']=='fit':groups[t].append((j,polygon(key)))
    for key,(tile,i,way,profile) in SPECIAL.items():
        assert roads[tile,i][2]==way
        groups[tile,i]=[]

    # At Wirye two streets meet on the existing unregistered multi-part
    # residual. Preserve all parts away from the reviewed open road.
    wkey='b:14_11:121'
    wr=roads['14_11',197]
    assert wr[2]==1110205036 and sites[wkey]['action']=='trim'
    axis=g.LineString(wr[-1])
    p=polygon(wkey)
    residual=p.difference(axis.buffer(wr[3]/2+.05,cap_style='flat'))
    parts=[s for s in g.get_parts(residual) if s.area>1.]
    assert 0<p.area-sum(part.area for part in parts)<45 and all(not s.interiors for s in parts)
    original=[s for s in g.get_parts(p)]
    resolved=g.union_all(parts)
    output=[]
    views={}
    surfaces={}
    for src,dst,pair in JOINS:
        assert roads[src][2]==roads[dst][2] and roads[src][-1][-1]==roads[dst][-1][0]
        for t in (src,dst):
            if t in groups:continue
            shape=polygon('b:-3_-2:1627' if roads[t][2]==1214479776 else 'b:-8_10:1145')
            j=min(range(1,len(roads[t][-1])),key=lambda j:g.LineString(roads[t][-1][j-1:j+1]).distance(shape))
            groups[t]=[(j,shape)]
    # The same road and the same building on both sides of tile y=0.
    seamA=('4_-1',17)
    seamB=('4_0',15)
    assert roads[seamA][-1][-1]==roads[seamB][-1][0]
    for t,obs in sorted(groups.items()):
        road=roads[t]
        assert not road[6]&3
        profile=next((k[3] for k in SPECIAL.values() if k[:2]==t),None)
        # A free end must meet the same surface in the next tile or a
        # crossing street. Keep all other end sections at source width.
        out,axis,mesh,mid,lo,hi=buildone(road,obs,t in STARTS,t in ENDS,profile)
        surfaces[t]=axis,mesh
        tile,number=t
        tx,ty=map(int,tile.split('_'))
        for j,a,z,trim in out:
            output.append([tx,ty,number,j,*a,*z,road[3],trim])
        # Retain the two profiles so the inspection map can show the same
        # boundaries as the game. Remove only identical section endpoints.
        edge_motion=np.maximum(np.linalg.norm(np.diff(lo,axis=0),axis=1),np.linalg.norm(np.diff(hi,axis=0),axis=1))
        ids=np.r_[True,edge_motion>.00001]
        views[f'r:{tile}:{number}']=dict(way=road[2],axis=mid[ids].round(3).tolist(),
            left=lo[ids].round(3).tolist(),right=hi[ids].round(3).tolist())
    for side in ('axis','left','right'):
        distance=math.dist(views['r:4_-1:17'][side][-1],views['r:4_0:15'][side][0])
        assert distance<.01
        print('Tile join',side,distance)
        for src,dst,_ in JOINS:
            a=views[f'r:{src[0]}:{src[1]}'][side][-1]
            b=views[f'r:{dst[0]}:{dst[1]}'][side][0]
            assert math.dist(a,b)<.01,(src,dst,a,b)

    rows=[]
    for n,r in enumerate(queue):
        t,j=chosen[n]
        p=polygon(r['building_id'])
        road=roads[t]
        axis=g.LineString(road[-1])
        site=sites[r['building_id']]
        before=p.intersection(axis.buffer(road[3]*.5,cap_style='flat')).area
        if site['action']=='fit':
            line,mesh=surfaces[t]
            remain=line.intersection(p).length
            after=mesh.intersection(p).area
        elif site['action']=='trim':
            remain=resolved.intersection(axis).length
            after=resolved.intersection(axis.buffer(road[3]*.5,cap_style='flat')).area
        else:
            remain=after=0.
        rows.append(dict(pair=n,street=f'r:{t[0]}:{t[1]}',section=j,
                         action=site['action'],source_m=round(axis.intersection(p).length,3),
                         fitted_m=round(remain,3),source_m2=round(before,3),fitted_m2=round(after,3)))
    for k,(t,i,way,profile) in SPECIAL.items():
        line,mesh=surfaces[t,i]
        print(k,'remaining',polygon(k).intersection(line).length,polygon(k).intersection(mesh).area)
    cleared=[]
    for key,b in blocks.items():
        if sites[key]['action']!='clear':continue
        # Separate guards for the single obsolete shop outline and empty
        # inventory parcels. Do not bind the correction to an index alone.
        assert b[7]=='' and abs(b[3]-3.2)<.01 and not b[-1]
        assert (b[4:7]==[0,0,0]) or (key=='b:-3_2:503' and b[4:7]==[1,1,1])
        x,y=map(int,b[0].split('_'))
        cleared.append([x,y,b[1],b[4],len(b[-2]),*np.round(g.Polygon(b[-2]).bounds,3)])
    assert len(cleared)==12 and len(rows)==127
    print('Changed',len(views),'streets',len(output),'sections')
    print('Open centres',sum(r['fitted_m']==0 for r in rows),'edges',sum(r['fitted_m2']==0 for r in rows))
    print('Remaining',[(r['pair'],r['fitted_m']) for r in rows if r['fitted_m']])
    rings=[np.round(s.exterior.coords[:-1],5).tolist() for s in parts]
    content=dict(streets=views,review=rows,residual={wkey:rings},open=[k for k in sites if sites[k]['action']=='clear'])
    (P/'StreetFits.json').write_text(json.dumps(content,separators=(',',':'))+'\n')
    write_cpp(sorted(output),cleared,rings,sum(len(s.exterior.coords)-1 for s in original))

def write_cpp(sections,cleared,rings,old_count):
    def cpp(row):return '{'+','.join(map(str,row))+'}'
    code=['// Generated by Tools/pilot_street_fit.py. Signed inward offsets in metres.',
          'namespace StreetFits {',
          'struct Clearance { int tx,ty,id,use,n; double x0,y0,x1,y1; };',
          'inline constexpr Clearance open[]={']
    code.extend(cpp(r)+',' for r in cleared)
    code+=['};','struct Inset {double left,right;};',
           'struct Section {int tx,ty,road,segment; double ax,ay,bx,by,width; int first,count;};',
           'inline constexpr Section parts[]={']
    samples=[]
    for *r,trim in sections:
        code.append(cpp([*r,len(samples),len(trim)])+',')
        samples.extend(trim)
    code.extend(['};','inline constexpr Inset stations[]={'])
    for n in range(0,len(samples),7):
        code.append(','.join(cpp(r) for r in samples[n:n+7])+',')
    import mapbox_earcut
    vertices=[];ends=[];roof=[]
    for ring in rings:
        tris=mapbox_earcut.triangulate_float64(np.asarray(ring),np.asarray([len(ring)],dtype=np.uint32))
        roof.extend(int(i)+len(vertices) for i in tris)
        vertices.extend(ring)
        ends.append(len(vertices))
    code+=['};','struct Point {double x,y;};',
           f'inline constexpr int originalCount={old_count};',
           'inline constexpr Point outline[]={'+','.join(cpp(r) for r in vertices)+'};',
           'inline constexpr int ends[]='+cpp(ends)+';',
           'inline constexpr int roof[]='+cpp(roof)+';','}']
    (ROOT/'Source/Seoul/Private/MetroStreetFitsData.inl').write_text('\n'.join(code)+'\n')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('atlas',type=Path)
    generate(ap.parse_args().atlas)


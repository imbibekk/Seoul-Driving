"""Space curbside parking on the open verges of the supplied Seoul streets. No surveyed bays."""
from pathlib import Path
import json,hashlib,sys,struct,math
import numpy as np
import shapely as g
from shapely.strtree import STRtree
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';src=Path(sys.argv[1])/'public/data/seoul'
ref=root/'Reference/Metro'
tiles={};rawDigest=hashlib.sha256()
areas=[];build=[];roads=[];radii=[];walk=[];props=[];signs=[];candidates=[];courses=[]
for f in sorted(db.glob('*[0-9]_*[0-9].bin')):
 key=tuple(map(int,f.stem.split('_')));tiles[key]=[]
 raw=(src/(f.stem+'.json')).read_bytes();rawDigest.update(raw)
 t=json.loads(raw)
 for b in t['buildings']:
  if len(b['ring'])>=3:build.append(g.Polygon(b['ring']))
 for a in t['areas']:
  if len(a['ring'])>=3:areas.append(g.Polygon(a['ring']))
 props.extend(q[:2] for q in t.get('streetTrees',[]))
 walk.extend(np.fromfile(db/'Pavements'/f.name,'<f4',offset=4).reshape(-1,2,2))
 data=(db/'Alleys'/f.name).read_bytes();off=8
 for k in range(struct.unpack_from('<i',data,4)[0]):
  x,y,n,m,h,s,c,q=struct.unpack_from('<5fiii',data,off);off+=32+20*c+12*q
  props.append([x,y])
  if s%5<2:props.append([x+n*.489,y+m*.489])
 data=(db/'Frontages'/f.name).read_bytes();count,bus=struct.unpack_from('<ii',data,0);off=8
 for i in range(count):
  _,x,y,dx,dy,w,level,style,n=struct.unpack_from('<i5fBBB',data,off);off+=27+2*n
  if level==1:signs.append([x,y])
 for i in range(bus):
  x,y,tag,n=struct.unpack_from('<2fBB',data,off);off+=10+n*2;signs.append([x,y])
 assert off==len(data)
 for r in t['roads']:
  pts=r['points']
  if len(pts)<2:continue
  w=r['width'];kind=r['kind'];name=r.get('name') or '';rid=int(r['id'])
  roads.append(g.LineString([p[:2] for p in pts]));radii.append(w*.5)
  if r.get('bridge') or r.get('tunnel') or r.get('layer') or name=='연세로' or w>9 or w<3.5:continue
  if kind not in ('unclassified','residential','tertiary','living_street','service'):continue
  for j,(a,b) in enumerate(zip(pts,pts[1:])):
   dx,dy=b[0]-a[0],b[1]-a[1];ll=math.hypot(dx,dy)
   if ll<18:continue
   u,v=dx/ll,dy/ll
   for sign in [1 if rid%2 else -1,-1 if rid%2 else 1]:
    if r.get('oneway') and sign==-1:continue
    # Orient every practice space on the right of travel.
    tx,ty=u*sign,v*sign
    def candidate(d,space):
     x=a[0]+d*u-ty*(w*.5+space);y=a[1]+d*v+tx*(w*.5+space)
     seed=(rid*1103515245+round(d*31)+j*3571+sign*251)%2147483647
     return (x,y,tx,ty,w,space,seed,rid,name)
    if ll>31 and w>=3.7:
     for d in np.arange(15.,ll-14.9,7.):
      courses.append(candidate(d,1.59))
    if r.get('oneway') or (rid%2 and sign==1) or (not rid%2 and sign==-1):
     for d in np.arange(8.5,ll-8.4,6.62):
      s=candidate(d,1.58)
      if s[6]%100>63:continue
      candidates.append(s);candidates.append(candidate(d,3.39))
assert rawDigest.hexdigest()==json.loads((ref/'Alleys.json').read_text())['tiles_sha256']
print('Initial',len(candidates),len(courses),flush=True)
for x,y,a,b,_,depth,left,right,tag in np.fromfile(db/'crossings.bin','<f4',offset=8).reshape(-1,9):
 u=np.array([a,b]);v=np.array([-b,a]);p=np.array([x,y]);l,r=p-v*depth,p+v*depth
 walk.extend([[l+u*min(left,-2),l+u*max(left,2)],[r+u*min(right,-2),r+u*max(right,2)],[l,r]])
bt=STRtree(build);tt=STRtree(g.points(props));st=STRtree(g.points(signs));wt=STRtree(g.linestrings(np.asarray(walk)))
at=STRtree(areas);rt=STRtree(roads);radii=np.array(radii)
buf=(db/'world.bin').read_bytes();off=0
def ints(n):
 global off
 a=struct.unpack_from('<'+'i'*n,buf,off);off+=n*4;return a
off2=ints(1)[0];off+=20*off2;many=ints(1)[0];off+=24*many;pts=ints(1)[0];off+=pts*8
x0,y0,step,nx,ny=ints(5);assert (step,nx,ny)==(50,841,721)
dem=np.frombuffer(buf,'<f4',nx*ny,off).reshape(ny,nx)
def h(x,y):
 a,b=(x-x0)/step,(y-y0)/step;i=a.astype(int);j=b.astype(int);a-=i;b-=j
 return (1-a)*((1-b)*dem[j,i]+b*dem[j+1,i])+a*((1-b)*dem[j,i+1]+b*dem[j+1,i+1])
def screen(allrows,course=False):
 out=[]
 for a in range(0,len(allrows),15000):
  batch=allrows[a:a+15000]
  x,y,u,v,w,space=np.asarray([r[:6] for r in batch]).T
  half=11.15 if course else 2.6
  lo=np.stack([x-u*half,y-v*half],axis=1);hi=np.stack([x+u*half,y+v*half],axis=1)
  spans=g.linestrings(np.stack([lo,hi],axis=1))
  valid=(np.maximum(abs(x),abs(y))>335.)
  for tree,rad in [(bt,1.88 if course else 1.5),(st,2.35),(tt,2.05),(wt,1.84 if course else 1.62),(at,1.4)]:
   idx=np.flatnonzero(valid)
   hits=tree.query(spans[idx],predicate='dwithin',distance=rad)[0];valid[idx[hits]]=False
  idx=np.flatnonzero(valid)
  ii,jj=rt.query(spans[idx],predicate='dwithin',distance=radii.max()+1.4)
  dist=g.distance(spans[idx[ii]],rt.geometries[jj])
  valid[idx[ii[dist<radii[jj]+1.4]]]=False
  if course:
   approach=g.linestrings(np.stack([lo+np.stack([v,-u],1)*3.45,hi+np.stack([v,-u],1)*3.45],1))
   for tree in [bt,tt,at,wt]:
    valid[tree.query(approach,predicate='dwithin',distance=1.74)[0]]=False
   valid&=(np.abs(h(x+u*11,y+v*11)-h(x-u*11,y-v*11))<.85)
  valid&=(np.abs(h(x+u*3,y+v*3)-h(x-u*3,y-v*3))<.28)&(np.abs(h(x+v*2,y-u*2)-h(x-v*2,y+u*2))<.15)
  for k in np.flatnonzero(valid):
   cell=math.floor(x[k]/1000),math.floor(y[k]/1000)
   if cell in tiles:out.append(batch[k])
 return out
eligible=screen(courses,True)
print('Practice candidates',len(eligible),flush=True)
spots=screen(candidates)
print('Regular candidates clear',len(spots),flush=True)
if len(sys.argv)>2:Path(sys.argv[2]).write_text(json.dumps([eligible,spots],ensure_ascii=False))

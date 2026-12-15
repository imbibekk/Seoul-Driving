"""Fit fictional courier jobs to ground-floor businesses, terrain masks and connected zebra crossings."""
from pathlib import Path
import sys,json,math,struct,zlib,subprocess,tempfile
from collections import Counter
import numpy as np,shapely as g
from crosswalks import tile
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';ref=root/'Reference/Metro'
labels=json.loads((ref/'Shopfronts.json').read_bytes());letters=labels['glyphs']
places=[row.split('|') for row in (db/'index.txt').read_text().splitlines()[:25]]
centres=np.asarray([r[1:3] for r in places],float)
raw=(db/'districts.bin').read_bytes();off=0;towns=[]
for i in range(25):
 count=struct.unpack_from('<i',raw,off)[0];off+=4
 towns.append(g.Polygon(np.frombuffer(raw,'<f4',count*2,off).reshape(-1,2)).buffer(0));off+=count*8
stripes=np.frombuffer((db/'crossings.bin').read_bytes(),'<f4',offset=8).reshape(-1,9)
def put(*args):return struct.pack('<'+'i'*len(args),*args)
def ledgers(file):
 rows=(db/'Frontages'/file.name).read_bytes()
 total,stops=struct.unpack_from('<ii',rows);at=8;out=[]
 for _ in range(total):
  k,x,y,u,v,w,h,kind,m=struct.unpack_from('<i5fBBB',rows,at);at+=27
  text=''.join(letters[i] for i in struct.unpack_from('<'+'H'*m,rows,at));at+=m*2
  if h==1 and w>=3.7 and m>=2 and '|' not in text and len(text.strip())>1:out.append((k,x,y,u,v,w,kind,text))
 return out
def xy(q):return [round(float(x),3) for x in q]
def jobs(file,area,proc):
 home=np.array(list(map(int,file.stem.split('_'))))*1000
 options=ledgers(file)
 if len(options)<4:return []
 roads,_,_,trees,blocks=tile(file)
 wall=g.STRtree([g.Polygon(b) for b in blocks])
 tree=g.STRtree(g.points(trees))
 pixels=np.frombuffer(zlib.decompress((db/'Ground'/file.name).read_bytes()[4:]),'u1').reshape(1024,1024,4)[12:1012,12:1012]
 w,water,grass,road=pixels.transpose(2,0,1)
 cost=np.where((w<42)|(water!=0)|(road<22),0,1+(grass>0)*6+(w<65)*3+(road>178)*4+(road>84)*2).astype('u1')
 cost[:7]=cost[-7:]=0;cost[:,:7]=cost[:,-7:]=0
 for x,y in np.floor(trees-home).astype(int):
  if 3<x<997 and 3<y<997:cost[y-1:y+2,x-1:x+2]=0
 def snap(pt,r):
  x,y=np.floor(pt-home).astype(int)
  if min(x,y,999-x,999-y)<8:return
  if cost[y,x]:return y*1000+x
  j,i=np.where(cost[y-r:y+r+1,x-r:x+r+1]);i+=x-r;j+=y-r
  if len(i):
   d=np.hypot(i+.5+home[0]-pt[0],j+.5+home[1]-pt[1]);n=np.argmin(d)
   if d[n]<r+.1:return j[n]*1000+i[n]
 def point(k):return np.array([k%1000,k//1000])+home+.5
 def clear(p,r=.75):
  s=g.LineString(p)
  return not len(wall.query(s,predicate='dwithin',distance=r)) and not len(tree.query(s,predicate='dwithin',distance=.78))
 cross={}
 for x,y,u,v,half,depth,_,__,sig in stripes[(np.floor(stripes[:,:2]/1000)==home//1000).all(1)]:
  pos=np.array([x,y]);side=np.array([-v,u])
  ends=[pos+t*side*(depth+.22) for t in (-1,1)]
  a,b=[snap(p,2) for p in ends]
  if a and b and clear([point(a),*ends,point(b)],.5):
   cross[a,b]=[xy(pos),xy(ends[0]),xy(ends[1]),int(sig)]
 shops=[];seen=set()
 for block,x,y,u,v,width,kind,name in options:
  p=np.array([x,y]);axis=np.array([u,v]);front=np.array([v,-u]);at=p+front*2.4
  idx=snap(at,2)
  if idx is None or idx in seen or np.linalg.norm(point(idx)-p)>4.:continue
  if not g.contains_xy(towns[area],*at) or not clear([p+front*1.02,point(idx)],.78):continue
  if abs(x)<125 and -265<y<464 or np.linalg.norm(at-[11086,6841])<72 or np.linalg.norm(at-[-3242,6028])<65:continue
  if road[idx//1000,idx%1000]>193:continue
  if (point(idx)-p)@front<1.94 or abs((point(idx)-p)@axis)>1.4:continue
  shops.append((idx,block,dict(name=name,kind=kind,p=xy(p),axis=xy(axis),width=round(width,2))));seen.add(idx)
 rng=np.random.default_rng(628+area)
 origins=[i for i,(_,k,f) in enumerate(shops) if f['kind'] in (0,1,3,14)]
 if not origins:return []
 rng.shuffle(origins);origins=origins[:85]
 payload=put(cost.size)+cost.tobytes()+put(len(cross))+b''.join(put(a,b) for a,b in cross)
 payload+=put(len(shops),*[s[0] for s in shops],len(origins),*origins)
 proc.stdin.write(payload);proc.stdin.flush()
 candidates=[]
 def read():return struct.unpack('<i',proc.stdout.read(4))[0]
 while True:
  a=read()
  if a<0:break
  b=read();n=read()
  ids=np.frombuffer(proc.stdout.read(n*4),'<i4')
  if shops[a][1]==shops[b][1] or shops[a][2]['name']==shops[b][2]['name']:continue
  p=np.stack([ids%1000,ids//1000],axis=1)+home+.5
  length=np.linalg.norm(np.diff(p,axis=0),axis=1).sum()
  if length<65 or length>363 or np.linalg.norm(p[0]-p[-1])<length*.55:continue
  changes=np.where(np.abs(np.diff(ids))>1001)[0]
  if len(changes)>2:continue
  level=0 if length<126 else 1 if length<210 else 2
  shop=shops[a][2];dist=np.linalg.norm(centres[area]-p[0])
  score=abs(length-[92,164,256][level])*.29+dist*.016+(shop['kind']!=1)*6-min(shop['width'],8.)
  score+= (len(changes)>0)*12 if level==0 else -(len(changes)>0)*28
  candidates.append((score,a,b,level,p,ids,changes))
 result=[];use=set();tiers=Counter()
 for score,a,b,level,p,ids,changes in sorted(candidates,key=lambda s:s[0]):
  if tiers[level]>=10 or a in use or b in use:continue
  path=[];zebras=[];last=0
  def add(part):
   if len(part)<3:path.extend(map(xy,part));return
   path.extend(map(xy,g.LineString(part).simplify(.83).coords))
  for j in changes:
   add(p[last:j+1])
   x,y=int(ids[j]),int(ids[j+1]);rev=(x,y) not in cross
   pos,entry,leave,signal=cross[(y,x) if rev else (x,y)]
   if rev:entry,leave=leave,entry
   zebras.append([len(path),pos,signal]);path.extend([entry,leave]);last=j+1
  add(p[last:])
  for idx,entry in [(0,shops[a][2]),(-1,shops[b][2])]:
   x,y=entry['p'];u,v=entry['axis']
   old=path[idx]
   adjusted=xy((x+2.115*v,y-2.115*u))
   if not clear([adjusted,old],.64):break
   other=path[1 if idx==0 else -2]
   if math.dist(adjusted,old)<.96 and clear([adjusted,other],.69) and math.dist(adjusted,other)>.27:
    path[idx]=adjusted
   elif idx==0:
    path.insert(0,adjusted)
    for crossrow in zebras:crossrow[0]+=1
   else:path.append(adjusted)
  else:old=None
  if old is not None:continue
  if not clear(path,.69) or not g.contains(towns[area],g.LineString(path)):continue
  length=g.LineString(path).length
  if length>360 or length<60:continue
  tiers[level]+=1;use.update((a,b))
  result.append(dict(district=area,tier=level,length=round(length,2),source=shops[a][2],target=shops[b][2],path=path,zebras=zebras,score=round(score,3)))
 return result
def main():
 paths=list(sorted(db.glob('*[0-9]_*[0-9].bin')))
 alljobs=[]
 with tempfile.TemporaryDirectory() as folder:
  exe=Path(folder)/'graph'
  subprocess.run(['clang++','-O3','-std=c++20',str(root/'Tools/foot_graph.cpp'),'-o',str(exe)],check=True)
  proc=subprocess.Popen([str(exe)],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
  for i,(name,*_) in enumerate(places):
   selected=[]
   def cost(f):return np.linalg.norm(np.array(list(map(int,f.stem.split('_'))))*1000+500-centres[i])
   for k,f in enumerate(sorted(paths,key=cost)[:14]):
    selected.extend(jobs(f,i,proc))
    if k>1 and len(selected)>10 and len(set(j['tier'] for j in selected))==3:break
    if k>5 and len(selected)>=6:break
   found=[]
   for tier in range(3):
    if not selected:break
    q=min(selected,key=lambda x:x['score']+100*abs(x['tier']-tier)+sum(27*math.exp(-math.dist(x['path'][0],o['path'][0])/230) for o in found))
    selected.remove(q);found.append(q)
   alljobs.extend(found)
   print(i,name,k,[round(j['length']) for j in found],sum(len(j['zebras']) for j in found),flush=True)
  proc.stdin.close();assert proc.wait()==0
 (ref/'Shift.json').write_text(json.dumps(alljobs,indent=1,ensure_ascii=False))
if __name__=='__main__':main()

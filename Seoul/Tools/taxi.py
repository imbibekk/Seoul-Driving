from pathlib import Path
import zlib,struct,json,math
from collections import defaultdict
import numpy as np
project=Path(__file__).resolve().parents[1];folder=project/'Content/Metro'
data=zlib.decompress((folder/'transit.bin').read_bytes()[4:])
leg=[];i=8
for k,s in enumerate((folder/'services.txt').read_text().splitlines()):
 fields=s.split('|')
 n,m,a,b=struct.unpack_from('<iiff',data,i);i+=16
 path=np.frombuffer(data,dtype='<f4',offset=i,count=n*2).astype(float).reshape(n,2)
 i+=8*n
 stops=[struct.unpack_from('<fii',data,i+j*12) for j in range(m)];i+=12*m
 dist=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
 leg.append(dict(k=k,fields=fields,d=int(fields[-2]),name=fields[7],dest=fields[8],p=path,s=dist,a=a,b=b,z=stops))
assert i==len(data)
def sample(r,s):return np.array([np.interp(s,r['s'],col) for col in r['p'].T]).T
def tangent(r,s):
 u=sample(r,s+1.65)-sample(r,s-1.65)
 return u/np.linalg.norm(u)
def continuous(r,t):
 a=r['fields'];b=t['fields']
 return a[0]==b[0] and a[4]==b[3] and int(b[2])==int(a[2])+1 and np.linalg.norm(sample(r,r['b'])-sample(t,t['a']))<.299 and tangent(r,r['b'])@tangent(t,t['a'])>.9951
routes=defaultdict(list)
for j,r in enumerate(leg):
 r['next']=j+1<len(leg) and continuous(r,leg[j+1])
 r['length']=r['b']-r['a']
def options():
 for r in leg:
  length=0;lights=0
  for t in leg[r['k']:r['k']+12]:
   length+=t['length'];lights+=len(t['z'])
   if length>3150:break
   if r['fields'][3]!=t['fields'][4]:routes[r['d']].append((length,r['k'],t['k'],lights))
   if not t['next']:break
options()
def road(a,b):
 points=[]
 for i in range(a,b+1):
  r=leg[i];end=r['b']+(5.3 if i==b else 0.)
  start=r['a']+(5.3 if i==a else 0.)
  s=np.r_[start,r['s'][(r['s']>start+.03)&(r['s']<end-.03)],end]
  points.extend(sample(r,s) if i==a else sample(r,s)[1:])
 return np.array(points)
def curve(p):
 s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
 q=np.array([np.interp(np.arange(0,s[-1],5),s,col) for col in p.T]).T
 yaw=np.unwrap(np.arctan2(*np.diff(q,axis=0).T[::-1]))
 return float(abs(np.diff(yaw)).max()),float(abs(np.diff(yaw)).sum())
if __name__=='__main__':
 import sys,hashlib
 names=[d['name'] for d in json.load(open(project/'Reference/Residences/Census.json'))['districts']]
 skip={800,1149,1196,1713}|{int(v) for v in sys.argv[1:]};out=[];codes=[];seen=set()
 for d,name in enumerate(names):
  for n,goal in enumerate([248,775,2290]):
   def cost(opt):
    length,k,e,m=opt
    return abs(length-goal)+m*(15 if n==0 else 0)+(5000 if leg[k]['fields'][3] in seen else 0)
   group=sorted((o for o in routes[d] if not set(range(o[1],o[2]+1))&skip),key=cost)
   best=None
   for opt in group[:36]:
    length,a,b,lights=opt
    p=road(a,b);bend,angle=curve(p)
    score=cost(opt)+bend*(285 if n==0 else 110)+angle*8
    if best is None or score<best[0]:best=score,a,b,p,length,lights
   _,a,b,p,length,lights=best;first=leg[a]['fields'];last=leg[b]['fields']
   seen.add(first[3])
   ids=list(range(a,b+1))
   out.append(dict(id=len(out),district=name,trip=n,origin=first[7],destination=last[8],from_code=first[5],to_code=last[6],from_stop=first[3],to_stop=last[4],source_route=first[0],source_line=first[1],end_district=names[int(last[10])],legs=ids,distance=round(length,2),signal_count=lights,path=p.round(2).tolist()))
   codes.append('  {'+str(a)+','+str(b)+'},')
  print(name,*[str(o['legs'][0])+'='+str(round(o['distance'])) for o in out[-3:]])
 def sha(f):return hashlib.sha256((folder/f).read_bytes()).hexdigest()
 (project/'Source/Seoul/Private/MetroTaxiList.inl').write_text('\n'.join(codes)+'\n')
 (project/'Reference/Metro/Taxi.json').write_text(json.dumps(dict(sources={s:sha(s) for s in ['services.txt','transit.bin']},excluded=sorted(skip),routes=out),ensure_ascii=False,separators=(',',':')))

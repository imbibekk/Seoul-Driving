"""Solve the courier's limbs for stationary and moving scooter poses, in metres."""
from pedal import (np,base,struct,p,uv,tri,xyz,groups,ix,r,y,z,relax,ik,move,rotate,smooth,blend,encode)
from heapq import heapify, heappop, heappush

# Use surface distances so that a hanging sleeve won't pull the jacket across the waist.
adj=[{} for _ in xyz]
for i,j,k in groups[tri]:
 for a,b in [(i,j),(j,k),(k,i)]:
  if b not in adj[a]:
   adj[a][b]=adj[b][a]=np.linalg.norm(xyz[a]-xyz[b])
def distance(seed):
 d=np.full(len(xyz),4.)
 queue=[(0.,int(j)) for j in np.unique(groups[seed])]
 heapify(queue)
 while queue:
  cost,j=heappop(queue)
  if cost>=d[j]:continue
  d[j]=cost
  for k,w in adj[j].items():
   if cost+w<d[k]:heappush(queue,(cost+w,k))
 return d[groups]
armDist=distance((r>.231)&(z>.776)&(z<1.326))
coreDist=distance((r<.12)|(z<.63)|(z>1.49))
sleeve=smooth(coreDist-armDist,-.07,.07)
sleeve=np.where((armDist==4)&(coreDist==4),smooth(r,.153,.208),sleeve)
sleeve*=smooth(z,.643,.727)*(1.-smooth(z,1.313,1.47))
for idle,name in enumerate(['scoot','scoot_stop']):
 hip=(-.143,.953-idle*.019)
 torso=rotate(p,(-.008,.942),-.239,(hip[0]+.008,hip[1]-.942))
 upper=blend(torso,rotate(torso,(.001,1.52),.203),smooth(z,1.39,1.585))
 shoulder=(-.065,1.405-idle*.019)
 grip=(.289,1.065)
 elbow=ik(shoulder,grip,-1,.297,.287)
 arm=blend(move((-.044,1.403),(-.021,1.106),shoulder,elbow),
           move((-.021,1.106),(.057,.830),elbow,grip),1.-smooth(z,1.045,1.168))
 arm[:,1]+=np.sign(y)*.06*(1.-smooth(z,.84,1.413))
 v=upper.copy()
 for side in (-1,1):
  down=idle and side<0
  ankle=(-.126,.095) if down else (.061,.417)
  knee=ik(hip,ankle,1,.426,.424)
  thigh=move((-.008,.942),(-.026,.516),hip,knee)
  calf=move((-.026,.516),(-.042,.094),knee,ankle)
  shoe=rotate(p,(-.042,.094),0.,(ankle[0]+.042,ankle[1]-.094))
  leg=blend(blend(shoe,calf,smooth(z,.085,.185)),thigh,smooth(z,.422,.61))
  leg[:,1]+=side*(.165 if down else .075)*(1.-smooth(z,.59,.947))
  join=np.maximum(smooth(z,.76,.988),smooth(z,.61,.78)*(1.-smooth(r,.009,.058)))
  v[side*y>0]=blend(leg,upper,join)[side*y>0]
 v=blend(v,arm,sleeve)
 for j in range(4):v=relax(v)
 a,b,c=v[tri].transpose(1,0,2)
 fn=np.cross(b-a,c-a)
 ns=np.column_stack([np.bincount(ix,weights=np.repeat(fn[:,j],3),minlength=len(xyz)) for j in range(3)])[groups]
 ns/=np.maximum(np.linalg.norm(ns,axis=1,keepdims=True),1.e-12)
 print(name,'head',v[z>1.657].mean(0),'top',v[:,2].max(),'foot',v[:,2].min())
 def frames(a):return np.repeat(a[None],33,axis=0)
 encoded=encode((np.column_stack((p,uv)),tri,1.47,frames(v),frames(ns)))
 (base/(name+'.bin')).write_bytes(struct.pack('<i',0)+encoded)

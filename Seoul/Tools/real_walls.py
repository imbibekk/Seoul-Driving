"""Associate exposed frontages with the closest surface road. These are wall anchors, not surveyed door positions."""
from atlas_lib import *
work=Path(sys.argv[2])
roads,lines,width,road=roadIndex()
bb,pp,wall=blocks()
print('Indexed',len(bb))
# Resolve the street direction from each edge midpoint. Exclude blocked rays and hidden, narrow and very distant walls.
def batch(group,o):
 if not group:return
 pts=np.array([q[2:] for q in group]);a=pts[:,:2];d=pts[:,2:]
 mid=(a+d)*.5
 length=np.linalg.norm(d-a,axis=1)
 u=(d-a)/length[:,None];v=np.column_stack((u[:,1],-u[:,0]))
 m=g.points(mid+v*1.2)
 aa,rr=road.query_nearest(m,max_distance=38,all_matches=False)
 endpoint=g.get_point(g.shortest_line(g.points(mid[aa]),lines[rr]),-1)
 delta=g.get_coordinates(endpoint)-mid[aa]
 dist=np.linalg.norm(delta,axis=1)
 facing=(v[aa]*delta).sum(axis=1)/np.maximum(dist,.1)
 use=(facing>.58)&(dist<width[rr]+24)&(dist>1.45)
 aa,rr,facing,dist,delta=(x[use] for x in [aa,rr,facing,dist,delta])
 start=mid[aa]+v[aa]*.16
 end=mid[aa]+delta*np.clip(1.-width[rr]/dist,.35,1.)[:,None]
 rays=g.linestrings(np.stack((start,end),axis=1))
 mask=np.ones(len(aa),dtype=bool)
 mask[wall.query(rays,predicate='intersects')[0]]=False
 for k in np.flatnonzero(mask):
  e=aa[k];j=rr[k];z,f=group[e][:2];t,i=bb[z][:2]
  gap=dist[k]-width[j]
  score=round(float(facing[k]*9+min(float(length[e]),15)*.31-max(0.,gap)*.54-max(0.,1-gap)*1.35),3)
  o.write(json.dumps([t,i,f,xy(mid[e]),[round(float(x),7) for x in u[e]],round(float(length[e]),3),roads[j][2],roads[j][8],round(float(gap),2),score],ensure_ascii=False,separators=(',',':'))+'\n')
linked={tuple(json.loads(s)[:2]) for s in (work/'links').open()}
index=0
with (work/'walls').open('w') as o:
 group=[]
 for z,r in enumerate(load('blocks')):
  if r[4]==5:continue
  t,i=r[:2]
  # Indexed blocks exclude canopies.
  assert bb[index][:2]==(t,i)
  ring=r[-2];area=sum(a[0]*b[1]-a[1]*b[0] for a,b in zip(ring[-1:]+ring[:-1],ring))
  if r[4]!=4 and (t,i) in linked:
   for f,(a,b) in enumerate(zip(ring[-1:]+ring[:-1],ring)):
    if math.dist(a,b)<3.65:continue
    if area<0:a,b=b,a
    group.append([index,f,*a,*b])
  index+=1
  if len(group)>30000:batch(group,o);group=[]
 batch(group,o)
 assert index==len(bb)
print('Exposed street fronts',sum(1 for _ in (work/'walls').open()))

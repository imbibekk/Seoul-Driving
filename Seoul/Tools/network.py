"""Read the same source/compiled pairs used for road geometry. Join coincident
vertices, never arbitrary 2D crossings. Keep the largest mutually reachable
component for routing. Heights include the game bridge profile when present."""
import json,sys,math,struct,zlib,collections
from pathlib import Path
import numpy as np, networkx as nx, shapely
from shapely.geometry import Polygon
root=Path(__file__).resolve().parents[1]
folder=root/'Content/Metro'
ref=Path(sys.argv[1])/'public/data/seoul'
def load(k):return json.loads((ref/(k+'.json')).read_bytes())
border=Polygon(load('manifest')['boundary'][0]).buffer(-1)
shapely.prepare(border)
sigpts=[(x,y) for _,typ,x,y,*_ in json.loads((ref.parent/'seoul-street-features.json').read_bytes()) if typ=='traffic_signals']
def raw(path):
 return zlib.decompress(path.read_bytes()[4:])
nodes=[]; arcs=[]; ends=collections.defaultdict(list);stats=collections.Counter()
def node(x,y,z):
 key=round(x*10),round(y*10)
 for j in ends[key]:
  if abs(nodes[j][2]-z)<1.55:return j
 j=len(nodes);nodes.append((x,y,z));ends[key].append(j);return j
skips={'construction','proposed','corridor','abandoned','elevator','raceway','bus_guideway'}
for ix,f in enumerate(sorted(folder.glob('*[0-9]_*[0-9].bin'))):
 data=raw(f)
 magic,k,l=struct.unpack_from('<Iii',data)
 grid=np.frombuffer(data,dtype='<f4',count=10201,offset=12).reshape(101,101).tolist()
 def terrain(x,y):
  x=max(0.,min(99.9999,(x-k*1000)/10));y=max(0.,min(99.9999,(y-l*1000)/10))
  a,b=int(x),int(y);x-=a;y-=b
  return (1-y)*((1-x)*grid[b][a]+x*grid[b][a+1])+y*((1-x)*grid[b+1][a]+x*grid[b+1][a+1])
 pos=50816
 def get(fmt):
  global pos
  result=struct.unpack_from('<'+fmt,data,pos);pos+=struct.calcsize('<'+fmt);return result
 for _ in range(get('i')[0]):
  _,_,n,v,t=get('fiiii');pos+=n*4+v*8+t*4
 roads=[r for r in load(f.stem)['roads'] if len(r['points'])>1]
 assert len(roads)==get('i')[0]
 for r in roads:
  w,flags,lanes,n=get('fiii')
  if flags&1 or w<3.15 or r['kind'] in skips:pos+=12*n;continue
  vmax=r.get('maxspeed')
  try:vmax=float(vmax)
  except (ValueError,TypeError):vmax=0.
  if not (5<=vmax<=120):vmax=50 if flags&4 else 30
  else:flags|=16
  speed=max(3.5,min(21.,vmax/3.6))
  last=-1
  for i in range(n):
   x,y,h=get('fff');z=terrain(x,y)
   if flags&2 and h>-999:z=max(z,h)
   j=node(x,y,z)
   if last>=0 and last!=j:
    x1,y1,z1=nodes[last];length=math.hypot(x1-x,y1-y)
    if length>=.1 and abs(z1-z)<=max(1.45,length*.32):
     arcs.append((last,j,w,speed,flags,lanes,r['id']))
     if not flags&8:arcs.append((j,last,w,speed,flags,lanes,r['id']))
   last=j
 if ix%200==0:print(ix,len(nodes),len(arcs),flush=True)
xy=np.asarray(nodes)[:,:2]
keep=shapely.contains_xy(border,xy[:,0],xy[:,1])
graph=nx.DiGraph()
graph.add_edges_from((a,b) for a,b,*_ in arcs if keep[a] and keep[b])
component=max(nx.strongly_connected_components(graph),key=len)
print('Largest component',len(component),'of',len(graph),flush=True)
labels={v:i for i,v in enumerate(sorted(component))}
exits=[{} for _ in labels];points=[nodes[v] for v in labels]
for a,b,w,speed,flags,lanes,ident in arcs:
 if a in labels and b in labels:
  left,right=labels[a],labels[b]
  if right not in exits[left] or exits[left][right][0]<w:exits[left][right]=(w,speed,flags,lanes,ident)
del nodes,arcs,ends,graph
arms=[{} for _ in labels]
for i,adj in enumerate(exits):
 for j,(w,speed,flags,lanes,ident) in adj.items():arms[i][j]=arms[j][i]=(w,flags)
# Group the multiple approach nodes of a divided intersection. Tag controls from
# point observations separately from controls inferred from size and connectivity.
cand=[]
for i,near in enumerate(arms):
 if len(near)<3:continue
 x,y,z=points[i]
 legs=sorted([(w,j,fl) for j,(w,fl) in near.items() if w>=5.55 and not fl&2],reverse=True)
 if len(legs)<3 or legs[0][0]<7:continue
 def phi(j):return math.atan2(points[j][1]-y,points[j][0]-x)
 axis=phi(legs[0][1])
 if not any(abs(math.sin(phi(j)-axis))>.63 for w,j,fl in legs[1:]):continue
 if not any(fl&4 for w,j,fl in legs) and legs[2][0]<8:continue
 priority=3*sum(bool(fl&4)for w,j,fl in legs)+len(legs)+legs[2][0]
 cand.append((priority,i,axis))
links=[-1]*len(points);centres=[];bins=collections.defaultdict(list)
for _,i,axis in sorted(cand,reverse=True):
 x,y,z=points[i];a,b=int(x//50),int(y//50)
 cluster=-1
 for c in range(a-1,a+2):
  for d in range(b-1,b+2):
   for k in bins[c,d]:
    u,v,_,_=centres[k]
    if math.hypot(u-x,v-y)<39:cluster=k
 if cluster<0:
  cluster=len(centres);bins[a,b].append(cluster)
  measured=any((sx-x)**2+(sy-y)**2<29**2 for sx,sy in sigpts)
  centres.append((x,y,axis,int(measured)))
 links[i]=cluster
out=bytearray();count=sum(map(len,exits))
out.extend(struct.pack('<4i',0x52544531,len(points),count,len(centres)))
for i,(x,y,z) in enumerate(points):out.extend(struct.pack('<3fii',x,y,z,len(exits[i]),links[i]))
for i,adj in enumerate(exits):
 for to,(w,speed,flags,lanes,ident) in adj.items():
  out.extend(struct.pack('<iffiiQ',to,w,speed,flags,lanes,int(ident)))
  stats['one_way_arcs']+=int(bool(flags&8));stats['bridge_arcs']+=int(bool(flags&2));stats['speed_tagged_arcs']+=int(bool(flags&16))
for x,y,a,k in centres:out.extend(struct.pack('<3fi',x,y,a,k))
stats.update(nodes=len(points),directed_arcs=count,clusters=len(centres),near_mapped_signal=sum(s[3]for s in centres),controlled_nodes=sum(j>=0 for j in links))
assert len(out)<32000000
(folder/'lanes.bin').write_bytes(struct.pack('<I',len(out))+zlib.compress(out,4))
(root/'Reference/Metro/Network.json').write_text(json.dumps(dict(stats),indent=2)+'\n')
print(stats)

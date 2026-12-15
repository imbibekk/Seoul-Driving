"""Compile elevated services on connected station pairs in the supplied OSM extract."""
import math,sys,json,struct,hashlib,zlib
from pathlib import Path
import numpy as np,shapely as g
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';ref=root/'Reference/Metro'
src=Path(sys.argv[1])/'public/data/seoul-subway.json'
network=json.loads(src.read_bytes());glyphs=json.loads((ref/'Shopfronts.json').read_bytes())['glyphs']
world=(db/'world.bin').read_bytes()
dem=np.frombuffer(world,'<f4',offset=len(world)-841*721*4).reshape(721,841)
x0,y0,step,_,_=struct.unpack_from('<5i',world,len(world)-841*721*4-20)
def ground(x,y):
 a=(x-x0)/step;b=(y-y0)/step;i=int(a);j=int(b);a-=i;b-=j
 return (1-b)*((1-a)*float(dem[j,i])+a*float(dem[j,i+1]))+b*((1-a)*float(dem[j+1,i])+a*float(dem[j+1,i+1]))
def smooth(y,s):
 r=math.ceil(s*3);w=np.exp(-.5*(np.arange(-r,r+1)/s)**2)
 return np.convolve(np.pad(y,r,mode='reflect',reflect_type='odd'),w/w.sum(),'valid')
def distance(x):return np.r_[0,np.linalg.norm(np.diff(x[:,:2],axis=0),axis=1).cumsum()]
routes=[('2','잠실나루 강변 구의 건대입구 성수 뚝섬','Jamsillaru|Gangbyeon|Guui|Konkuk Univ.|Seongsu|Ttukseom'),('2','대림 구로디지털단지 신대방','Daerim|Guro Digital Complex|Sindaebang'),('4','불암산 상계 노원 창동','Buramsan|Sanggye|Nowon|Chang-dong')]
out=bytearray();report=dict(source=network['source'],file=src.name,sha256=hashlib.sha256(src.read_bytes()).hexdigest(),corridors=[])
def put(fmt,*args):out.extend(struct.pack('<'+fmt,*args))
put('ii',0x5241494c,len(routes))
# Protect the full walking corridor on both sides including curved approaches to the counter.
walks=[g.LineString(job['path']).buffer(3.05) for job in json.loads((ref/'Shift.json').read_bytes())]
restrictions={}
for line,names,en in routes:
 names=names.split();L=network['lines'][line];pts=[]
 for a,b in zip(names,names[1:]):
  q=L['links'][a+'|'+b];assert all(p[2:]==[2,13] for p in q)
  assert not pts or q[0][:2]==pts[-1]
  pts.extend(p[:2] for p in q[bool(pts):])
 # Links follow one of two surveyed alignments. Fit the axis between the two track centrelines.
 xy=np.array(pts);d=distance(xy);station_xy=xy.copy()
 s=np.linspace(-120,d[-1]+120,1+round((d[-1]+240)/2))
 pad=np.vstack((xy[0]+(xy[0]-xy[1])*145/d[1],xy,xy[-1]+(xy[-1]-xy[-2])*145/(d[-1]-d[-2])))
 xy=np.stack([smooth(np.interp(s,np.r_[-145,d,d[-1]+145],col),7) for col in pad.T],axis=1)
 # Smooth the sampled centreline across joints while retaining stops to within a few metres.
 offsets=np.zeros(len(xy));tangent=np.gradient(xy,axis=0);right=tangent[:,::-1]*[-1,1]/np.linalg.norm(tangent,axis=1)[:,None]
 opposing=[]
 for t in network['tracks']:
  if t['line']==line and t['kind']==2:opposing.append(g.LineString(np.array(t['points'])[:,:2]))
 rawPoints=g.points(xy)
 for rail in opposing:
  dist=g.distance(rail,rawPoints);k=np.flatnonzero((dist>2.8)&(dist<5.8))
  proj=g.get_coordinates(g.line_interpolate_point(rail,g.line_locate_point(rail,rawPoints[k])))
  dx=((proj-xy[k])*right[k]).sum(axis=1);good=abs(dx)>2.6
  offsets[k[good]]=dx[good]*.5
 xy+=smooth(offsets,20)[:,None]*right
 arc=distance(xy);spine=g.LineString(xy);ground_z=np.array([ground(*p) for p in xy])
 stops=[]
 for name,latin in zip(names,en.split('|')):
  p=g.Point(L['stations'][name]);at=spine.project(p);err=p.distance(spine)
  stops.append(dict(name=name,label=latin,chainage=round(at,3),input_xy=L['stations'][name],offset=round(err,2)))
 # Find road deck clearances, any station shells or other generated roofs and avoid placing piers in traffic.
 candidate=[];surface=[];roads=[]
 for file in db.glob('*[0-9]_*[0-9].bin'):
  u,v=[int(i)*1000 for i in file.stem.split('_')]
  if spine.distance(g.box(u,v,u+1000,v+1000))>150:continue
  raw=zlib.decompress(file.read_bytes()[4:]);pos=50816
  def get(fmt):
   global pos
   item=struct.unpack_from('<'+fmt,raw,pos);pos+=struct.calcsize('<'+fmt);return item
  for idx in range(get('i')[0]):
   h,kind,n,verts,tri=get('fiiii');m=get('i')[0];pos+=4*(n-1)
   outline=np.frombuffer(raw,'<f4',count=m*2,offset=pos).reshape(-1,2);pos+=verts*8+tri*4
   centre=(outline.max(0)+outline.min(0))*.5
   if spine.distance(g.Point(centre))>np.linalg.norm(centre-outline.min(0))+12:continue
   poly=g.Polygon(outline);dist=spine.distance(poly)
   if dist<10:candidate.append((u//1000,v//1000,idx,centre,poly,h,dist))
  for idx in range(get('i')[0]):
   w,flags,lanes,n=get('fiii');p=np.frombuffer(raw,'<f4',count=n*3,offset=pos).reshape(-1,3);pos+=12*n
   if flags&1:continue
   r=g.LineString(p[:,:2])
   if r.distance(spine)>w/2+23:continue
   roads.append(r.buffer(w*.5+1.26))
   if flags&2:
    for a,b in zip(p,p[1:]):
     edge=g.LineString([a[:2],b[:2]])
     if edge.distance(spine)>w*.5+6 or edge.length<.1 or min(a[2],b[2])<-900:continue
     q=np.where(g.distance(rawPoints,edge)<w*.5+5)[0];t=g.line_locate_point(edge,rawPoints[q],normalized=True)
     ground_z[q]=np.maximum(ground_z[q],a[2]+(b[2]-a[2])*t-5.2)
 z=ground_z+13.
 for _ in range(2):
  for k in range(1,len(z)):z[k]=max(z[k],z[k-1]-.048)
  z=z[::-1].copy()
 z=smooth(z,20)
 for x,y,idx,centre,poly,h,dist in candidate:
  a=spine.project(g.Point(centre));top=np.interp(a,arc,z)
  limit=(top-ground(*centre))-3.7
  if (dist<5.8 or min(abs(a-r['chainage']) for r in stops)<80) and h>limit:
   restrictions[x,y,idx]=max(3.5,limit)
 # Place paired bents over major streets if no centre post is possible.
 tree=g.STRtree(roads+walks+[p.buffer(1.3) for _,_,_,_,p,_,_ in candidate]);pillars=[]
 def clear(q):return not len(tree.query(g.Point(q),predicate='intersects'))
 for preferred in np.arange(12,arc[-1]-5,36):
  for shift in [0,-4,4,-8,8,-12,12]:
   j=int(np.argmin(abs(arc-preferred-shift)));p=xy[j];v=right[j]
   if clear(p):pillars.append([round(float(arc[j]),3),0.,0.]);break
  else:
   def find(sign):return next((k*sign for k in range(5,30) if clear(p+k*sign*v)),None)
   alternatives=[]
   for shift in [0,-4,4,-8,8,-12,12]:
    j=int(np.argmin(abs(arc-preferred-shift)));p=xy[j];v=right[j]
    x,y=find(-1),find(1)
    for side in (x,y):
     if side and abs(side)<=11:alternatives.append((65+abs(shift)+abs(side),round(float(arc[j]),3),float(side),float(side)))
    if x and y:alternatives.append((abs(shift)*.75+y-x,round(float(arc[j]),3),float(x),float(y)))
   if alternatives:pillars.append(list(min(alternatives)[1:]))
 coords=np.column_stack((xy,z))[::2]
 if len(xy)%2==0:coords=np.vstack([coords,[*xy[-1],z[-1]]])
 diff=np.diff(coords,axis=0);ds=np.linalg.norm(diff[:,:2],axis=1)
 bend=np.diff(np.unwrap(np.arctan2(diff[:,1],diff[:,0])))/ds[1:]
 print(line,names,round(arc[-1]),'station errors',[p['offset'] for p in stops],'max grade',max(abs(diff[:,2]/ds)).round(3),'Rmin',round(1/max(abs(bend))),'pillars',len(pillars),'roofs',len(restrictions))
 put('iiii',int(line),len(coords),len(stops),len(pillars));out+=coords.astype('<f4').tobytes()
 for r in stops:
  put('fi',r['chainage'],len(r['name']))
  for c in r['name']:put('i',glyphs.index(c))
 for p in pillars:put('fff',*p)
 report['corridors'].append(dict(line=line,colour=L['colour'],stops=stops,piers=pillars,route_m=round(stops[-1]['chainage']-stops[0]['chainage'],2),track_xyz=coords.round(3).tolist()))
put('i',len(restrictions))
for k,h in sorted(restrictions.items()):put('iiif',*k,h)
report['roof_adjustments']=[[*k,round(h,2)] for k,h in sorted(restrictions.items())]
(ref/'Rail.json').write_text(json.dumps(report,ensure_ascii=False,separators=(',',':')))
(db/'rail.bin').write_bytes(out)

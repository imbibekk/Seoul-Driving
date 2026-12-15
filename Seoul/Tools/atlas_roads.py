"""Use municipal paint boundaries only when the current game crossing and a compatible road agree."""
from atlas_lib import *
import io,zipfile,shapefile,pyproj
archive,sv=map(Path,sys.argv[2:]);z=zipfile.ZipFile(archive);sub=zipfile.ZipFile(io.BytesIO(z.read(next(i for i in z.namelist() if i.startswith('A004_A')))))
r=shapefile.Reader(**{k:io.BytesIO(sub.read('A004_A.'+k)) for k in ['shp','dbf','shx']},encoding="cp949")
tr=pyproj.Transformer.from_crs(5186,4326,always_xy=True)
assert pyproj.CRS.from_wkt(sub.read('A004_A.prj').decode()).to_epsg()==5186
pts=[];keys=[]
for t in tiles:
 b=zlib.decompress((db/(t+'.bin')).read_bytes()[4:]);p=50816
 def num():
  global p
  n=struct.unpack_from('<i',b,p)[0];p+=4;return n
 for _ in range(num()):
  nr,nv,nt=struct.unpack_from('<3i',b,p+8);p+=20+nr*4+nv*8+nt*4
 for _ in range(num()):p+=16+12*struct.unpack_from('<i',b,p+12)[0]
 p+=0
 nt=num();p+=nt*12
 for i in range(num()):
  x,y,typ=struct.unpack_from('<fff',b,p);p+=12
  if typ<=2:pts.append((x,y));keys.append((t,i))
 assert len(b)==p
roads,ll,ww,rt=roadIndex();points=g.points(pts);pt=g.STRtree(points)
P=[];ids=[]
for item in r.iterShapeRecords(fields=['MGRNU','STAT_CDE']):
 if item.record.STAT_CDE!='001' or len(item.shape.parts)!=1 or len(item.shape.points)<4:continue
 x,y=tr.transform(*np.asarray(item.shape.points).T);a=g.Polygon(np.column_stack(((x-126.977)*111320*math.cos(math.radians(37.574)),(37.574-y)*111320)))
 if a.is_valid and 7<a.area<620:P.append(a);ids.append(item.record.MGRNU)
P=np.array(P);rect=g.oriented_envelope(P);C=g.centroid(rect)
xref=read(cache/'xref.json')
active=g.points(np.frombuffer((db/'crossings.bin').read_bytes(),'<f4',offset=8).reshape(-1,9)[:,:2])
walk=g.STRtree(active)
orig=g.points([v[0] for v in xref.values()]);new=g.points([v[1] for v in xref.values()])
a,b=pt.query_nearest(orig,max_distance=.016,all_matches=False)
dbid=list(xref);byid={key:i for i,key in enumerate(ids)}
refs={dbid[j]:int(k) for j,k in zip(a,b)}
moved=[];matches=[]
def locate(point):
 h=rt.nearest(point)
 road=ll[h];u=axis(road,road.project(point))
 return h,road,u
for j,k in zip(a,b):
 name=dbid[j];p=new[j];v=np.array(p.coords[0]);t,i=keys[k]
 if not keep(v) or tile(v)!=t:continue
 d=district(v)
 if d<0:continue
 h,road,di=locate(p)
 if ww[h]<2 or road.distance(p)>min(2.55,ww[h]*.69):continue
 o=points[k];oh,old,du=locate(o)
 if old.distance(o)<1.4 and abs(di@du)<.87:continue
 def snap(l,r):return l.interpolate(l.project(r))
 om=snap(old,o);nm=snap(road,p)
 # Keep scripted walks, kerb waiting positions and active traffic phases together.
 if len(walk.query(om,predicate='dwithin',distance=1.15)) and nm.distance(om)>1.05:continue
 if len(walk.query(nm,predicate='dwithin',distance=3.4)) and nm.distance(om)>1.05:continue
 shape=byid.get(name);accepted=False
 if shape is not None and C[shape].distance(p)<1.75 and P[shape].area>rect[shape].area*.84:
  corners=np.array(rect[shape].exterior.coords[:3]);u,w=np.diff(corners,axis=0)
  if abs(unit(u)@di)>abs(unit(w)@di):w,u=u,w
  w=float(np.linalg.norm(w));length=float(np.linalg.norm(u));u=unit(u)
  if 1.65<w<11 and 3.2<length<47 and abs(di@u)<.30 and .63<length/(2*ww[h])<1.25:
   centre=np.array(C[shape].coords[0]);gap=centre-v
   centre=np.array(nm.coords[0])+di*(gap@di)
   if abs((centre-v)@right(di))+length*.5<=ww[h]+1.9:
    matches.append([t,i,d,name,roads[h][2],xy(centre),u.round(7).tolist(),round(length,3),round(w,3),round(C[shape].distance(p),3),round(P[shape].area/rect[shape].area,4)])
    accepted=True
 if not accepted and nm.distance(om)<.28:continue
 moved.append([t,i,d,name,roads[h][2],xy(o.coords[0]),xy(v),xy(nm.coords[0]),di.round(7).tolist(),round(ww[h],3)])
print('registered',len(xref),'positions',len(moved),'polygons',len(matches),flush=True)
save(out/'Crosswalks.json',dict(input=sha(archive),paired=len(xref),offset_m=np.median(g.get_coordinates(orig)-g.get_coordinates(new),axis=0).round(3).tolist(),fields='tile feature district municipal_id road_way centre along_crossing length width residual rectangularity'.split(),source=len(r),rows=matches,positions=moved))
tags=read(sv/'osm.json')['roads'];turns=read(cache/'turns.json')
sheets=[];arrows=[];pts2=g.points(pts)
shades={'earth':0xa68762,'dirt':0x977655,'unpaved':0x9d8c72,'ground':0x968369,'compacted':0xa79880,'gravel':0xa9a498,'concrete':0xb6b2a7,'paved':0x999895,'asphalt':0x5b6064,'paving_stones':0xb5a698,'sett':0x958e85,'cobblestone':0x8c877e,'rubber':0x985954,'wood':0x8e704f,'sand':0xd8c798,'grass':0x7d9159,'fine_gravel':0xb9af9a,'grass_paver':0x909782}
for t,i,key,w,n,s,flags,kind,name,coords in load('roads'):
 way=str(key);info=tags.get(way,{});extra=turns.get(way,{})
 surf=info.get('surface','')
 if flags&2 or info.get('tunnel') or info.get('covered')=='yes' or info.get('oneway')=='-1':continue
 path=g.LineString(coords);m=path.interpolate(.5,normalized=True).coords[0]
 if not keep(m):continue
 d=district(m)
 if d<0:continue
 if surf in shades and flags&1 and path.length>1:
  sheets.append([t,i,d,key,surf,shades[surf],xy(m),round(path.length,2)])
 if flags&1 or not extra or path.length<23 or not 2.72<=w/n<=4.2:continue
 for flip in (0,1):
  if flags&8 and flip:continue
  spec=extra.get('turn:lanes' if flags&8 else 'turn:lanes:backward' if flip else 'turn:lanes:forward','')
  if not spec or len(spec.split('|'))*(1 if flags&8 else 2)!=n:continue
  L=g.LineString(coords[::-1]) if flip else path
  # Move in from the actual downstream end, excluding the artificial tile boundary.
  if any(abs((v+0.1)%1000-.1)<.098 for v in L.coords[-1]):continue
  for back in (13.,19.,25.):
   if back+5>L.length:continue
   a=L.length-back;p=L.interpolate(a);u=axis(L,a)
   if min(u@axis(L,a+j) for j in [-3,3])<.997 or p.distance(points[pt.nearest(p)])<6:continue
   if any(abs(u@axis(ll[q],ll[q].project(p)))<.9 and ll[q].distance(p)<ww[q]+3.2 for q in rt.query(p,predicate='dwithin',distance=17)):continue
   for lane,v in enumerate(spec.split('|')):
    options={'through':1,'left':2,'right':4}
    vs=v.split(';')
    if not all(k in options for k in vs):continue
    at=np.asarray(p.coords[0])+right(u)*(w*(lane+.5)/n-(w*.5 if flags&8 else 0))
    if keep(at):arrows.append([t,i,d,key,xy(at),u.round(7).tolist(),sum(options[k] for k in set(vs)),spec,lane])
   break
save(out/'RoadFinish.json',dict(surfaces=sheets,arrows=arrows))
print('paths, arrows',len(sheets),len(arrows))

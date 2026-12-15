"""Recover public ground outlines, clip them against road and building geometry and locate observed street furniture."""
from atlas_lib import *
bb,pp,tree=blocks();del bb
rr,ll,ww,rt=roadIndex();print('indices ready',flush=True)
foot=[];planted=[];deck=[]
for t,i,key,w,n,s,flags,typ,name,coords in load('roads'):
 if flags&1:foot.append(g.LineString(coords))
foot=np.array(foot);ft=g.STRtree(foot)
for t in tiles:
 b=zlib.decompress((db/(t+'.bin')).read_bytes()[4:]);p=50816
 def num():
  global p
  n=struct.unpack_from('<i',b,p)[0];p+=4;return n
 for _ in range(num()):
  nr,nv,nt=struct.unpack_from('<3i',b,p+8);p+=20+nr*4+nv*8+nt*4
 for _ in range(num()):p+=16+12*struct.unpack_from('<i',b,p+12)[0]
 n=num()
 if n:planted.extend(np.frombuffer(b,'<f4',n*3,p).reshape(-1,3)[:,:2].tolist())
st=g.STRtree(g.points(planted));items=[];grounds=[];pc=collections.Counter();newtrees=[]
for tag,info,coords in load('sites'):
 if info.get('access') in ('private','no') or info.get('layer','0')!='0' or info.get('level','0')!='0' or info.get('bridge') or info.get('tunnel') or info.get('indoor')=='yes' or info.get('building'):continue
 kind=info.get('leisure');use=info.get('landuse');amenity=info.get('amenity');surface=info.get('surface','');natural=info.get('natural')
 if tag.startswith('n'):
  # Avoid the base game's crossing and transit furniture.
  typ={'bench':1,'waste_basket':2,'drinking_water':3,'bicycle_parking':4}.get(amenity)
  if kind=='picnic_table':typ=5
  if info.get('barrier')=='bollard':typ=6
  if natural=='tree':typ=7
  if not typ:continue
  centre=np.array(coords[0]);p=g.Point(centre)
  if not keep(centre) or (d:=district(centre))<0:continue
  radius=[0,.98,.4,.43,1.,1.29,.19,.65][typ]
  if len(tree.query(p,predicate='dwithin',distance=radius+.27)) or len(st.query(p,predicate='dwithin',distance=2.5 if typ==7 else radius+.27)):continue
  ri=rt.query(p,predicate='dwithin',distance=23)
  if len(ri) and min(g.distance(ll[ri],p)-ww[ri])<radius+.29:continue
  q=ft.nearest(p);ln=foot[q];near=ln.interpolate(ln.project(p))
  if near.distance(p)>18:
   q=rt.nearest(p);ln=ll[q];near=ln.interpolate(ln.project(p))
  if near.distance(p)<.42 and typ not in [6]:continue
  u=axis(ln,ln.project(p))
  if (-right(u))@(np.array(near.coords[0])-centre)<0:u=-u
  bearing=info.get('direction','');source='path'
  if bearing.isdigit() and 0<=int(bearing)<=360:
   u=np.array([math.cos(math.radians(int(bearing))),math.sin(math.radians(int(bearing)))]);source='direction'
  key=tile(centre)
  item=[key,d,tag,typ,xy(centre),u.round(7).tolist(),source,compact(info,['species','genus','direction','material'])]
  if typ==7:newtrees.append(item)
  else:items.append(item)
  continue
 if len(coords)<4 or coords[0]!=coords[-1]:continue
 typ=None
 if kind in ('pitch','playground','garden','fitness_station'):typ=kind
 elif info.get('place')=='square' or info.get('highway')=='pedestrian' and info.get('area')=='yes':typ='plaza'
 elif natural in ('grassland','scrub') or use in ('grass','flowerbed','village_green'):typ='bed'
 elif amenity=='fountain':typ='fountain'
 elif amenity=='parking' and info.get('surface') in ('paved','asphalt','concrete','paving_stones'):typ='parking'
 if not typ:continue
 shape=fits(g.Polygon(coords))
 if shape.geom_type!='Polygon' or shape.area<6 or shape.area>35000 or shape.length>1450:continue
 centre=shape.representative_point().coords[0]
 if not keep(centre) or shape.intersects(g.box(-65,-275,48,425)) or (d:=district(centre))<0:continue
 if typ=='pitch' and info.get('sport') in ['swimming','ice_hockey']:continue
 grounds.append((tag,typ,shape,centre,d,compact(info,['surface','sport','name','leisure','amenity','landuse','place','highway','natural'])))
print('items, trees, sites',len(items),len(newtrees),len(grounds),flush=True)
save(out/'Furniture.json',items);save(out/'Trees.json',newtrees)
colours={'plaza':0xc0bcb2,'bed':0x708956,'garden':0x557949,'pitch':0x578566,'playground':0xc49269,'fitness_station':0x9c735b,'fountain':0x54858b,'parking':0x65686a}
paint={'clay':0xae6550,'grass':0x638655,'asphalt':0x646970,'concrete':0xafafa9,'sand':0xd4bf95,'gravel':0x989087,'paving_stones':0xb8afa4,'rubber':0xa46752,'artificial_turf':0x458764,'tartan':0xb9604a,'wood':0x967054}
sports={'tennis':1,'basketball':2,'soccer':3,'futsal':4,'badminton':5}
# Clip shared edges before drawing. Keep original sport outlines for alignment.
order=['fountain','pitch','playground','fitness_station','garden','bed','plaza','parking']
grounds.sort(key=lambda r:(order.index(r[1]),r[2].area));raw=np.array([r[2] for r in grounds]);overlay=g.STRtree(raw)
surfaces=[];faces=collections.defaultdict(list);courts=[];kept=set()
for j,(tag,typ,shape,centre,d,info) in enumerate(grounds):
 head=tile(centre);poly=shape
 blockers=[]
 ids=tree.query(shape,predicate='intersects')
 if len(ids):blockers.extend(pp[ids])
 ids=rt.query(shape,predicate='dwithin',distance=22)
 if len(ids):
  ids=ids[g.distance(ll[ids],shape)<ww[ids]+.32]
  if len(ids):blockers.extend(g.buffer(ll[ids],ww[ids]+.31,quad_segs=3))
 for k in overlay.query(shape,predicate='intersects'):
  if k<j and k in kept:blockers.append(raw[k])
 if blockers:poly=poly.difference(g.union_all(blockers))
 if poly.area<max(4,shape.area*.36):continue
 rgb=paint.get(info.get('surface'),colours[typ])
 sport=sports.get(info.get('sport'),0) if typ=='pitch' else 0
 if sport in (2,5) and not info.get('surface'):rgb=0x548786
 if sport and shape.area*.994<=poly.area:
  rect=shape.minimum_rotated_rectangle
  if shape.area/rect.area>.968:
   u,w=np.diff(np.array(rect.exterior.coords[:3]),axis=0)
   if np.linalg.norm(w)>np.linalg.norm(u):u,w=w,u
   length,width=np.linalg.norm(u),np.linalg.norm(w)
   if 8<length<131 and 4<width<90 and 1.12<length/width<3.2:
    courts.append([head,d,tag,sport,xy(rect.centroid.coords[0]),unit(u).round(7).tolist(),round(length,3),round(width,3)])
 # Small facets follow the terrain, without a floating planar decal.
 start=len(faces[head]);simp=poly.simplify(.128)
 for part in g.get_parts(simp):
  if part.geom_type!='Polygon' or part.area<1:continue
  parts=[part]
  if part.area>64 or part.length>52:
   x,y,w,h=part.bounds
   if (w-x)*(h-y)>112000:continue
   X,Y=np.meshgrid(np.arange(x,w,7.5),np.arange(y,h,7.5));boxes=g.box(X.ravel(),Y.ravel(),X.ravel()+7.5,Y.ravel()+7.5)
   parts=g.get_parts(g.intersection(part,boxes))
  a=g.get_parts(g.constrained_delaunay_triangles(parts))
  if not len(a):continue
  coords=g.get_coordinates(a).reshape(-1,4,2)[:,:3].reshape(-1,6)
  faces[head].extend((rgb,*v) for v in coords.tolist())
 total=len(faces[head])-start
 if not total:continue
 surfaces.append([head,d,tag,typ,xy(centre),round(shape.area,2),round(poly.area,2),info,start,total]);kept.add(j);pc[typ]+=1
save(out/'Spaces.json',surfaces);save(out/'Courts.json',courts)
for t in tiles:
 (cache/(t+'.faces')).write_bytes(b''.join(struct.pack('<i6f',*r) for r in faces[t]))
print('faces',sum(map(len,faces.values())),len(courts),pc)

"""Bind surveyed entrances, facade observations and named public sites to verified building edges."""
from atlas_lib import *
from PIL import ImageColor
bb,pp,tree=blocks();print('indexed',len(bb),flush=True)
glyphs=read(root/'Reference/Metro/Shopfronts.json')['glyphs']
names={};doors=[];surfaces=[];hits=collections.defaultdict(list);raw={}
def colour(s):
 try:
  r,g1,b=ImageColor.getrgb(s.strip().lower().replace(' ',''))[:3]
  return max(1,(r<<16)|(g1<<8)|b)
 except (ValueError,TypeError):return 0
for tag,info,p in load('sites'):
 if tag[0]=='n':
  if info.get('entrance') in ('yes','main','shop','secondary','staircase','exit') and info.get('level','0') in ('0','1') and info.get('access') not in ('private','no') and keep(p[0]):doors.append((tag,info['entrance'],p[0]))
 elif 'building' in info:
  if any(s in info for s in ['building:colour','building:material','roof:colour','roof:shape','roof:height']):raw[tag]=info
def edges(k):
 poly=pp[k]
 if poly.geom_type!='Polygon':return
 # Match the outward normal used by both shell() and storefront().
 co=np.array(poly.exterior.coords);swap=not poly.exterior.is_ccw
 for j,(a,b) in enumerate(zip(co,co[1:])):
  if swap:a,b=b,a
  length=np.linalg.norm(b-a)
  if length<1.46:continue
  u=unit(b-a);v=-right(u)
  yield (j+1)%(len(co)-1),a,b,u,v,length
def openStrip(k,a,b,radius):
 line=g.LineString([a,b]);return not any(j!=k for j in tree.query(line,predicate='dwithin',distance=radius))
def fmt(a):return [round(float(x),7) for x in a]
for tag,typ,p in doors:
 pt=g.Point(p);ks=tree.query(pt,predicate='dwithin',distance=.75)
 valid=[]
 for k in ks:
  if bb[k][4] in [4,5] or bb[k][3]<2.65:continue
  if pp[k].geom_type!='Polygon' or pp[k].exterior.distance(pt)>.65:continue
  valid.append(k)
 if len(valid)!=1:continue
 k=valid[0];choices=[]
 for j,a,b,u,v,n in edges(k):
  along=(p-a)@u;offset=abs((p-a)@v)
  if offset>.64 or min(along,n-along)<.64:continue
  choices.append((offset,j,a+u*along,u,v,min(along,n-along)))
 if not choices:continue
 gap,j,centre,u,v,side=min(choices,key=lambda q:q[0])
 if not openStrip(k,centre+v*.23,centre+v*1.21,.55) or any(math.dist(centre,q[5])<1.75 for q in hits[k]):continue
 d=district(centre)
 if d<0:continue
 t,i,_,h,*_=bb[k]
 hits[k].append([t,i,d,tag,typ,xy(centre),fmt(u),j,round(min(2.35 if typ=='main' else 1.32,side*1.73),3),round(gap,3)])
save(out/'Doors.json',[q for group in hits.values() for q in group]);print('doorways',sum(map(len,hits.values())),flush=True)
# Select sources which identify a public-facing building, never a home owner's name.
civic=re.compile(r'구청$|시청$|도서관|아트[홀센]|문화(?:회관|센터|원|재단|예술)|미술관|박물관|예술의전당|과학관|전시관|기념관|극장|예술회관|컨벤션|오페라|공연장|갤러리|우체국|주민센터|행정복지센터|시민회관|체육관|체육센터|스포츠센터|복지관|아트홀|문학관|공공청사|청소년수련관|대학교 본관|백화점|운동장|문화관|아트센터|구민회관|의회$|전시장|타워$|문화의집|구민센터')
for k,(t,i,tag,h,kind,fl,known,name,typ) in enumerate(bb):
 if kind in (4,5) or h<3:continue
 rawid=tag.split('-')[0];info=raw.get(rawid)
 if info:
  body=colour(info.get('building:colour',''));roof=colour(info.get('roof:colour',''));mat=info.get('building:material','')
  if body or roof or mat in ('glass','brick','stone','concrete','wood','steel'):
   pt=pp[k].representative_point()
   if not pt.is_empty and keep(pt.coords[0]) and (d:=district(pt.coords[0]))>=0:surfaces.append([t,i,d,tag,body,roof,mat,xy(pt.coords[0])])
 if kind==3 or not known or h<5 or not name or not civic.search(name) or pp[k].geom_type!='Polygon' or pp[k].area<110:continue
 name=re.sub(' +',' ',name.strip())
 if len(name)>20 or not 3<=len(name) or any(c not in glyphs for c in name) or any(x in name for x in ['아파트','빌라','오피스텔','주차','화장실','경비','창고','기계실','주택']):continue
 pc=pp[k].representative_point().coords[0]
 if not keep(pc) or (d:=district(pc))<0:continue
 names[k]=(name,d)
rr,ll,ww,rt=roadIndex()
paths=[];bases=[]
for t,i,tag,w,n,s,flags,kind,name,coords in load('roads'):
 if flags&1 and not flags&2:paths.append(g.LineString(coords))
paths=np.array(paths);pt=g.STRtree(paths)
selected=[];candidates=collections.defaultdict(list)
for k,(name,d) in names.items():
 t,i,tag,h,kind,fl,known,_,typ=bb[k]
 options=[]
 for j,a,b,u,v,length in edges(k):
  if length<max(4.5,len(name)*.39):continue
  mid=(a+b)*.5
  if not openStrip(k,mid+v*.2,mid+v*2.7,1.45):continue
  q=g.Point(mid+v*4.)
  if pp[k].contains(q):continue
  nearest=rt.nearest(q);road=ll[nearest];width=ww[nearest]
  foot=pt.nearest(q);walk=paths[foot]
  rrpos=np.array(road.interpolate(road.project(q)).coords[0]);walkpos=np.array(walk.interpolate(walk.project(q)).coords[0])
  frontage=any(x[7]==j for x in hits[k]);main=any(x[7]==j and x[4]=='main' for x in hits[k])
  isroad=((rrpos-mid)@v)>1 and road.distance(q)<44 and openStrip(k,mid+v,rrpos,.4)
  iswalk=((walkpos-mid)@v)>1 and walk.distance(q)<15 and openStrip(k,mid+v,walkpos,.4)
  if not (isroad or iswalk or frontage):continue
  score=(60 if main else 23 if frontage else 0)+min(27,length)*1.22+(20 if iswalk else 0)+(27-min(23,road.distance(q)) if isroad else 0)
  if not openStrip(k,mid+v*.4,mid+v*8,1.18):score-=27
  options.append((score,j,mid,u,v,length,frontage))
 if not options:continue
 score,j,mid,u,v,length,frontage=max(options,key=lambda q:q[0])
 rec=[t,i,d,tag,name,xy(mid),fmt(u),j,round(length,2),h,fl,bool(frontage)]
 selected.append(rec)
 if length<8 or h<6 or not 1<=fl<=75 or score<25:continue
 for dist in [min(25,max(12,h*.82)),12,19,9,30]:
  eye=mid+v*dist
  if not openStrip(k,mid+v*.21,eye+v*6,1.12) or pp[k].intersects(g.LineString([mid+v*.2,eye+v*6])):continue
  if not keep(eye) or district(eye)!=d:continue
  ids=rt.query(g.Point(eye),predicate='dwithin',distance=20)
  if len(ids) and np.min(g.distance(ll[ids],g.Point(eye))-ww[ids])<1.32:continue
  bonus=22 if any(x in name for x in ['문화','아트','미술','박물관','도서관','구청','예술','기념관']) else 0
  rank=score+bonus+min(23,pp[k].area*.01)-abs(h-dist)*.39
  candidates[d].append([round(rank,2),rec,xy(eye),round(pp[k].area,2)]);break
save(out/'Fronts.json',selected);save(out/'Materials.json',surfaces)
print('public facades',len(selected),'finishes',len(surfaces))
for k,r in enumerate(regions):
 candidates[k].sort(key=lambda v:-v[0]);print(k,r['name'],len(candidates[k]),*[v[1][4] for v in candidates[k][:9]])
save(cache/'choice.json',candidates)

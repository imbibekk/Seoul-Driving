"""Prepare street-level ledgers and roof surfaces by tile. Never fit a slope to an unspecified concrete slab."""
from atlas_lib import *
import gzip
work=Path(sys.argv[2]);proof=root/'Reference/Real';dest=db/'Real'
glyphs=read(root/'Reference/Metro/Shopfronts.json')['glyphs']
def chars(s):return [glyphs.index(c) for c in s] if len(s)<=18 and all(c in glyphs for c in s) else []
def hipped(ring,h,fl,mode,measured):
 # Offset eaves toward the medial region and constrain triangles to the true perimeter, including returns.
 if len(ring)>40 or h>27 or h<2.92:return 0,b''
 poly=g.Polygon(ring)
 if not poly.is_valid or poly.area<12 or poly.area>1900:return 0,b''
 try:
  radius=g.maximum_inscribed_circle(poly,tolerance=.06).length
  if radius<1.18:return 0,b''
  inside=poly.buffer(-radius*.958,join_style=2)
  if inside.is_empty:inside=poly.buffer(-radius*.78,join_style=2)
  if inside.is_empty or not poly.contains_properly(inside):return 0,b''
  rise=min(3.15,radius*(.408 if mode==1 else .31),h*.31)
  if measured:rise=min(rise,h-max(2.55,2.33*fl))
  if rise<.28:return 0,b''
  skirt=poly.difference(inside)
  parts=g.get_parts(g.constrained_delaunay_triangles([skirt,inside]))
  if not len(parts) or len(parts)>180 or abs(g.area(parts).sum()-poly.area)>.005:return 0,b''
  points=g.get_coordinates(parts).reshape(-1,4,2)[:,:3,:].reshape(-1,2)
  z=(g.distance(g.points(points),poly.boundary)>.04)*rise
  if max(z)<.1:return 0,b''
  return (round(rise,4) if measured else 0.),np.column_stack((points,z)).astype('<f4').tobytes()
 except g.errors.GEOSException:return 0,b''
def stream(file):
 for line in file:yield json.loads(line)
def bundles(gen):
 import itertools
 for t,s in itertools.groupby(gen,lambda r:r[0]):yield t,list(s)
def take(gen):
 pairs=iter(bundles(gen));k,rows=next(pairs,(None,[]))
 for t in tiles:
  if t==k:
   yield rows
   k,rows=next(pairs,(None,[]))
  else:yield []
 assert not k
def lookup(k):return read(out/(k+'.json'))
protected={(a['key'],a['index']) for s in ['Heights/Roofs','Courts/Sites'] for a in read(root/'Reference'/(s+'.json'))['sites']}
protected.update((a['building'][0],a['building'][1]) for a in lookup('Visits'))
protected.update((r[0],r[1]) for r in lookup('Materials') if r[5])
doors={(r[0],r[1]):r for r in lookup('Doors')}
districts=[collections.Counter() for _ in regions];summary={};select=collections.defaultdict(list)
records=take(stream(gzip.open(proof/'Records.jsonl.gz','rt',encoding='utf8')))
walls=take(stream((work/'walls').open()))
byblock=take(load('blocks'))
with gzip.open(proof/'Applied.jsonl.gz','wt',encoding='utf8',compresslevel=4) as o:
 for ti,t in enumerate(tiles):
  if ti%100==0:print('Tile',ti,t)
  blocks_t=next(byblock);rows=next(records);fronts=collections.defaultdict(list)
  for w in next(walls):fronts[w[1]].append(w)
  data=bytearray();count=0;counts=collections.Counter()
  for row in rows:
   _,i,tag,h,kind,fl,known,zone,rid,fit,ledger,serial,name,nr,roof,cat,detail,f,height,main,how,date,material=row
   def add(k):
    districts[zone][k]+=1;counts[k]+=1
   add('matched')
   if (t,i) in protected:continue
   block=blocks_t[i];assert (block[2],block[1])==(tag,i)
   actual=height if not known and 2.95<=height<=160 and (not f or 2.35<=height/f<=6.75) else 0
   floors=f if not fl and 1<=f<=99 and 2.1<=(actual or h)/f<=6.75 else 0
   if not known and not actual and 1<=f<=25 and h<30:actual=f*3.25;floors=f
   if actual:add('measured_height' if height==actual else 'storey_height')
   if floors:add('floor_count')
   # Roof height is a design estimate. When the official height is usable it remains the ridge limit.
   cut=0;mesh=b''
   if roof in (1,2,3) and not block[-1] and (kind!=3 or (actual or h)<18):
    cut,mesh=hipped(block[-2],actual or h,f or fl,roof,height>0 and abs(height-(actual or h))<.09)
   if mesh:add('pitched')
   if roof:add(['','tiled','slate','slope','flat','concrete','metal'][roof])
   edge=-1;title=[];digits=[];way=0;aligned=False;at=[]
   if name and nr and main and chars(name) and chars(nr) and (actual or h)-cut>=2.68:
    add('address')
    door=doors.get((t,i))
    options=fronts[i]
    if door:options=[w for w in options if w[2]==door[7]]
    if options:
     wall=max(options,key=lambda w:(w[7]==name,w[9]))
     _,_,edge,mid,u,w,way,street,gap,score=wall
     title=chars(name);digits=chars(nr);aligned=street==name
     add('plates')
     if aligned:add('same_street')
     if door:add('portal')
     # Leave an unobstructed central doorway. Coordinates below are the actual renderer anchor.
     at=xy(np.add(mid,np.multiply(u,min(w*.5-.57,1.56))))
     if mesh and aligned and 2.35<gap<14.5 and 6.1<w<20 and 3.1<h<12.1 and kind==0:
      select[zone].append([score,t,i,at,u,h,mid,name,nr,roof,w,gap])
   if not (roof or title or actual or floors):continue
   add('built')
   count+=1
   data+=struct.pack('<iiffiBBBB',i,edge,actual,cut,len(mesh)//36,roof,floors,len(title),len(digits))
   if title:data+=struct.pack('<2f'+'H'*(len(title)+len(digits)),*at,*title,*digits)
   data+=mesh
   o.write(json.dumps([t,i,zone,ledger,roof,len(mesh)//36,cut,actual,floors,edge,way,aligned,at],separators=(',',':'))+'\n')
  file=dest/(t+'.bin')
  file.write_bytes(struct.pack('<II',0x52454732,count)+data)
  summary[t]=dict(sha256=sha(file),**counts)
save(work/'views.json',select)
save(proof/'Coverage.json',dict(tiles=summary,districts=[dict(name=a['name'],**d) for a,d in zip(regions,districts)],total=sum(districts,collections.Counter())))
print(sum(districts,collections.Counter()),{k:len(v) for k,v in select.items()})

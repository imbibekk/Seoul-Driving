"""Reconcile geodetic trees with paved space, avoiding stairs, roads and paths."""
plantings=[]
def street_plantings():
 source=json.loads((out/'trees.json').read_text())
 # The 2026 inventory covers street trees. Keep estimates in the market separate.
 for idx,(name,x,y,z,a) in enumerate(objects):
  if name.startswith('Tree'):plantings.append(dict(slot=idx,source='market layout'))
 footprint=sh.STRtree([sh.Polygon(list(map(local,p))).buffer(0) for p,l,i,k in osm['buildings'] if len(p)>=3])
 keepclear=sh.union_all([walkLanes.buffer(.93),hole.buffer(1.37),
   sh.box(142,-4,146,8),sh.box(128,.9,146,7),sh.box(19,1.6,42,21),
   sh.LineString([(-10.52,4.81),(-7.72,9.7),(-7.72,44.5),(-7.03,56),(-2.86,90.1),(-5.28,99.44)]).buffer(1.17),
   sh.box(-156,-8,-148,298),sh.box(-16,9.23,4,55),sh.box(67,85,77,97)])
 obstacles=[sh.Point(x,y).buffer(1.04) for name,x,y,*_ in objects if name.startswith('Local')]
 obstacles += [sh.Point(x,y).buffer(.94) for x in range(-300,324,24) for y in (-.43,-28.94)]
 obstacles += [sh.Point(x,y).buffer(.78) for x,y in [(-3.68,.315),(-11.71,21.65),(-10.71,84.82),(2.2,88.14),(35,99.96),(50,88.96),(64,99.8),(20,88.94)]]
 obstacles += [sh.Point(x,y).buffer(1.22) for x,y in [(8,101.67),(10.9,89.22),(26,89.22),(41,100.7),(49.2,100.68),(59.69,100.74)]]
 zone=pave.union(red).difference(sh.union_all([keepclear,*obstacles]))
 sh.prepare(zone);sh.prepare(asphalt)
 spots=[(x,y) for n,x,y,*_ in objects if n.startswith('Tree')]
 def choose_position(x,y):
  for step in range(6):
   for j in range(16 if step else 1):
    angle=pi*.5+j*2.748893571891069
    X=x+.33*step*cos(angle);Y=y+.33*step*sin(angle)
    point=sh.Point(X,Y)
    if not zone.contains(point) or asphalt.distance(point)<.64:continue
    if footprint.query(point,predicate='dwithin',distance=1.37).size:continue
    if any(hypot(X-u,Y-v)<2.62 for u,v in spots):continue
    return round(X,4),round(Y,4)
 def add(i,street,k,x,y,src):
  coord=choose_position(x,y)
  if coord is None:
   plantings.append(dict(row=i,source=src,slot=None,reason='clearance'));return
  X,Y=coord;spots.append(coord);z=elev(X,Y)+.152
  kind={'은행나무':'Ginkgo','느티나무':'Zelkova','양버즘나무':'Plane'}.get(k,'Broadleaf')
  count={'Ginkgo':3,'Zelkova':2,'Plane':2,'Broadleaf':1}[kind]
  model='Tree'+kind+str((i*71)%count) if i!=312 else 'TreeGinkgo3'
  plantings.append(dict(row=i if src=='Seoul' else None,source=src,slot=len(objects)))
  objects.append([model,X,Y,z,i*137%360])
 for i,street,k,lon,lat in source['trees']:
  x,y=local(((lon-126.9235)*88355,(37.5555-lat)*110990))
  if k in ('기타','소나무'):
   plantings.append(dict(row=i,slot=None,source='Seoul',reason='species'));continue
  add(i,street,k,x,y,'Seoul')
 # Two canopy flanks visible in the Exit 9 photograph. No row in the workbook.
 for i,x in [(312,-6.07),(314,13.78)]:add(i,'양화로','은행나무',x,.33,'Exit 9 photo estimate')
street_plantings()

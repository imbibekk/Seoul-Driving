# Scenery only, outside the drive bounds. The far end of Yanghwa-ro turns
# southeast towards Sinchon-ro. Follow the two recorded carriageways.
group='SinchonApproach'
fringe=sh.box(345,-128,565,184)
roads=[sh.box(345,-28.35,392,-.9)]
for pts,w,n,one,id,kind,bridge in osm['roads']:
 path=sh.LineString([local(q) for q in pts])
 if not path.intersects(fringe) or kind not in ('primary','secondary','residential','tertiary'):continue
 roads.append(path.buffer(10.4 if kind=='primary' else max(3,w/2)))
 if kind=='primary':
  for k in range(0,int(path.length)-3,8):
   a,b=path.interpolate(k).coords[0],path.interpolate(k+3).coords[0]
   if fringe.contains(sh.Point(*a)):ribbon('Stripe',*a,*b,.18,.083)
shape=sh.union_all(roads).intersection(fringe)
for x in range(345,565,10):
 for y in range(-128,183,8):
  cell=sh.box(x,y,x+10,y+8)
  surface('Asphalt',cell.intersection(shape),0,5)
  surface('Pavers',cell.difference(shape),.14,3.2)
for x,y in [(351,-14.34),(378,-14.34),(401,-14.23),(426,-3),(448,14),(467,43)]:
 z=elev(x,y)
 rod('Steel',(x,y,z),(x,y,z+9.78),.141,8)
 box('Steel',x,y,z+9.65,.33,5.42,.21)
 for k in [-2.45,2.45]:
  box('LED',x,y+k,z+9.55,.56,1.17,.11)

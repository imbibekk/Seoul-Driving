# Directed streets and separate pedestrian links from the same way vertices.
with (dst/'network.csv').open('w') as f:
 for pts,width,name,oneway,i,k,bridge in osm['roads']:
  if k=='busway':continue
  mode=0 if k in ('cycleway','pedestrian','footway','path') else 1 if oneway else 2
  xy=[local(q) for q in pts]
  for a,b in zip(xy,xy[1:]):
   if max(a[0],b[0])< -344 or min(a[0],b[0])>329 or max(a[1],b[1])< -242 or min(a[1],b[1])>399:continue
   piece=sh.LineString([a,b]).intersection(sh.box(-344,-242,329,399))
   if piece.length>.12:
    f.write(','.join(f'{v:.2f}' for pt in piece.coords for v in pt)+f',{mode}\n')

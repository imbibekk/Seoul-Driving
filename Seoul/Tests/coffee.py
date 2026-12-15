"""Check the placed cafe, compiled footprint, entrance and upstream business row."""
import sys,json,struct,zlib,math,hashlib,re
from pathlib import Path
import numpy as np,shapely as geo
root=Path(__file__).resolve().parents[1]
data=root/'Content/Metro'
folder=root/'Reference/Cafes'
def load(p):return json.loads(p.read_bytes())
rows=load(folder/'Places.json')
areas=load(folder/'Districts.json')['districts']
glyphs=load(root/'Reference/Metro/Shopfronts.json')['glyphs']
code=(root/'Source/Seoul/Private/CoffeePlaces.inl').read_text().splitlines()
assert len(code)==len(rows)==len(areas)==25 and len({r['label'] for r in rows})==25
for i,(row,area) in enumerate(zip(rows,areas)):
 assert row['district']==area['name'] and row['number']==i+1
 key=row['tile']
 params=list(map(float,code[i].split(',TEXT')[0].strip().lstrip('{').split(',')))
 assert params==[int(c) for c in key.split('_')]+[row['block'],row['sign'],row['edge'],i,*row['at'],*row['axis'],row['width']]
 assert code[i].endswith('TEXT("'+row['label']+'")},')
 ref=row['source']
 if len(sys.argv)>1:
  raw=load(Path(sys.argv[1])/'public/data/seoul-pois'/ref['file'])[ref['row']]
  assert raw==[*ref['position'],ref['name'],'cafe',ref['floor']]
 assert math.isclose(row['offset_m'],math.dist(row['at'],ref['position']),abs_tol=.00051)
 t=(data/'Frontages'/f'{key}.bin').read_bytes();off=8
 for _ in range(row['sign']+1):
  b,x,y,u,v,w,f,k,n=struct.unpack_from('<i5fBBB',t,off)
  off+=27
  name=''.join(glyphs[a] for a in struct.unpack_from('<%dH'%n,t,off))
  off+=2*n
 assert [x,y]==row['at'] and [u,v]==row['axis'] and w==row['width']
 assert b==row['block'] and k==1 and f==1 and name==row['label']
 assert geo.Polygon(area['ring']).contains(geo.Point(x,y))
 body=zlib.decompress((data/f'{key}.bin').read_bytes()[4:]);off=50820
 for _ in range(b+1):
  height,kind,nrings,npts,ntri=struct.unpack_from('<fiiii',body,off)
  off+=20;pos=off;off+=4*nrings+8*npts+4*ntri
 ends=struct.unpack_from('<%di'%nrings,body,pos)
 coords=np.frombuffer(body,'<f4',2*npts,pos+4*nrings).reshape(npts,2)
 rings=[coords[a:z] for a,z in zip((0,)+ends,ends)]
 block=geo.Polygon(rings[0],rings[1:])
 k=row['edge']
 assert geo.LineString([rings[0][k-1],rings[0][k]]).distance(geo.Point(x,y))<.003
 def pt(a,d):return x-u*a-v*d,y-v*a+u*d
 assert block.contains(geo.Polygon([pt(-3.68,.018),pt(3.68,.018),pt(3.68,6.7),pt(-3.68,6.7)]))
 assert block.disjoint(geo.LineString([pt(0,-2.85),pt(0,-.015)]))
print('Validated 25 district polygons, sign labels, source offsets and room footprints', 'with the original cafe entries' if len(sys.argv)>1 else 'from stored records')
print('Max entrance offset from source point',max(r['offset_m'] for r in rows),'m')

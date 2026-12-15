"""Offline integrity and seam test for the included 1 km tiles. Requires Python 3."""
from pathlib import Path
import struct, zlib, json, collections, math
root=Path(__file__).resolve().parents[1]
dst=root/'Content/Metro'
report=json.loads((root/'Reference/Metro/data.json').read_text())
counter=collections.Counter()
edges={}
for x,y,buildings,roads,trees in report['tiles']:
 src=(dst/f'{x}_{y}.bin').read_bytes()
 data=zlib.decompress(src[4:])
 assert len(data)==struct.unpack_from('<I',src)[0]
 idx=0
 def take(fmt):
  global idx
  values=struct.unpack_from('<'+fmt,data,idx)
  idx+=struct.calcsize('<'+fmt)
  return values
 assert take('Iii')==(0x4d545232,x,y)
 heights=take('10201f')
 assert all(math.isfinite(v) for v in heights)
 edges[x,y]=heights[:101],heights[-101:],heights[::101],heights[100::101]
 assert max(data[idx:idx+10000])<=2
 idx+=10000
 assert take('i')==(buildings,)
 counter['buildings']+=buildings
 for _ in range(buildings):
  h,kind,nr,np,ni=take('fiiii')
  assert 2.79<h<=600 and 0<=kind<=6 and nr>=1 and ni%3==0
  ends=take(f'{nr}i')
  assert ends[-1]==np and min(ends)>=3
  idx+=np*8
  assert max(take(f'{ni}I'))<np
  counter['roof_triangles']+=ni//3
 assert take('i')==(roads,)
 counter['road_fragments']+=roads
 for _ in range(roads):
  width,flags,lanes,n=take('fiii')
  assert n>=2 and 1<=lanes<=8 and 1<=width<=36
  if flags&2:counter['bridge_fragments']+=1
  idx+=n*12
 assert take('i')==(trees,)
 counter['street_trees']+=trees
 idx+=trees*12
 for _ in range(take('i')[0]):
  a,b,code=take('fff')
  assert math.floor(a/1000)==x and math.floor(b/1000)==y
  counter[{1:'crossing',2:'crossing',3:'bus_stop',4:'traffic_signals',5:'street_lamp'}[code]]+=1
 assert idx==len(data),(x,y)
seams=0
for (x,y),(top,bottom,left,right) in edges.items():
 if (x+1,y) in edges:
  assert right==edges[x+1,y][2]
  seams+=1
 if (x,y+1) in edges:
  assert bottom==edges[x,y+1][0]
  seams+=1
assert len(edges)==762 and seams>1400
for name,value in counter.items():assert report['stats'][name]==value,(name,value)
starts=(dst/'index.txt').read_text().splitlines()
assert len(starts)==32 and len(set(s.split('|')[0] for s in starts))==32
for row in starts:
 name,x,y,heading=row.split('|')
 assert (math.floor(float(x)/1000),math.floor(float(y)/1000)) in edges
 assert math.isfinite(float(heading))
print(f'Checked {len(edges)} tiles, {seams} terrain seams and {len(starts)} starts.')
print(dict(counter))

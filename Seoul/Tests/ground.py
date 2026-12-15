"""Validate the 1 m source cover, including samples across every shared tile edge."""
from pathlib import Path
from struct import unpack_from
from zlib import decompress
import numpy as np
d=Path(__file__).resolve().parents[1]/'Content/Metro'
def tiles(p):return {tuple(map(int,i.stem.split('_'))):i for i in p.glob('*[0-9]_*[0-9].bin')}
ground=tiles(d/'Ground')
assert len(ground)==762 and ground.keys()==tiles(d).keys()
edges={};pairs=0;water=green=0
for xy,file in ground.items():
 data=file.read_bytes();raw=decompress(data[4:])
 assert len(raw)==unpack_from('<I',data)[0]==4194304
 mat=np.frombuffer(raw,'u1').reshape(1024,1024,4)
 water+=np.count_nonzero(mat[12:-12,12:-12,1])
 green+=np.count_nonzero(mat[12:-12,12:-12,2])
 x,y=xy
 for dx,dy,a in [(0,1,mat[1011:1013,12:-12]),(0,-1,mat[11:13,12:-12]),(1,0,mat[12:-12,1011:1013]),(-1,0,mat[12:-12,11:13])]:
  dest=(x+dx,y+dy)
  if dest not in ground:continue
  other=edges.pop((dest,xy),None)
  if other is None:edges[xy,dest]=a.copy()
  else:
   assert np.array_equal(other,a),(xy,dest,np.count_nonzero(other!=a))
   pairs+=1
assert not edges and pairs==1442 and green>100000000 and water>20000000
print('Verified',len(ground),'tiles and',pairs,'shared surface boundaries. Water / vegetation samples',water,green)

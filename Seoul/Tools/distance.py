"""Build the 40 m distant backdrop from the same included street tiles."""
from pathlib import Path
import struct,zlib,numpy as np
folder=Path(__file__).resolve().parents[1]/'Content/Metro'
out=bytearray()
tiles=sorted(folder.glob('*[0-9]_*[0-9].bin'))
assert len(tiles)==762
for tile in tiles:
 data=zlib.decompress(tile.read_bytes()[4:])
 magic,x,y=struct.unpack_from('<Iii',data)
 assert magic==0x4d545232
 land=np.frombuffer(data,dtype='u1',count=10000,offset=40816).reshape(100,100)
 count=struct.unpack_from('<i',data,50816)[0]
 i=50820;groups={}
 for _ in range(count):
  h,kind,nr,npnt,ni=struct.unpack_from('<fiiii',data,i)
  i+=20+4*nr
  if 5<h<=39:
   a=np.frombuffer(data,dtype='<f4',count=npnt*2,offset=i).reshape(-1,2)
   lo=a.min(axis=0);hi=a.max(axis=0)
   w,d=hi-lo
   px,py=(hi+lo)*.5
   k=int((float(px)-1000*x)//40),int((float(py)-1000*y)//40)
   if w>4 and d>4 and (k not in groups or h>groups[k][4]):groups[k]=(px,py,min(42,w*1.27),min(42,d*1.27),h)
  i+=npnt*8+ni*4
 out+=struct.pack('<iii',x,y,len(groups))+land[2::4,2::4].tobytes()
 out+=np.array(list(groups.values()),dtype='<f4').tobytes()
(folder/'distance.bin').write_bytes(out)
print('Distant landscape',len(out),'bytes')

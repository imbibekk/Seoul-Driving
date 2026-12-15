"""Resolve halo texels to one common world-space sample, including four-way corners."""
import zlib,struct,numpy as np
def join(out,tiles):
 chunks={}
 for t in tiles:
  x,y=map(int,t.split('_'))
  buf=(out/(t+'.bin')).read_bytes()
  chunks[x,y]=np.frombuffer(zlib.decompress(buf[4:]),dtype='u1').reshape(2,256,256,4).copy()
 for (x,y),q in chunks.items():
  if (x+1,y) in chunks:
   a=q[:,6:250,250:];b=chunks[x+1,y][:,6:250,:6];a[:]=b[:]=(a.astype('u2')+b+1)//2
  if (x,y+1) in chunks:
   a=q[:,250:,6:250];b=chunks[x,y+1][:,:6,6:250];a[:]=b[:]=(a.astype('u2')+b+1)//2
 corners={}
 for (x,y),q in chunks.items():
  for j in (0,1):
   for i in (0,1):
    corners.setdefault((x+i,y+j),[]).append(q[:,j*250:j*250+6,i*250:i*250+6])
 for group in corners.values():
  if len(group)>1:
   average=np.rint(np.mean(group,axis=0)).astype('u1')
   for q in group:q[:]=average
 for (x,y),q in chunks.items():
  file=out/f'{x}_{y}.bin';tmp=file.with_suffix('.tmp')
  tmp.write_bytes(struct.pack('<I',q.nbytes)+zlib.compress(q.tobytes(),4))
  tmp.replace(file)

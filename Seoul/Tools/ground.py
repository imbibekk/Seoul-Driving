"""Construct one-metre land cover and clearance fields in projected street coordinates."""
from pathlib import Path
import subprocess,struct,zlib,tempfile,json,sys
import numpy as np
root=Path(__file__).resolve().parents[1];dst=root/'Content/Metro';out=dst/'Ground';out.mkdir(exist_ok=True)
src=Path(sys.argv[1])/'public/data/seoul'
with tempfile.TemporaryDirectory() as temp:
 tool=Path(temp)/'ground'
 subprocess.run(['clang++','-std=c++20','-O3',str(root/'Tools/ground.cpp'),'-lz','-o',str(tool)],check=True)
 with subprocess.Popen([str(tool)],cwd=out,stdin=subprocess.PIPE) as proc:
  for file in sorted(dst.glob('*[0-9]_*[0-9].bin')):
   x,y=map(int,file.stem.split('_'))
   raw=zlib.decompress(file.read_bytes()[4:])
   n=50816
   def get(fmt):
    global n
    t=struct.unpack_from('<'+fmt,raw,n);n+=struct.calcsize('<'+fmt);return t
   batch=bytearray()
   def place(kind,extent,count,coords):
    batch.extend(struct.pack('<ifi',kind,extent,count));batch.extend(coords)
   for i in range(get('i')[0]):
    h,k,r,vertices,ni=get('fiiii')
    ends=get('i'*r)
    if k!=5:place(1,h,ends[0],raw[n:n+ends[0]*8])
    n+=vertices*8+ni*4
   for i in range(get('i')[0]):
    w,flags,lanes,count=get('fiii')
    if not flags&2:
     q=np.frombuffer(raw,dtype='<f4',count=3*count,offset=n).reshape(-1,3)
     place(2,w*.5,count,q[:,:2].tobytes())
    n+=count*12
   areas=json.loads((src/file.name.replace('.bin','.json')).read_bytes())['areas']
   for a in sorted(areas,key=lambda a:a['kind']=='water'):
    kind=4 if a['kind']=='water' else 3
    for idx,ring in enumerate([a['ring']]+a.get('holes',[])):
     if len(ring)>=3:place(5 if idx else kind,0,len(ring),np.asarray(ring,dtype='<f4').tobytes())
   proc.stdin.write(struct.pack('<ii',x,y)+batch+struct.pack('<i',0))
  proc.stdin.close()
  assert proc.wait()==0

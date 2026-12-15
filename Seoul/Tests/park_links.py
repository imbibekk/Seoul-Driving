"""Measure horizontal static clearance for every selected practice line against forest stems."""
import sys,math,json,struct,zlib
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[1];base=root/'Reference/Bikes'
racks={r['id']:r for r in json.loads((base/'Stations.json').read_bytes())['stations']}
pairs=json.loads((Path(sys.argv[1]) if len(sys.argv)>1 else base/'Pairs.json').read_bytes())
blocked=[]
for row in pairs:
    p=np.array(racks[row['origin']]['start']);q=np.array(row['end'])
    delta=q-p;length=np.linalg.norm(delta);u=delta/length
    (x0,y0),(x1,y1)=np.floor(np.array([np.minimum(p,q)-3,np.maximum(p,q)+3])/1000).astype(int)
    best=1e6
    for i in range(x0,x1+1):
        for j in range(y0,y1+1):
            f=root/f'Content/Metro/Landscape/{i}_{j}.bin'
            if not f.exists():continue
            raw=zlib.decompress(f.read_bytes()[4:])
            n=struct.unpack_from('<i',raw,12)[0]
            if not n:continue
            data=np.frombuffer(raw,offset=262168,count=n*4,dtype='<u2').reshape(n,4)
            offsets=data[:,:2]/32+[i*1000,j*1000]-p
            along=np.clip(offsets@u,-.53,length+.53)
            d=np.linalg.norm(offsets-along[:,None]*u,axis=1)
            r=data[:,2]/1024*(.084+.0031*(data[:,3]%14))*np.where(data[:,3]>=32768,.236,.289)
            best=min(best,np.min(d-r-.31))
    if best<0:blocked.append(row['district'])
print('Routes overlapping landscape stems on the horizontal plane',blocked)
if len(sys.argv)==1:assert not blocked

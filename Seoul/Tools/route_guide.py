"""Create the offline ride finder from the same ordered stops as the game."""
from pathlib import Path
import json,struct,zlib
import numpy as np
import shapely as g
root=Path(__file__).resolve().parents[1]
d=root/'Content/Metro'
areas=[s.split('|')[0] for s in (d/'index.txt').read_text().splitlines()][:25]
data=zlib.decompress((d/'transit.bin').read_bytes()[4:])
offset=8
trips=[]
prev=None
for i,row in enumerate((d/'services.txt').read_text().splitlines()):
 r,m,seq,q,w,ars,code,start,end,first,last=row.split('|')
 n,j,a,b=struct.unpack_from('<iiff',data,offset);offset+=16
 p=np.frombuffer(data,'<f4',2*n,offset).reshape(-1,2)
 offset+=n*8+j*12
 t=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p.astype(float),axis=0),axis=1))]
 def at(x):return np.array([np.interp(x,t,y) for y in p.T])
 def u(x):
  v=at(x+1.65)-at(x-1.65);return v/np.linalg.norm(v)
 if prev and prev[0:3]==(r,int(seq),q) and np.linalg.norm(prev[3]-at(a))<.3 and prev[4]@u(a)>.995:trips[-1][-1]=i
 prev=r,int(seq)+1,w,at(b),u(b)
 curve=g.LineString(np.vstack([at(a),p[(t>a)&(t<b)],at(b)])).simplify(4)
 path=np.round(np.array(curve.coords)).astype(int).flatten().tolist()
 trips.append([m,ars,code,start,end,int(first),int(last),round(b-a),path,-1])
assert offset==len(data) and sum(trip[-1]>=0 for trip in trips)==2433
page=(root/'Tools/route_guide.html').read_text().replace('___TRIPS___',json.dumps(trips,ensure_ascii=False,separators=(',',':')).replace('</','<\\/')).replace('___AREAS___',json.dumps(areas))
(root.parent/'City-Bus.html').write_text(page)

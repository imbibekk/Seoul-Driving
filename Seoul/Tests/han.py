"""Independently traverse every two-metre cell crossed by every course leg."""
from pathlib import Path
import struct,json,zlib,numpy as np
root=Path(__file__).resolve().parents[1]
data=(root/'Content/Metro/han.bin').read_bytes()
key,x,y,d,w,h,n,m=struct.unpack_from('<8i',data)
assert (key,x,y,d,w,h,m)==(0x48414e32,-16000,-5000,2,17000,7000,15)
points=np.frombuffer(data,'<f4',n*2,32).reshape(n,2).astype('f8')
stops=np.frombuffer(data,'<f4',m,32+8*n)
assert np.all(np.diff(stops)>1000)
o=32+8*n+4*m
def field(shape):
 global o
 a,b=struct.unpack_from('<2i',data,o);o+=8
 assert a==np.prod(shape)
 f=np.frombuffer(zlib.decompress(data[o:o+b]),'u1').reshape(shape);o+=b
 return f
nav=field((h,w));shore=field((1401,3401))
assert o==len(data)
p=(points-[x,y])/d;delta=np.diff(p,axis=0)
g=np.floor(p)
t=np.where(delta>0,g[:-1]+1,g[:-1])-p[:-1]
u=np.divide(t,delta,out=np.ones_like(delta),where=delta!=0).clip(0,1)
fractions=np.sort(np.column_stack((np.zeros(n-1),u,np.ones(n-1))),axis=1)
samples=[p]+[p[:-1]+delta*q[:,None] for q in (.5*(fractions[:,:-1]+fractions[:,1:])).T]
i,j=np.floor(np.vstack(samples)).astype(int).T
assert np.all(nav[j,i]>0)
assert np.all(shore[j//5,i//5]==255)
geo=json.loads((root/'Reference/Metro/Han.json').read_text())
assert abs(np.linalg.norm(delta,axis=1).sum()*d-geo['km']*1000)<.1
assert abs((nav>0).sum()*d*d/1e6-geo['wet_area_km2'])<.0001
assert len(geo['starts'])==m
print(n-1,'course legs on connected water,',geo['km'],'km and',geo['wet_area_km2'],'km²')

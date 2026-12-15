"""Inspect each distant tile and compare every tree centre with full surface data."""
from pathlib import Path
import json,zlib,struct
import numpy as np
from collections import Counter
root=Path(__file__).resolve().parents[1];d=root/'Content/Metro'
ref=json.loads((root/'Reference/Metro/Landscape.json').read_bytes())
h=(d/'basin.bin').read_bytes()
assert struct.unpack_from('<5i',h)==(-45000,-42000,250,361,345)
z=np.frombuffer(h,'<f4',offset=20)
assert z.size==361*345 and np.isfinite(z).all() and z.max()>650
totals=Counter()
files=sorted(d.glob('*[0-9]_*[0-9].bin'))
assert {f.name for f in files}=={f.name for f in (d/'Landscape').glob('*.bin')}
for f in files:
 x,y=map(int,f.stem.split('_'))
 pack=(d/'Landscape'/f.name).read_bytes()
 data=zlib.decompress(pack[4:])
 assert struct.unpack_from('<I',pack)[0]==len(data)
 magic,i,j,nt,nb,nr=struct.unpack_from('<Iiiiii',data)
 assert (magic,i,j)==(0x53554d31,x,y)
 assert len(data)==24+262144+8*nt+28*(nb+nr)
 lo=np.frombuffer(data,'u1',262144,24).reshape(256,256,4)
 hi=np.frombuffer(zlib.decompress((d/'Ground'/f.name).read_bytes()[4:]),'u1').reshape(1024,1024,4)
 assert np.array_equal(lo,((hi[0::4,0::4].astype('u2')+hi[0::4,3::4]+hi[3::4,0::4]+hi[3::4,3::4]+2)//4).astype('u1'))
 a,b,height,tag=np.frombuffer(data,'<u2',4*nt,24+262144).reshape(nt,4).T
 assert (a<32000).all() and (b<32000).all() and (height>7*1024).all() and (height<15*1024).all()
 wall,water,green,road=hi[b//32+12,a//32+12].T
 assert (wall>=96).all() and (water==0).all() and (green>128).all() and (road>=89).all()
 offset=24+262144+8*nt
 blocks=np.frombuffer(data,'<f4',7*nb,offset).reshape(nb,7)
 # The compiler insets horizontal dimensions by 4 percent.
 assert np.isfinite(blocks).all() and (blocks[:,2:4]>=2.75*.96-1.e-5).all() and (blocks[:,4]>=3.5).all()
 if (x,y)==(-4,6):
  near=np.hypot(blocks[:,0]+3242.255,blocks[:,1]-6028.14)
  assert (blocks[near<95,4]<200).all()
  assert np.count_nonzero((near<95)&(blocks[:,4]==18.5))>=1
 assert (blocks[:,6].copy().view('u4')<88).all()
 spans=np.frombuffer(data,'<f4',7*nr,offset+28*nb).reshape(nr,7)
 assert np.isfinite(spans).all() and (spans[:,6]>=1).all() and (spans[:,6]<=36).all()
 totals.update(tiles=1,trees=nt,pine=int((tag>>15).sum()),buildings=nb,bridge_spans=nr)
assert totals['tiles']==762
for k,n in totals.items():assert ref[k]==n
print('Verified coverage at 4 m, oriented boxes, bridge segments and tree clearance',dict(totals))

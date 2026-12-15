"""Verify the packaged alignment against reference stops. Measure shell clearance at 25 cm intervals."""
from pathlib import Path
import json,struct,numpy as np
root=Path(__file__).resolve().parents[1];report=json.loads((root/'Reference/Metro/Rail.json').read_bytes())
import shapely as g
paths=[g.LineString(j['path']) for j in json.loads((root/'Reference/Metro/Shift.json').read_bytes())]
walking=g.STRtree(paths)
data=(root/'Content/Metro/rail.bin').read_bytes();ptr=0
def get(fmt):
 global ptr
 v=struct.unpack_from('<'+fmt,data,ptr);ptr+=struct.calcsize('<'+fmt);return v
assert get('ii')==(0x5241494c,3)
glyphs=json.loads((root/'Reference/Metro/Shopfronts.json').read_bytes())['glyphs']
for item in report['corridors']:
 line,n,m,k=get('4i')
 p=np.frombuffer(data,'<f4',n*3,ptr).astype(float).reshape(n,3);ptr+=n*12
 assert str(line)==item['line'] and len(item['stops'])==m and len(item['piers'])==k
 assert np.max(abs(p-np.asarray(item['track_xyz'])))<.002
 delta=np.diff(p,axis=0);dist=np.linalg.norm(delta[:,:2],axis=1);arc=np.r_[0,dist.cumsum()]
 assert np.min(dist)>1.5 and np.max(abs(delta[:,2]/dist))<.025
 def at(s):return np.array([np.interp(s,arc,c) for c in p.T]).T
 def right(s):
  t=at(s+5)-at(s-5)
  return t[:,[1,0,2]]*[-1,1,0]/np.linalg.norm(t,axis=1)[:,None]
 stations=[]
 for i in item['stops']:
  s,length=get('fi');stations.append(s)
  assert ''.join(glyphs[idx] for idx in get(str(length)+'i'))==i['name']
  assert np.linalg.norm(at(s)[:2]-i['input_xy'])<2.7
 assert min(np.diff(stations))>750
 piers=np.array([get('fff') for _ in range(k)])
 assert (np.diff(piers[:,0])>6).all()
 for y in (1,2):
  centres=(at(piers[:,0])+right(piers[:,0])*piers[:,y,None])[:,:2]
  pairs=walking.query(g.points(centres),predicate='dwithin',distance=3.)
  assert not pairs.size,('Support inside a delivery route',pairs)
 s=np.arange(stations[0]-50,stations[-1]+50,.25)
 gap=2.;wire=2.;vertical=0.
 for side in (-1,1):
  def rail(s):return at(s)+side*right(s)*2.32
  a=rail(s-6.54);b=rail(s+6.54)
  centre=(a+b)*.5;direction=(b-a)/np.linalg.norm(b-a,axis=1)[:,None]
  for x in (-9.72,-6.42,-2.14,0.,2.14,6.42,9.72):
   pos=centre+direction*x
   edge=((pos-at(s+x))*right(s+x)).sum(axis=1)*side
   gap=min(gap,(4.09-edge-1.585).min());wire=min(wire,(edge-1.585-.095).min())
   vertical=max(vertical,abs(pos[:,2]-at(s+x)[:,2]).max())
 print(item['stops'][0]['label'],len(s)*2,'samples. Min lateral space to platform, central mast and max vertical deviation in metres',np.round([gap,wire,vertical],4))
 assert gap>.015 and wire>.38 and vertical<.04
count=get('i')[0];assert count==len(report['roof_adjustments'])
for h in report['roof_adjustments']:assert np.max(abs(np.array(get('iiif'))-h))<.006
assert ptr==len(data)

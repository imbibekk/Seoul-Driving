"""Fit oriented mechanical pads and 25 fictional sky gardens to the local city mesh.
Only the measured polygons, source annotations and model heights describe actual sites.
"""
from pathlib import Path
import numpy as np, shapely as sh
import json,struct,zlib,math,sys,hashlib
from collections import Counter,defaultdict
root=Path(__file__).resolve().parents[1]
metro=root/'Content/Metro'
meta=root/'Reference/Heights'
dest=metro/'Heights'
def read(p):return json.loads(Path(p).read_bytes())
tiles=read(root/'Reference/Metro/data.json')['tiles']
skip={(r['key'],r['index']) for r in read(root/'Reference/Courts/Sites.json')['sites']}
sizes=[(4.5,3.7),(8.5,5.5),(14.8,9.8),(23.,16.)]
record=struct.Struct('<i4fiiif')
def buildings(key):
 data=zlib.decompress((metro/(key+'.bin')).read_bytes()[4:])
 n=struct.unpack_from('<i',data,50816)[0];offset=50820
 for i in range(n):
  h,k,nr,np_,ni=struct.unpack_from('<fiiii',data,offset);offset+=20
  end=struct.unpack_from('<i',data,offset)[0]
  offset+=4*nr
  yield i,h,k,nr,data[offset:offset+8*end]
  offset+=8*np_+4*ni
def box(pt,u,w,h):
 v=np.stack([-u[:,1],u[:,0]],1)
 a=u*w*.5;b=v*h*.5
 return sh.polygons(np.stack([pt-a-b,pt+a-b,pt+a+b,pt-a+b],1))
def fit(key,anchors):
 rows=[];bounds=[];mounts=[]
 style=(metro/'Styles'/(key+'.bin')).read_bytes()
 for i,h,k,nr,ring in buildings(key):
  if nr!=1 or k in (3,4,5) or h<6.8 or len(ring)>960 or (key,i) in skip or style[4*i+2]==2:continue
  raw=np.frombuffer(ring,'<f4').reshape(-1,2)
  if len(raw)<3:continue
  rows.append((i,h,k,ring,style[4*i+3]));bounds.append(raw)
 if not rows:return mounts
 poly=sh.polygons(sh.linearrings(np.concatenate(bounds),indices=np.repeat(np.arange(len(bounds)),list(map(len,bounds)))))
 ids=np.flatnonzero(sh.is_valid(poly)&(sh.area(poly)>22.0))
 if not len(ids):return mounts
 polys=poly[ids];sh.prepare(polys)
 with np.errstate(invalid='ignore',divide='ignore'):
  corners=sh.get_coordinates(sh.oriented_envelope(polys)).reshape(-1,5,2)
 assert np.isfinite(corners).all()
 edges=np.diff(corners[:,:3],axis=1)
 lens=np.linalg.norm(edges,axis=-1)
 axis=edges[np.arange(len(edges)),np.argmax(lens,axis=1)]/lens.max(axis=1)[:,None]
 axis[axis[:,0]<0]*=-1
 side=np.stack([-axis[:,1],axis[:,0]],1)
 mid=sh.get_coordinates(sh.centroid(polys))
 inner=sh.get_coordinates(sh.point_on_surface(polys))
 available=np.ones(len(ids),bool)
 elite=np.array([rows[i][1]>=16 and rows[i][2] in (0,1,2) for i in ids])
 for level in (3,2,1,0):
  w,h=sizes[level]
  ix=np.flatnonzero(available&(lens.max(1)>w+.3)&(lens.min(1)>h+.3)&(elite if level==3 else True))
  for move in (0,1,2,3,4,5):
   if not len(ix):break
   here=(mid[ix] if move==0 else inner[ix] if move==1 else mid[ix]+(axis[ix] if move<4 else side[ix])*(1 if move%2==0 else -1)*min(w*.52,6))
   fits=sh.contains(polys[ix],box(here,axis[ix],w+.3,h+.3))
   for j,o in zip(ix[fits],here[fits]):
    i,height,k,ring,paint=rows[ids[j]];u=axis[j]
    seed=zlib.crc32(ring)&0x7fffffff
    shade,plant=anchors.get(ring,(0,0.))
    mounts.append((i,*o,*u,level,seed,shade,plant))
    if level==3 and not shade:options.append((key,i,height,*o,*u,k,ring))
   available[ix[fits]]=False
   ix=ix[~fits]
 return sorted(mounts)
def anchorsFrom(d):
 # Building IDs and nominal plant heights in the supplied src/anchor-roofs.ts
 rules={223158436:(0xb9b2a1,1.7),141957171:(0xc6c4ba,2.1),141957172:(0xaba99f,3.2),141957176:(0xbfc3c0,2.4),233593617:(0xbcb6a7,2.8),332565592:(0x8c9d9e,3.5)}
 return {np.array(b['ring'],'<f4').tobytes():rules[b['id']] for b in read(d/'gwanghwamun.json')['buildings'] if b['id'] in rules}
options=[]
if __name__=='__main__':
 d=Path(sys.argv[1])/'public/data'
 plan={}
 anchors=anchorsFrom(d)
 for n,(x,y,*_) in enumerate(tiles):
  key=f'{x}_{y}'
  plan[key]=fit(key,anchors)
  if n%100==0:print(n,sum(map(len,plan.values())),len(options),flush=True)
 print('linked anchors',[(k,r[0],r[-1]) for k in plan for r in plan[k] if r[-1]])
 from roofpublish import publish
 publish(plan,options,d)

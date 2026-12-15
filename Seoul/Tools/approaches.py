"""Recreate street-light centres, conservative tree points and bike stands for route screening."""
from pathlib import Path
import numpy as np,zlib,struct,math,shapely as g
def furniture(root):
 lamps=[];trees=[];racks=[]
 for file in sorted(root.glob('*[0-9]_*[0-9].bin')):
  buf=zlib.decompress(file.read_bytes()[4:]);off=50816
  def get(fmt):
   nonlocal off
   v=struct.unpack_from('<'+fmt,buf,off);off+=struct.calcsize('<'+fmt);return v
  for _ in range(get('i')[0]):
   height,kind,nr,npnt,ni=get('fiiii');off+=4*nr+8*npnt+4*ni
  for i in range(get('i')[0]):
   width,flags,lanes,count=get('fiii')
   if flags&4 and not flags&1:
    dist=0.;deck=flags&2
    pts=np.frombuffer(buf,dtype='<f4',offset=off,count=count*3).reshape(-1,3)[:,:2].tolist()
    for j,((x,y),(xx,yy)) in enumerate(zip(pts,pts[1:]),1):
     dx,dy=xx-x,yy-y;length=math.hypot(dx,dy)
     if length<=.08:continue
     if (length>22 or deck or (width>=8 and int((dist+length)/29)>int(dist/29))) and (not deck or j%4==0):
      poles=max(1,int(length/31))
      for k in range(poles):
       f=(k+.5)/poles
       d=(width*.5+(0 if deck else .37))*(1 if flags&8 or (k+j+i)%2==0 else -1)/length
       lamps.append((x+dx*f-dy*d,y+dy*f+dx*d))
     dist+=length
   off+=count*12
  n=get('i')[0]
  trees.extend(np.frombuffer(buf,dtype='<f4',offset=off,count=n*3).reshape(-1,3)[:,:2].tolist())
 raw=(root/'stations.bin').read_bytes()
 for id,district,slots,capacity,x,y,bx,by,ux,uy in struct.iter_unpack('<iiiiffffff',raw[108:]):
  def at(a,b):return x+a*ux-b*uy,y+a*uy+b*ux
  w=slots*.415+.09
  racks.append(g.Polygon([at(-w,-.88),at(w,-.88),at(w,.88),at(-w,.88)]))
 return g.STRtree(g.points(lamps+trees)),g.STRtree(racks)
def screen(root,legs):
 posts,docks=furniture(root)
 return {l['idx'] for l in legs if len(posts.query(g.LineString(l['track']),predicate='dwithin',distance=1.63))==0 and len(docks.query(g.LineString(l['track']),predicate='dwithin',distance=1.55))==0}

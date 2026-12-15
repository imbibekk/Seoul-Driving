"""Prefer sheltered long edges with an open view over the surrounding streets."""
from roofsites import *
def move(plan,sites):
 aims={6:(11086,6841),12:(0,-200),13:(992,2525),15:(-3560,5730),21:(11086,6841),23:(-3450,4100),24:(992,2525)}
 for ix,site in enumerate(sites):
  poly=sh.Polygon(site['ring']);sh.prepare(poly)
  x,y=origin=np.array(site['at'])
  facing=np.array(site['direction'])
  target=np.array(aims.get(ix,(0,0)))-origin;target/=np.linalg.norm(target)
  other=np.array([-facing[1],facing[0]])
  best=None;old=box(origin[None,:],facing[None,:],14.9,10.)[0]
  for axis in (facing,other,-other,-facing):
   cross=np.array([-axis[1],axis[0]])
   def project(v):return (np.array(site['ring'])-origin)@v
   fore,side=project(axis),project(cross)
   tx=np.arange(min(0,fore.min()+11.59),fore.max()-11.58,.4)
   ty=np.arange(min(0,side.min()+8.09),side.max()-8.08,1.13)
   pts=origin+np.repeat(np.r_[0,tx],len(ty)+1)[:,None]*axis+np.tile(np.r_[0,ty],len(tx)+1)[:,None]*cross
   pads=box(pts,np.tile(axis,(len(pts),1)),23.23,16.23)
   valid=sh.contains_properly(poly,pads)
   if not valid.any():continue
   pt=pts[valid];pads=pads[valid]
   # Sample the front of the deck along the intended sightline. Prefer a short setback.
   distances=np.arange(11.6,32,.2)
   probe=pt[:,None,:]+distances[None,:,None]*axis
   clear=sh.contains_xy(poly,probe[:,:,0],probe[:,:,1])
   setback=np.where(clear.all(axis=1),32,11.6+np.argmin(clear,axis=1)*.2)
   bg=sh.disjoint(pads,old)
   score=(axis@target)*2.8-(setback-11.6)*1.54-np.abs((pt-origin)@cross)*.037+bg*.22
   k=score.argmax()
   if best is None or score[k]>best[0]:best=score[k],pt[k],axis,round(float(setback[k]-10.56),2),bool(bg[k])
  rank,pt,axis,d,bank=best
  site.update(initial=site['at'],at=pt.tolist(),direction=axis.tolist(),setback=d,bank=bank)
  rows=plan[site['key']]
  k=next(j for j,r in enumerate(rows) if r[0]==site['index'])
  r=rows[k];rows[k]=(r[0],*pt,*axis,*r[5:])
  print('EDGE',ix,d,bank)

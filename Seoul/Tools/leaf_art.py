"""Draw original botanical sprays onto a 4 by 4 atlas, with a separate cutout."""
import random,math
from PIL import Image,ImageDraw
from math import sin,cos
import numpy as np
def write_leaf_atlas(folder):
 seed=random.Random(2800)
 size=512
 pic=Image.new('RGBA',(4*size,4*size),(69,86,37,0))
 for row in range(4):
  for col in range(4):
   tile=Image.new('RGBA',(size,size),(76,101,48,0))
   pen=ImageDraw.Draw(tile)
   def streak(p,q,width):
    pen.line([p,q],(75,66,39),width)
    pen.line([p,q],(136,123,63),1)
   def leaf(origin,angle,length):
    ca,sa=cos(angle),sin(angle)
    def at(u,v):return origin[0]+length*(ca*u-sa*v),origin[1]+length*(sa*u+ca*v)
    shade=seed.uniform(.66,1.27)
    hue=[(116,145,46),(74,115,53),(91,121,44),(97,127,51)][row]
    def tint(t):
     return tuple(min(255,round(t*shade*x)) for x in hue)
    streak(origin,at(.31,0),2)
    if row==0:
     # Bilobed ginkgo fan and fine radiating veins.
     sweep=seed.uniform(.83,1.19)
     edge=[at(.24,0)]
     for i in range(-14,15):
      a=i*sweep/14;v=(.54 if i==0 else .74)+seed.random()*.08
      edge.append(at(.24+v*cos(a),v*sin(a)))
     pen.polygon(edge,tint(1))
     for j,p in enumerate(edge[1:]):pen.line([edge[0],p],tint(1.18 if j%2 else .88),1)
    else:
     for sign in [-1,1]:
      if row==2:pts=[(.2,0),(.19,.38),(.38,.28),(.47,.56),(.53,.34),(.71,.41),(.68,.18),(.99,.01)]
      else:
       pts=[(.17+.83*t/22,(.285 if row==1 else .191)*sin(math.pi*t/22)**.84*(1. if t%2 else .84)) for t in range(23)]
      pen.polygon([at(u,v*sign)for u,v in pts],tint(1 if sign>0 else .82))
      for i in [3,7,11,15,19] if row!=2 else [1,3,5]:
       u,v=pts[i];pen.line([at(max(.17,u-.21),0),at(u,v*sign)],tint(1.13),1)
     pen.line([at(.17,0),at(.98,0)],tint(1.27),1)
   p=(256,508);sprays=[]
   for j in range(8):
    a=(256+(col-1.5)*j*3.1+seed.uniform(-13,13),466-j*52)
    streak(p,a,7-j//2);p=a
    for sign in (-1,1):
     if j==0 or (j>1 and seed.random()<.13):continue
     q=p
     for k in range(3):
      b=(q[0]+sign*(40+seed.uniform(-12,10))*(1-j*.048),q[1]-seed.uniform(5,29))
      streak(q,b,4-k)
      sprays.append((b,sign))
      q=b
   for p,sign in sprays:
    for t in range(3 if row==0 else 4):
     a=seed.uniform(-2.89,.6)
     leaf(p,a if sign>0 else math.pi-a,seed.uniform(33,57) if row==0 else seed.uniform(42,79))
   pic.paste(tile,(size*col,size*row))
 raw=np.array(pic)
 raw[:,:,:3]=np.clip(raw[:,:,:3].astype(float)+np.random.default_rng(12).normal(0,6,(2048,2048,1)),0,255)
 # Each cell has a transparent gutter to isolate mip filtering.
 for i in range(4):
  for j in (0,509):
   raw[:,512*i+j:512*i+j+3,3]=0
   raw[512*i+j:512*i+j+3,:,3]=0
 Image.fromarray(raw[:,:,:3]).save(folder/'Canopy.jpg',quality=94)
 Image.fromarray(raw[:,:,3]).convert('RGB').save(folder/'Canopy_Masks.png')

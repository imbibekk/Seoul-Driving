"""Small layered closed solids for instanced distant pine and oak crowns.
Units are metres at nominal height 10 m. A radial UV field encodes branch shade.
"""
from math import sin,cos,pi
from pathlib import Path
from random import Random
import json,struct
dst=Path(__file__).resolve().parents[1]/'Reference/Metro/Grove'
dst.mkdir(exist_ok=True)
groups={};buf=bytearray()
def triangle(a,b,c):
 buf.extend(struct.pack('<15f',*a,*b,*c))
for name in ('Oak','Pine'):
 pine=name=='Pine'
 rng=Random(1937+pine)
 begin=len(buf)
 def lobe(x,y,z,r,h,n,seed):
  rr=rng.uniform
  a=[];b=[]
  for j in range(n):
   theta=(j+seed)*2*pi/n
   radius=r*rr(.74,1.18)
   a.append((x+radius*cos(theta),y+radius*sin(theta),z-h*rr(.07,.36),j/n,.4+seed*.13))
   b.append((x+radius*.76*cos(theta+.42),y+radius*.76*sin(theta+.42),z+h*rr(.45,.82),j/n,.74+seed*.22))
  bottom=(x,y,z-h*.92,.5,.04)
  top=(x+.17,y-.21,z+h,.5,1.)
  for j in range(n):
   triangle(a[j],a[j-1],bottom)
   triangle(a[j-1],a[j],b[j])
   triangle(a[j-1],b[j],b[j-1])
   triangle(b[j-1],b[j],top)
 # Five tilted umbrella clusters surround the upper leader.
 for i in range(5):
  theta=i*2.4
  r=(1.84 if pine else 2.03)*rng.uniform(.82,1.2)
  lobe(r*cos(theta),r*sin(theta),(5.7 if pine else 5.05)+i*.56,2.02 if pine else 2.42,1.15 if pine else 2.,5,rng.random())
 lobe(.37,-.1,8.58 if pine else 7.8,2.28 if pine else 2.72,1.54 if pine else 2.28,6,rng.random())
 # UV below zero switches to bark in the shared shader.
 for j in range(5):
  def limb(i,t):
   q=i*2*pi/5;w=.185 if t==0 else .098
   return (.28*t+w*cos(q),-.16*t+w*sin(q),-1.2+8.95*t,i/5,-1.-t)
  triangle(limb(j,0),limb(j+1,0),limb(j,1));triangle(limb(j+1,0),limb(j+1,1),limb(j,1))
 groups['Crown'+name]=[['Hill'+name,begin,(len(buf)-begin)//60]]
(dst/'Hongdae.bin').write_bytes(buf)
(dst/'Engine.json').write_text(json.dumps({'groups':groups},indent=2))
print(groups)

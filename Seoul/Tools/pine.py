"""Metric red pine silhouette, bark and crossed sprays at branch tips."""
from pathlib import Path
from math import sin,cos,pi
import json,struct,random
import numpy as np
folder=Path(__file__).resolve().parents[1]/'Reference/Seasons'
rng=random.Random(373);rand=rng.uniform
parts={'Bark':bytearray(),'Twig':bytearray(),'Annual':bytearray()}
def quad(key,a,b,c,d,uv=(0.,0.,1.,1.)):
 x,y,X,Y=uv
 def v(p,u,w):return tuple(p)+(u,w)
 a,b,c,d=v(a,x,y),v(b,X,y),v(c,X,Y),v(d,x,Y)
 parts[key]+=struct.pack('<30f',*a,*b,*c,*c,*d,*a)
def branch(p,q,r,s,n):
 d=q-p;L=np.linalg.norm(d);d=d/L
 a=np.cross(d,[0,1,0]);a/=np.linalg.norm(a);b=np.cross(d,a)
 p=p-.36*r*d;q=q+s*.51*d
 def axis(j):return cos(2*pi*j/n)*a+sin(2*pi*j/n)*b
 for i in range(n):
  u=axis(i);v=axis(i+1)
  quad('Bark' if r>.023 else 'Twig',p+u*r,p+v*r,q+v*s,q+u*s,(r*6*i/n,0,r*6*(i+1)/n,L*.58))
def grow(a,r,h):return np.array([r*cos(a),r*sin(a),h])
def needles(p,a):
 for k in range(6):
  theta=a+k*2.4+rand(-.3,.3)
  l=rand(.34,.69);q=p+grow(theta,l,rand(.23,.52))
  side=grow(theta+pi*.5,.35,rand(-.21,.21))
  x=rng.randrange(4)*.25+.001
  quad('Annual',p-side,p+side,q+side,q-side,(x,.751,x+.248,.999))
p=np.array([0.,0.,-.28])
for k in range(14):
 q=np.array([.21*sin(.347*k),.16*sin(k*.514),1.1+.58*k])
 branch(p,q,.194-.0128*k,.177-.0128*k,12);p=q
 if k<2:continue
 for j in range(5):
  a=k*2.399+j*1.257+rand(-.22,.22)
  reach=(.77+1.61*sin((k-1)*pi/12.5))*rand(.8,1.15)
  if k<5:reach*=.49
  end=p+grow(a,reach*.72,rand(-.28,.29))
  branch(p,end,.047,.024,6)
  for l in (-1,0,1):
   fork=end+grow(a+.84*l,reach*.32,rand(.13,.57))
   branch(end,fork,.021,.009,4)
   if k>=5 or (k==4 and j%2):needles(fork,a+.9*l)
needles(p,1.8)
blob=bytearray();rows=[]
for key,data in parts.items():
 rows.append([key,len(blob),len(data)//60]);blob.extend(data)
(folder/'Hongdae.bin').write_bytes(blob)
(folder/'Engine.json').write_text(json.dumps(dict(groups=dict(RedPine=rows)),indent=2)+'\n')
print(rows)

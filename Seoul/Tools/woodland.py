"""Grow two broadleaf and two pine forms. Near and medium meshes share the same scaffold.
The last level reuses the low-cost closed crowns from the original hill renderer.
"""
from math import cos,sin,pi
from pathlib import Path
import json,random,struct
import numpy as np

root=Path(__file__).resolve().parents[1]/'Reference/Metro'
out=root/'Woodland'
out.mkdir(exist_ok=True)
far=json.loads((root/'Grove/Engine.json').read_bytes())['groups']
payload=bytearray((root/'Grove/Hongdae.bin').read_bytes())
groups={}
tau=pi*2
def offset(a,l,z):return np.array([l*cos(a),l*sin(a),z])
def quad(part,a,b,c,d,x,y,u,v):
    p=(*a,x,y);q=(*b,u,y);r=(*c,u,v);s=(*d,x,v)
    part.extend(struct.pack('<30f',*p,*q,*r,*r,*s,*p))
def limb(p,q,r,s,n):
    d=q-p;length=np.linalg.norm(d);d=d/length
    side=np.cross(d,[0,1,0]);side/=np.linalg.norm(side)
    top=np.cross(d,side)
    p=p-.37*r*d;q=q+.58*s*d
    def ring(i):return side*cos(i*tau/n)+top*sin(i*tau/n)
    for i in range(n):
        u,v=ring(i),ring(i+1)
        quad(wood,p+u*r,p+v*r,q+v*s,q+u*s,r*tau*i/n,0,r*tau*(i+1)/n,length*.72)
def spray(p,a,pitch,length,roll):
    # The atlas grows from bottom to top. Keep the bases anchored in the wind shader.
    side=offset(a+pi/2,cos(roll),0)+offset(a,-sin(pitch)*sin(roll),cos(pitch)*sin(roll))
    side*=length*(.50 if pine else .46)
    q=p+offset(a,length*cos(pitch),length*sin(pitch))
    u=leaves.randrange(4)*.25+.002
    v=(3 if pine else 1+variant)*.25+.002
    quad(green,p-side,p+side,q+side,q-side,u,v+.246,u+.246,v)
def grow():
    rnd=random.Random(9041+pine*197+variant*811).uniform
    # Buttress flare and the winding spine of the trunk.
    start=np.array([0.,0.,-1.14])
    r=.36 if pine else .45
    if close:
        for j in range(7):
            a=j*tau/7+variant
            limb(np.array([0.,0.,.51]),offset(a,.65,-.15),.156,.048,6)
    count=12 if pine else 9
    for j in range(count):
        f=j/(count-1)
        z=.23+f*(8.65 if pine else 8.06)
        bend=(.08+.24*variant)*f
        end=offset(j*.563,bend,z)+offset(.81+variant*2,f*.52,0)
        s=(.218 if pine else .273)*(1-.85*f)
        limb(start,end,r,s,11 if close else 5)
        start=end;r=s
        if z<2.15:continue
        for k in range(3):
            a=j*2.39+k*tau/3+rnd(-.22,.22)
            length=(3.54 if pine else 3.28)*(1.-f**3.7)*rnd(.75,1.16)+.16
            rise=rnd(.3,.83) if pine else rnd(.94,1.87)*(1.-f**3)*1.26+.27
            joint=end+offset(a,.54*length,rise*(.22 if pine else .63))
            tip=joint+offset(a+rnd(-.23,.23),.46*length,rise*(.78 if pine else .37))
            thick=.034+.076*(1-f)
            if close:
                limb(end,joint,thick,thick*.65,7)
                limb(joint,tip,thick*.68,.021,5)
            else:limb(end,tip,thick,.021,3)
            for b in range(5):
                theta=a+(-1 if b%2 else 1)*rnd(.49,1.64)
                base=joint+(tip-joint)*(.23*b)
                point=base+offset(theta,rnd(.37,.82),rnd(-.21,.32) if pine else rnd(.08,.68))
                if close:
                    limb(base,point,.033,.01,4)
                    for t in range(6):
                        azimuth=theta+2.397*t+rnd(-.3,.3)
                        pitch=rnd(-.18,.59) if pine else rnd(-.52,1.19)
                        spray(point,azimuth,pitch,rnd(.65,1.23),rnd(-1.52,1.52))
                elif b%2==0:
                    spray(base,theta,.23 if pine else .58,1.89,leaves.uniform(-1,1))
                    spray(base,theta+.48,.44 if pine else .89,1.69,leaves.uniform(-1,1))
    for j in range(12 if close else 5):spray(end,2.4*j,.94,1.22,j*.43)
for kind in ('Oak','Pine'):
    pine=kind=='Pine'
    for variant in range(2):
        name='Wild'+kind+'AB'[variant]
        for close in (True,False):
            wood=bytearray();green=bytearray();leaves=random.Random(1477+variant)
            grow()
            key=name if close else name+'1'
            groups[key]=[['Bark',len(payload),len(wood)//60],['Annual',len(payload)+len(wood),len(green)//60]]
            payload.extend(wood);payload.extend(green)
        groups[name+'2']=far['Crown'+kind]
        print(name,[sum(c for _,_,c in groups[name+s]) for s in ('','1','2')])
(out/'Hongdae.bin').write_bytes(payload)
(out/'Engine.json').write_text(json.dumps({'groups':groups},indent=2)+'\n')
# Small herb and shrub patch with bent shoots along the skirt.
wood=bytearray();green=bytearray()
leaves=random.Random(92921);r=leaves.uniform
pine=False;variant=0
for j in range(14):
    p=offset(j*2.4,r(.03,.82),-.08)
    q=p+offset(j*2.4,r(.03,.12),r(.09,.29))
    if j%3==0:limb(p,q,.014,.004,3)
    else:q=p
    for t in range(7):
        spray(q,t*2.4+j,r(.39,1.38),r(.28,.65),r(-.96,.96))
groups['Underwood']=[['Bark',len(payload),len(wood)//60],['Annual',len(payload)+len(wood),len(green)//60]]
payload+=wood+green
(out/'Hongdae.bin').write_bytes(payload)
(out/'Engine.json').write_text(json.dumps({'groups':groups},indent=2)+'\n')

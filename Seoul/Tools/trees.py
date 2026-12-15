"""Shared street tree assets. Real stem coordinates, synthesized crown shapes.
All branches are tapered polygon tubes with arc-length bark UVs. Leaves are
short cut-out sprays on individual terminal twigs. In-game dimensions in metres.
"""
from leaf_art import write_leaf_atlas
write_leaf_atlas(root/'Content/Seoul/Data')
mat('Bark','d5d8d6',.59,.0,0,'Bark_Diffuse.jpg','Bark')
mat('Twig','584834',.72)
for name,tint in [('Bud','c6d7b2'),('Shade','7ba18e'),('Sun','ffe697')]:
 mat(name,tint,.52,.015,.072,'Canopy.jpg')
 mats[name]['cutout']='Canopy_Masks.png'
 mats[name]['breeze']=[[.36,[.00033,-.00049,.00023],[2.3,-1.4,.68]],[.91,[.0031,.0014,-.0024],[.53,.72,.61]]]
def plant_model(kind,variant):
 global group
 row=['Ginkgo','Zelkova','Plane','Broadleaf'].index(kind)
 group='Tree'+kind+str(variant)
 # Reuse the grate and root opening with the tree at every planted location.
 # Keep continuous buried skirts wherever the crossfall meets the rim.
 def annulus(r,R,z,Z,slots=False):
  def point(angle,r,h):
   return (r*cos(angle),r*sin(angle),h)
  for j in range(48):
   a,b=pi*j/24,pi*(j+(.64 if slots else 1))/24
   A,B,C,D=point(a,r,Z),point(a,R,Z),point(b,R,Z),point(b,r,Z)
   quad('CastIron',A,B,C,D)
   quad('Steel',point(a,R,z),point(b,R,z),C,B)
   if slots:
    quad('Steel',point(a,r,z),point(a,R,z),B,A)
    quad('Steel',point(b,R,z),point(b,r,z),D,C)
 rod('Loam',(0,0,-.126),(0,0,.014),.53,48)
 annulus(.514,.568,-.129,.045)
 annulus(.322,.355,.013,.046)
 annulus(.354,.524,.014,.042,True)
 for j in range(6):
  a=j*pi/3+.06
  x,y=.542*cos(a),.542*sin(a)
  rod('Silver',(x,y,.044),(x,y,.049),.013,6)
 R=random.Random(4319+row*991+variant)
 rand=R.uniform
 def grow(p,theta,d,h):
  return (p[0]+cos(theta)*d,p[1]+sin(theta)*d,p[2]+h)
 def shoot(p,q,r,s,n=6,cap=True):
  dx,dy,dz=(q[i]-p[i] for i in range(3));L=hypot(dx,dy,dz)
  u=math.atan2(dy,dx);axis=(-sin(u),cos(u),0)
  other=(-dz*cos(u)/L,-dz*sin(u)/L,hypot(dx,dy)/L)
  def circle(o,r,a):
   return tuple(o[i]+r*(axis[i]*cos(a)+other[i]*sin(a)) for i in range(3))
  off=rand(0,1)
  # Overlap the two adjacent tube rings even as the fork changes direction.
  def shift(t,d):return tuple(t[i]+d*v/L for i,v in enumerate((dx,dy,dz)))
  p=shift(p,-r*.51);q=shift(q,s*.46)
  for i in range(n):
   a,b=2*pi*i/n,2*pi*(i+1)/n
   quad('Bark' if r>.027 else 'Twig',circle(p,r,a),circle(p,r,b),circle(q,s,b),circle(q,s,a),
        (off+a*r,off,off+b*r,off+L*.82))
   if cap and r>.026:
    tri('Bark',q,circle(q,s,a),circle(q,s,b),[(off,off),(off+cos(a)*s,off+sin(a)*s),(off+cos(b)*s,off+sin(b)*s)])
 def spray(p,ang,slant,length):
  if variant==3 and rand(0,1)>.27:return
  size=length*.454;roll=rand(-1.3,1.3)
  ax=cos(ang);ay=sin(ang)
  q=grow(p,ang,length*cos(slant),length*sin(slant))
  side=((-ay*cos(roll)-ax*sin(slant)*sin(roll))*size,(ax*cos(roll)-ay*sin(slant)*sin(roll))*size,cos(slant)*sin(roll)*size)
  def move(o,f):return tuple(a+b*f for a,b in zip(o,side))
  k=R.randrange(4)
  quad(R.choice(['Bud','Bud','Shade','Shade','Sun']),move(p,-1),move(p,1),move(q,1),move(q,-1),(k*.25+.001,row*.25+.001,k*.25+.249,row*.25+.249))
 # A flared trunk, offset fork and low pruned stubs.
 span=[2.25,3.25,3.36,2.17][row]*[1.06,.87,1.23,1.08][variant]
 high=[9.65,8.26,10.57,6.41][row]*[1.,.86,1.1,1.08][variant]
 radius=[.192,.237,.246,.127][row]*[1.,.82,1.18,.92][variant]
 p=(0.,0.,-.13);ang=rand(0,6.28)
 for z,r,s in [(.18,1.47,1.14),(.66,1.15,1.01),(1.77,1.07,.95),(2.71,.98,.852)]:
  q=grow(p,ang+rand(-.43,.43),.026,z-p[2]);shoot(p,q,radius*r,radius*s,16,False);p=q
 base=p
 # A tapered leader bridges the fork across the main trunk and scaffold limbs.
 shoot(base,grow(base,ang,.035,.29),radius*.91,radius*.59,16)
 shoot(grow(base,ang,.035,.29),grow(base,ang,.114,.67),radius*.596,radius*.17,12)
 for j in range(6):
  a=j*1.047+ang
  shoot((0.,0.,.36),grow((0.,0.,-.06),a,.41,0),radius*.56,.061)
 for j in range(2):
  a=ang+j*2.51; t=(.058,0.,2.11+j*.41)
  shoot(t,grow(t,a,radius*1.36,.105),radius*.49,radius*.34,9)
 # Branch angles vary with species. Upright ginkgo spurs and splayed zelkova leaders.
 arms=12 if row==0 else 10
 for j in range(arms):
  f=j/arms;theta=j*2.399+ang+rand(-.19,.19)
  rise=(high-3.22)*(.52+.52*f) if row==0 else (high-3.35)*(.63+.43*f)
  height=rise*rand(.85,1.07)
  spread=span*(1-f**2.7)*rand(.67,1.09)
  p=base
  for step in range(5):
   a=theta+rand(-.29,.29)
   q=grow(p,a,spread*[.09,.21,.28,.25,.17][step],height*[.22,.24,.2,.15,.19][step])
   shoot(p,q,radius*(.41-.067*step),radius*(.335-.067*step)+.007,8)
   p=q
   if step<1:continue
   for sign in [-1,1]:
    az=a+rand(.56,1.63)*sign
    stem=p
    for tier in range(3):
     angle=az+rand(-.48,.48)
     tip=grow(stem,angle,rand(.16,.354),rand(.035,.38) if j>2 else rand(-.128,.27))
     shoot(stem,tip,.036-.009*tier,.023-.008*tier,5)
     for t in range(3 if tier else 2):
      branch=angle+(t-1)*1.09+rand(-.54,.54)
      pitch=rand(-.36,1.15) if row!=0 else rand(-.19,1.46)
      L=rand(.42,.95)
      spray(tip,branch,pitch,L)
      if tier==2:spray(tip,branch+rand(-.79,.79),pitch-.82,L*.946)
     stem=tip
mat('CastIron','494339',.41,.54)
mat('Loam','31251d',.76)
for kind,n in [('Ginkgo',4),('Zelkova',2),('Plane',2),('Broadleaf',1)]:
 for variant in range(n):plant_model(kind,variant)

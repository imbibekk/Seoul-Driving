"""Original pleated handbags. Dimensions in metres, with local +Y facing out."""
def carry(center,angle,size,hide,finish,style,quad,rod,tri,detail=False):
 from math import sin,cos,pi,sqrt
 x,y,z=center
 def P(a,b,c):return (x+size*(a*cos(angle)-b*sin(angle)),y+size*(b*cos(angle)+a*sin(angle)),z+c*size)
 def cord(m,p,q,r,n=6):rod(m,p,q,r*size,n)
 def line(m,points,r,n=6):
  for p,q in zip(points,points[1:]):cord(m,p,q,r,n)
 def signpow(t):return (1 if t>0 else -1)*abs(t)**.54
 W=[.172,.149,.199][style];D=[.063,.075,.052][style];H=[.195,.226,.171][style]
 def skin(t,h,bias=0):
  a=signpow(cos(t));b=signpow(sin(t))
  fold=(.008*sin(10*a-1.81*h+style)+.003*sin(24*a+4*h))*sin(h*pi)
  w=W*(.97-.16*h+.128*sin(pi*h))+.006*sin(5*t+2*h)*sin(h*pi)
  d=D*(.89-.43*h+.39*sin(pi*h))+fold
  ripple=.0025*sin(5*t+11*h)+.004*sin(t*7-6*h)
  return P(a*(w+bias),b*(d+bias),h*(H-(.016+.012*style)*(1-a*a)+ripple)+.004)
 n=52 if detail else 22;levels=10 if detail else 5
 for j in range(n):
  a=2*pi*j/n;b=2*pi*(j+1)/n
  for i in range(levels):
   h=i/levels;k=(i+1)/levels
   quad(hide,skin(a,h),skin(b,h),skin(b,k),skin(a,k))
  tri(hide,P(0,0,.004),skin(b,0),skin(a,0),[(0,0),(0,1),(1,0)])
  tri(hide,P(0,0,H-.054),skin(a,1),skin(b,1),[(0,0),(0,1),(1,0)])
 for side in ((1,-1) if detail else (1,)):
  for s in [-1,1]:
   a=.592 if s>0 else pi-.592
   line(hide,[skin(side*a,.97*i/levels,.002) for i in range(levels+1)],.00235)
   anchor=W*.688*s
   p=P(anchor,side*D*.486,H-.027)
   ring=[P(anchor+.013*cos(t*pi/6),side*D*.5,H-.011+.015*sin(t*pi/6)) for t in range(13)]
   line(finish,ring,.0021)
   cord(hide,P(anchor,side*D*.632,H-.06),p,.009)
   cord(finish,P(anchor,side*D*.565,H-.044),P(anchor,side*(D*.63+.006),H-.044),.0044,10)
  def strap(t,k):
   a=.689*W*cos(t)
   return P(a+k*cos(t),side*(D*.5+.008*sin(t)),H+.001+(.17-.034*style)*sin(t)+k*sin(t))
  count=24 if detail else 14
  for i in range(count):
   a=pi*i/count;b=pi*(i+1)/count
   quad(hide,strap(a,-.009),strap(a,.009),strap(b,.009),strap(b,-.009))
   for k in [-.008,.008]:cord(hide,strap(a,k),strap(b,k),.003)
  if detail:
   for j in range(64):
    a=j*pi/64
    cord('Stitch151',strap(a,.006),strap(a+.022,.006),.00076,4)
   for j in range(3):
    line(hide,[skin(side*(.59+j*.123),.86-.077*i,.002) for i in range(6)],.0013)
 # Centre zip, size stamp, hanging tag.
 def zipline(a):return P(W*.797*a,.001,H-.016-.012*style+(.016+.012*style)*a*a)
 line(finish,[zipline(i/12) for i in range(-12,13)],.002)
 cord(finish,P(W*.8,.001,H),P(W*.928,.031,H-.066),.003)
 cord(finish,P(-.015,D*.91,.049),P(.015,D*.91,.049),.002)
 if detail:
  for s in [-1,1]:
   for d in [-1,1]:cord(finish,P(s*W*.66,d*D*.5,0),P(s*W*.66,d*D*.5,.006),.005,10)
  for i in range(60):
   a=i/30-1;p=zipline(a)
   cord(finish,(p[0],p[1]-.003,p[2]),(p[0],p[1]+.003,p[2]),.0012,4)
  for j in range(n):
   a=j*2*pi/n;b=(j+1)*2*pi/n
   cord(hide,skin(a,.057,.001),skin(b,.057,.001),.00185)
  anchor=P(W*.69,D*.55,H-.012)
  tip=P(W*.893,D*.97,H-.079)
  cord(finish,anchor,tip,.0016)
  points=[P(W*.893+(.023 if not (i%2) else .011)*sin(pi*i/5),D*.97,H-.079+(.023 if not (i%2) else .011)*cos(pi*i/5)) for i in range(11)]
  for a,b in zip(points,points[1:]):
   for s in [-1,1]:tri(finish,(tip[0],tip[1]+.006*s,tip[2]),*( (a,b) if s==1 else (b,a) ),[(0,0),(0,1),(1,0)])

# Overhead road signs, signal heads and lane furniture for Yanghwa-ro.
mat('Wayboard','ffffff',.35,.04,.54,'Directions.png')
mat('SilverBand','d2d3d5',.276,.57)
mat('Reflector','ffa51e',.275,.03,1.83)
mat('Casing','1f2428',.39,.27)
mat('LightOff','141918',.198,.21)
mat('StopRed','ff210b',.17,0,14.)
mat('SlowGold','ffae24',.17,0,12.)
mat('PassGreen','18fa8e',.17,0,11.)
# The dedicated lens slots are changed by the runtime junction clock.
mat('LensRed','30191b',.2,.12)
mat('LensAmber','322612',.2,.12)
mat('LensGreen','18fa8e',.17,0,11.)
def overhead(x,y,z,side,key,w,h):
 box('Steel',x,y,z,.109,w+.077,h+.078)
 xf=x-side*.067
 mark(key,(xf,y+side*w*.5),(xf,y-side*w*.5),z+.039,h,'Wayboard')
 for d in [-.33,.0,.33]:
  box('SilverBand',x+side*.078,y+w*d,z+.047,.047,.049,h)
  for t in [.084,h-.079]:box('Aluminium',x+side*.112,y+w*d,z+t,.055,.128,.071)
def post(x,side,top,reach):
 y=-.37 if side==1 else -28.97
 z=elev(x,y)+.147
 def pos(d,h):return (x,y-side*d,z+h)
 rod('Steel',pos(0,-.11),pos(0,top+.74),.148,14,.094)
 for h,r in [(.018,.22),(.38,.178),(1.059,.148),(top-.22,.133),(top+.138,.133)]:
  rod('Aluminium',pos(0,h),pos(0,h+.096),r,12)
 rod('Steel',pos(0,top),pos(reach,top),.092,14,.059)
 rod('Steel',pos(0,top-.607),pos(1.51,top),.046)
 for d in (reach*.39,reach*.95):
  rod('SilverBand',pos(0,top+.68),pos(d,top+.07),.012,6)
 return y,z,pos
def boards(x,side):
 y,z,pos=post(x,side,7.44,13.48)
 for d,w,h,key in [(7.11,4.04,2.02,'direction'+str(int(side<0))),(12.21,2.55,1.51,'restriction')]:
  overhead(x-.177*side,y-d*side,z+5.504,side,key,w,h)
  for shift in [-.87,.87]:
   rod('SilverBand',pos(d+shift,5.64),pos(d+shift,7.56),.053)
   box('Frame',*pos(d+shift,7.393),.2,.138,.14)
group='YanghwaGantry'
boards(-22.24,1)
boards(53.08,-1)
# Flexible lane markers on the hatching outside the two platform noses.
for x,s,y in [(84,1,-9.57),(215,-1,-19.24)]:
 for i in range(6):
  xx=x-s*1.68*i;z=elev(xx,y)+.034
  rod('Rubber',(xx,y,z),(xx,y,z+.071),.151)
  rod('Taxi',(xx,y,z+.04),(xx,y,z+.777),.061,10,.052)
  for h in [.41,.55,.689]:rod('SilverBand',(xx,y,z+h),(xx,y,z+h+.057),.06)
 for k in range(5):
  xx=x-s*.19
  box('Reflector' if k%2==0 else 'Frame',xx,y-.631+.315*k,elev(xx,y)+.026,.085,.317,.187)
def signals(x,side,key):
 y,z,pos=post(x,side,6.27,13.18)
 overhead(x-.182*side,y-8.86*side,z+5.218,side,key,3.69,.808)
 for d in (7.83,9.87):rod('Aluminium',pos(d,5.33),pos(d,6.39),.054)
 for u in [5.34,11.97]:
  box('Casing',*pos(u,5.481),.311,1.682,.595)
  for d in [u-.52,u+.52]:
   rod('SilverBand',pos(d,6.01),pos(d,6.33),.058)
   box('Steel',*pos(d,6.24),.223,.207,.099)
  for k,m in enumerate(['LensRed','LensAmber','LensGreen']):
   c=y-side*(u+.527-.527*k);h=z+5.774
   box('Steel',x+side*.169,c,h-.249,.034,.472,.493)
   for l in [-.168,.168]:box('Aluminium',x+side*.19,c+l,h-.182,.027,.019,.364)
   def lamp(at):return (x-side*at,c,h)
   rod('Rubber',lamp(.151),lamp(.204),.225,24)
   rod(m,lamp(.205),lamp(.219),.173,24)
   # Semicircular visor around each lens.
   for a in range(12):
    def point(a,r):return (x-r*side,c+.201*cos(pi*a/12),h+.201*sin(pi*a/12))
    quad('Casing',point(a,.182),point(a+1,.182),point(a+1,.412),point(a,.412))
for group,x,s in [('StationSignals',crosswalks[1]-3.26,1),('StationSignals',crosswalks[0]+3.18,-1),('PlazaSignals',crosswalks[2]+3.65,1),('PlazaSignals',crosswalks[2]-3.65,-1)]:
 signals(x,s,'streetName'+str(int(group=='PlazaSignals')))

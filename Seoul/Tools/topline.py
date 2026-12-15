"""148 Yanghwa-ro. Measured roof and LED area. Front elevation estimated from photos."""
from track_art import print148

def build_148():
 global group
 print148(root/'Content/Seoul/Data')
 mat('SportType','ffffff',.32,.072,.91,'SportType.png')
 mat('SportSign','f0f5ff',.24,.113,2.64)
 mats['SportSign']['cutout']='Letter148_Masks.png'
 mat('ScarletScreen','ffffff',.41,.236,.224,'Scarlet.png')
 mats['ScarletScreen']['cutout']='Scarlet_Masks.png'
 mat('ScarletRib','b6333d',.383,.44,.08)
 mat('ScarletHem','8a1425',.365,.41,.066)
 mat('SportFrost','8baec2',.148,.46,.121)
 mat('SportRim','c1bcb6',.33,.35,.089)
 mat('SportCase','292e76',.303,.49,.138)
 mat('ConeOrange','ec5227',.533,.06,.17)
 mat('ConeTape','ede7db',.324,.42,.4)
 for k in range(3):
  mat('TrackAd%d'%k,'ffffff',.237,.053,1.66,'TrackAd%d.png'%k)
  mat('TrackPrint%d'%k,'ffffff',.347,.09,.391,'TrackAd%d.png'%k)
 z=elev(-53,11)+.149
 H=topline['base']+topline['height']-z
 outline=sh.Polygon(topline['outline'])
 assert abs(outline.bounds[0]+66.44)<.02
 group='Topline148'
 surface('Stone',outline,flat=z+H)
 def front(m,x,y,h,w,t,rect=(0,0,1,1)):
  wall(m,(x-w/2,y),(x+w/2,y),z+h,z+h+t,rect)
 def sign(x,y,h,w,t,a,b,c,d):
  front('SportType',x,y,h,w,t,(a/2048,b/512,c/2048,d/512))
 # Back, service side, east wall and the front behind the curved metal panels.
 for p,q in zip(topline['outline'],topline['outline'][1:]+topline['outline'][:1]):
  if p[1]>16 and q[1]>16 or max(p[0],q[0])<-64:
   wall('Stone',p,q,z-1,z+H)
  elif abs(q[0]-p[0])<1:
   wall('Stone152',p,q,z+3.83,z+H)
   for k in range(6):
    for j in range(4):
     x=-38.695+.055*j
     y=15.86+j*3.43
     wall('Glass', (x,y-1.23),(x+.038,y+1.23),z+4.62+k*4.48,z+6.737+k*4.48)
     box('Silver',x+.016,y,z+4.512+k*4.48,.209,2.586,.135)
 box('Dark',-52.38,22.31,z-.59,27.518,13.829,H+.42)
 box('Frame',-53.267,13.851,z+12.103,25.418,3.487,H-12.182)
 for k in range(4):
  for j in range(18):
   x=-65.126+j*1.356
   front(['Pane','Glass','Glass','Room','Office'][(j*5+k*11+j//3)%5],x,12.061,12.8+k*4.673,1.316,2.496,uv((k+j)%9))
 # Developed path with equal seam spacing, curved corner and a return.
 def trace(radius):
  p=[(-66.04+i*1.2,14.325-radius) for i in range(21)]
  p+=[(-42.04+radius*sin(i*pi/24),14.325-radius*cos(i*pi/24)) for i in range(1,13)]
  p.extend([(-42.04+radius,y) for y in [15.146,15.96]])
  return p
 band=trace(3.588)
 for i,(a,b) in enumerate(zip(band,band[1:])):
  x,y=(a[0]+b[0])/2,(a[1]+b[1])/2
  length=math.dist(a,b)
  ang=math.atan2(b[1]-a[1],b[0]-a[0])
  box('ScarletRib',*a,z+12.141,.047,.176,H-12.129,ang)
  rod('Steel',(*a,z+H-.12),(*a,z+H+.14),.017,6)
  for j in range(8):
   pitch=(H-12.151)/8
   h=12.151+j*pitch
   wall('ScarletScreen',a,b,z+h,z+h+pitch,(0,0,1 if i<20 else .43,1))
   box('ScarletHem',x,y,z+h-.009,length+.014,.055,.022,ang)
   if j%2==0:box('ScarletRib',x,y,z+h+.006,length+.018,.044,.024,ang)
  for h in (H-.081,12.094):
   box('ScarletRib',x,y,z+h,length+.023,.186,.093,ang)
  box('Steel',x,y,z+H+.127,length+.011,.045,.047,ang)
 # Cabinet and supporting channels. The display is set to the hotel side.
 X=-59.014
 for j in range(10):
  box('Frame',X-6.048+1.344*j,10.621,z+12.228,.238,.668,16.705)
 box('SportCase',X,10.197,z+12.176,13.046,.698,16.893)
 for j in [-1,1]:
  for i in range(55):box('Frame',X+6.525*j,10.197,z+12.367+i*.304,.037,.457,.074)
  box('Silver',X+6.433*j,9.826,z+12.216,.027,.062,16.737)
 box('Steel',X,10.187,z+29.026,13.11,.876,.075)
 group='Scarlet148'
 front('TrackAd0',X,9.819,12.322,12.8,16.6)
 group='Topline148'
 # Street gallery with curved glass on two upper selling floors.
 rim=trace(3.301)
 for i,(a,b) in enumerate(zip(rim,rim[1:])):
  x,y=(a[0]+b[0])/2,(a[1]+b[1])/2
  length=math.dist(a,b)
  ang=math.atan2(b[1]-a[1],b[0]-a[0])
  for h in (4.072,8.136,12.043):
   box('Frame',x,y,z+h-.084,length+.035,.224,.182,ang)
   box('Silver',x,y,z+h+.041,length+.033,.228,.026,ang)
  for level in range(2):
   h=4.156+4.026*level
   wall('SportFrost' if i<4 else 'ShopGlass',a,b,z+h,z+h+3.869)
   if i<20 or i%2==0:box('Steel',*a,z+h,.056,.138,3.889,ang)
   box('Steel',x,y,z+h+2.977,length+.013,.117,.057,ang)
   if i<4:box('Silver',x,y,z+h+1.993,length+.013,.151,.043,ang)
  if i>=19:
   wall('ShopGlass',a,b,z-.21,z+4.029)
   if i%3==1:box('Steel',*a,z-.16,.11,.173,4.298,ang)
   box('Steel',x,y,z+.082,length+.041,.178,.184,ang)
 for level in (4.051,8.11,12.061):
  surface('ShopTile',sh.Polygon(rim+[(-66.04,15.96)]),flat=z+level)
  surface('Shadow',sh.Polygon(rim+[(-66.04,15.96)]),flat=z+level-.131)
  box('Frame',-53,13.83,z+level-.206,21.936,.092,.094)
 # A pair of steel return channels and reflectors at the rounded eastern end.
 for k in range(3):
  h=4.098*k
  box('SportRim',-41.865,14.893,z+h,.287,2.154,3.963)
  box('LED',-40.945,14.868,z+h+3.581,1.441,.046,.031)
  light(-40.934,13.769,z+h+3.279,99,'ffe1c5',.646,5.04)
  for j in range(5):
   box('SportRim',-40.761,14.342,z+h+.496+j*.412,1.727,.368,.041)
   for n in range(4):display_shoe(-41.39+.421*n,14.328,z+h+.539+j*.412,-.814,['Frame','White','Glaze153','Sole'][(n+k+j)%4],False)
 for a in range(9):
  x=-64.695+a*2.612
  for k in range(2):
   h=4.116+k*4.012
   front('WarmRoom',x,15.31,h,2.624,3.918,(.01+.043*((a+k)%3),.416,.278+.02*(a%3),.639))
   box('SportRim',x,15.182,z+h,.152,.278,3.955)
   box('Steel',x,13.147,z+h+3.543,.073,3.703,.08)
   for y in (11.823,13.421,14.653):
    rod('Frame',(x,y,z+h+3.569),(x,y+.036,z+h+3.352),.072,8,.088)
    rod('LED',(x,y+.036,z+h+3.352),(x,y+.037,z+h+3.338),.074,8)
   if a%2:light(x,12.784,z+h+3.024,133,'ffe3bf',.86,6.09)
   if a in (1,4,7):
    box('Frame',x,11.602,z+h+.346,1.826,.066,2.456)
    front('TrackPrint%d'%((k+a//3)%3),x,11.566,h+.388,1.773,2.37)
    for dx in [-.739,.739]:rod('Steel',(x+dx,11.602,z+h+2.792),(x+dx,11.602,z+h+3.936),.009,5)
   elif a>1:
    box('White',x,12.145,z+h,2.284,.886,.427)
    for j in range(5):
     display_shoe(x-.874+.429*j,11.925,z+h+.427,-.815,['Frame','White','Glaze153','Sole'][(a+j+k)%4],False)
    for j in range(3):
     box('Silver',x,13.765,z+h+.511+j*.382,2.112,.534,.051)
     for q in range(4):display_shoe(x-.754+.493*q,13.767,z+h+.57+j*.382,-.434,['Sole','Glaze153','White','Blue'][(a+j+q)%4],False)
 box('Frame',-50.959,10.894,z+11.316,17.771,.243,.715)
 sign(-50.96,10.755,11.345,9.376,.628,5,355,2040,509)
 sign(-59.61,10.755,11.386,6.811,.531,15,155,1776,349)
 box('Frame',-59.678,10.925,z+11.312,7.175,.273,.715)
 group='Sport148'
 # Recessed entry between a frosted lift bay and the vehicle entrance.
 box('ShopTile',-52.49,13.72,z-.89,21.31,5.972,.959)
 box('Steel',-52.442,12.287,z+2.823,27.05,3.224,1.22)
 box('Frame',-52.552,11.25,z+2.712,26.482,1.191,.132)
 for j in range(14):
  x=-65.13+j*1.901
  rod('LED',(x,11.225,z+2.717),(x,11.225,z+2.694),.075)
  box('SportRim' if 2<=j<=8 else 'Silver',x,10.593,z+2.833,1.89,.188,1.196)
 box('Frame',-63.251,10.472,z+2.925,5.049,.143,.86)
 sign(-63.252,10.393,3.025,4.844,.596,4,6,2044,152)
 box('SportCase',-60.188,10.679,z+.077,.468,.827,2.784)
 box('SportRim',-48.935,10.735,z-.396,.55,.683,3.391)
 box('Frame',-49.005,10.478,z+3.034,1.022,.172,.819)
 sign(-49.005,10.381,3.061,.733,.754,1794,156,2017,348)
 front('SportSign',-54.538,10.483,3.019,3.307,.864)
 for j in range(5):
  x=-65.377+j*1.124
  front('Glass',x,11.423,.037,1.12,2.693)
  box('Steel',x-.558,11.352,z,.085,.219,2.765)
  box('Silver',x,11.268,z+.153,1.12,.181,.169)
  if j in [2,3]:
   box('Silver',x,11.114,z+.681,.038,.057,1.161)
   for h in (.729,1.799):box('Steel',x,11.265,z+h,.03,.328,.052)
 for i in range(10):
  x=-59.47+i*1.063
  Y=12.439 if i in [4,5] else 11.61
  front('ShopGlass',x,Y,.066,1.061,2.801)
  box('Steel',x-.532,Y-.035,z+.042,.064,.155,2.744)
  for a in (.092,2.487):box('Silver',x,Y-.009,z+a,1.063,.156,.073)
  for k in range(4):box('SportRim',x-.389+.244*k,Y-.025,z+1.283,.096,.008,.03)
  if i in [4,5]:
   side=.42 if i==4 else -.42
   rod('Silver',(x+side,Y-.178,z+.479),(x+side,Y-.178,z+2.065),.026)
   for h in (.525,2.01):rod('Silver',(x+side,Y-.178,z+h),(x+side,Y,z+h),.02)
   box('Rubber',x,Y-.28,z+.072,1.067,.89,.019)
  else:
   box('Rubber',x,Y+.694,z+.067,1.054,.761,.218)
   for j in range(3):
    cx=x-.329+.328*j
    h=.369+.143*((j+i)%3)
    box('SportRim',cx,Y+.696,z+.279,.312,.638,h-.281)
    box('LED',cx,Y+.696,z+h,.31,.636,.013)
    display_shoe(cx,Y+.659,z+h+.016,-1.315,['Sole','White','Glaze153','MintWall','Frame'][(i+j)%5],True)
  if i%2==0:
   front('WarmRoom',x+.532,15.243,.059,2.132,2.872,(.082,.419,.317,.641))
   light(x+.232,12.832,z+2.53,68,'fff0e0',.642,4.418)
  if i in [1,8]:
   front('TrackPrint%d'%(i%3),x,Y+.826,1.046,1.016,1.391)
   for dx in [-.48,.48]:rod('Steel',(x+dx,Y+.84,z+2.407),(x+dx,Y+.84,z+2.884),.007,5)
 for x in [-55.748,-53.623]:
  box('Silver',x,12.02,z+.072,.053,.844,2.633)
  box('Frame',x,11.572,z+.072,.068,.128,2.633)
 # Individually draped training jerseys with rounded shoulders and fitted necks.
 for k,h in enumerate([.0,4.11,8.125]):
  for i,x in enumerate(([-58.419,-54.64,-51.272] if not k else [-59.031,-53.841,-49.137,-44.361])):
   y=14.256
   if not k and i==1:continue
   for dx in [-1.15,1.15]:
    rod('Silver',(x+dx,y,z+h+.11),(x+dx,y,z+h+2.2),.021,6)
    box('Frame',x+dx,y,z+h+.062,.106,.66,.066)
   rod('Silver',(x-1.15,y,z+h+2.124),(x+1.15,y,z+h+2.124),.025,6)
   for q in range(14):
    xx=x-1.021+q*.154
    H0=z+h+2.041-.018*sin(q*1.35)
    rod('Steel',(xx,y,H0),(xx,y,H0+.097),.009,5)
    shade=['Blue','Glaze153','White','MintWall','Frame','LightStone'][(i+k+q//3)%6]
    prev=[]
    for v,(dy,w) in enumerate([(.087,.056),(.224,.067),(.253,.054),(.219,.053),(.239,.062)]):
     ring=[]
     for j in range(12):
      t=j*pi/6
      y0=cos(t)*dy
      ring.append((xx+w*sin(t)+.19*y0+sin(t*3+q)*.005,y+y0,H0-[.0,.062,.197,.437,.734][v]+.017*sin(3*t+q)))
     if prev:
      for j in range(12):
       quad(shade,prev[j-1],prev[j],ring[j],ring[j-1])
     prev=ring
 # The work lights give depth to the threshold and the parking bay.
 for j in range(3):
  box('LED',-45.323,11.899+j*1.348,z+2.727,2.537,.068,.039)
  for x in [-48.441,-42.39]:
   box('Yellow',x,11.799+1.306*j,z+.604,.135,.368,.227)
   box('Steel',x,11.799+1.306*j,z+.837,.135,.368,.227)
 box('Dark',-45.342,14.693,z+.012,5.927,.041,2.764)
 box('Steel',-45.313,13.53,z+.103,.239,1.655,1.379)
 for j in range(9):
  box('ConeTape' if j%2 else 'ConeOrange',-45.573-j*.307,13.092,z+1.374,.309,.126,.108)
 for j in range(4):
  y=12.784+j*.621
  box('LED',-54.542,y,z+2.754,10.511,.045,.027)
 box('Frame',-45.459,15.037,z-.456,6.742,.246,3.833)
 for k in range(7):
  x=-48.355+k*.965
  front('Pane',x,14.899,.067,.962,2.811)
  box('Steel',x,14.661,z,.033,.533,2.712)
 for x in (-48.629,-42.197):
  box('Silver',x,12.923,z-.483,.144,4.058,3.304)
  for y in [11.331,13.955]:box('Yellow',x,y,z+.322,.177,.282,.31)
 for x in (-48.192,-42.584):
  box('Yellow',x,13.523,z+.078,.109,3.274,.015)
 for x,y in [(-48.838,9.876),(-42.039,9.836),(-43.248,12.933),(-47.84,12.781)]:
  h=elev(x,y)+.16
  box('Rubber',x,y,h,.374,.381,.061,.12)
  rod('ConeOrange',(x,y,h+.061),(x,y,h+.664),.153,14,.038)
  for a in [.238,.415]:rod('ConeTape',(x,y,h+a),(x,y,h+a+.088),.17-a*.19,14,.153-a*.19)
 light(-54.503,10.023,z+3.326,198,'f8f7fc',1.63,6.73)
 light(-59,8.28,z+13.96,367,'9295ff',2.226,17.12)
 light(-44.71,11.962,z+2.561,118,'ffd8ab',.627,4.901)

build_148()

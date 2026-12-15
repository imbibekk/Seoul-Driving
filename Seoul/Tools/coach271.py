"""Hongdae median line. Local X points forward and Y toward the doors."""
def make_coach():
 global group
 mat('BusPaint','3479e1',.262,.27,.055)
 mat('CoachFrame','0b1018',.293,.289)
 mat('CoachSeal','171b20',.57)
 mat('CoachLiner','bebcb3',.72,0,.16)
 mat('CoachPole','eb9229',.37,.31,.065)
 mat('CoachSeat','29557a',.67,.04,.12)
 mat('CoachWindow','576c7d',.056,.52)
 mats['CoachWindow']['opacity']=.42
 mat('CoachFront','637889',.061,.46)
 mats['CoachFront']['opacity']=.38
 mat('Reflector','ff9214',.178,.27,1.39)
 mat('CabStrip','e4f7ff',.265,.04,6.45)
 mat('BusPrint','ffffff',.41,.085,.109,'transit.png')
 mat('Shade271','10253d',.57,.09,.042)
 mat('HeadGlass','888f9c',.105,.71)
 mat('BusBeam','fff2da',.22,.08,15.3)
 mat('CoachFelt','414747',.69)
 mat('CoachRim','a3a1a1',.197,.88)
 group='Bus'
 parts=[]
 def bar(m,a,b,r=.016):rod(m,a,b,r,10)
 # Curved shoulders and roof pods, with the side radius formed by rails.
 def pod(m,x0,x1,w,z,h,r):
  contour=[(w,z)]
  for side in [1,-1]:
   for i in range(9):
    a=(i if side==1 else 8-i)*pi/16
    contour.append((side*(w-r+r*cos(a)),z+h-r+r*sin(a)))
  contour.append((-w,z))
  for i,b in enumerate(contour):
   a=contour[i-1]
   quad(m,(x0,*a),(x0,*b),(x1,*b),(x1,*a))
   for x,s in [(x1,1),(x0,-1)]:
    A,B=(a,b) if s==1 else (b,a)
    tri(m,(x,0,z+.4*h),(x,*A),(x,*B),[(0,0),(1,0),(1,1)])
 # Hull and wheel wells.
 axles=(-3.046,3.022)
 box('Rubber',0,0,.248,10.174,1.51,.197)
 box('CoachFelt',0,0,.396,10.376,2.425,.058)
 box('CoachFrame',-4.86,0,.42,.74,2.417,1.003)
 pod('BusPaint',-5.242,5.16,1.227,2.779,.247,.178)
 pod('BusPaint',.607,4.964,1.089,3.008,.416,.39)
 pod('White',-3.733,.385,1.005,3.016,.204,.178)
 for k in range(3):
  x=-3.015+k*1.318
  rod('CoachSeal',(x,0,3.215),(x,0,3.253),.469,32)
  for j in range(-7,8):
   y=j*.057
   box('Steel',x,y,3.254,2*sqrt(.46**2-y*y),.023,.016)
 for s in (-1,1):
  y=s*1.224
  box('CoachFrame',0,y,2.732,10.392,.033,.064)
  box('BusPaint',2.72,s*1.074,3.015,4.381,.035,.117)
  box('Shade271',2.74,s*1.093,3.048,4.24,.012,.044)
  box('CoachLiner',0,s*.829,2.701,10.09,.425,.078)
  for x in (-3.7,-1.3,1.25,3.66):
   box('CabStrip',x,s*.77,2.689,2.218,.068,.016)
  for x in axles:
   box('CoachSeat',x,s*.951,.44,1.196,.505,.651)
   parts.append(['BusWheelR' if s>0 else 'BusWheelL',x,s*1.096,.508,0])
   for j in range(26):
    a,b=j*pi/26,(j+1)*pi/26
    def arc(t,r,offset=0):return x+r*cos(t),y+s*offset,.508+r*sin(t)
    first,last=(a,b) if s>0 else (b,a)
    quad('CoachSeal',arc(first,.524),arc(last,.524),arc(last,.591),arc(first,.591))
    quad('BusPaint',arc(first,.591),arc(last,.591),(x+.591*cos(last),y,1.217),(x+.591*cos(first),y,1.217))
    bar('CoachFrame',arc(first,.57,.003),arc(last,.57,.003),.014)
   for d in (-1,1):
    box('BusPaint',x+.558*d,y,.319,.066,.027,.192)
    box('Rubber',x-.575,s*1.076,.094,.041,.303,.311)
  ranges=[(-5.198,-3.637),(-2.455,2.431),(3.613,5.132)]
  bays=[(-5.14,-4.09),(-4.09,-3.01),(-3.01,-1.829),(-1.829,-.616)]
  if s>0:
   ranges=[ranges[0],(-2.455,-.616),(.616,2.431),(3.613,3.983),(5.137,5.169)]
   bays.extend([(.616,1.723),(1.723,2.843),(2.843,3.983)])
  else:bays.extend([(-.616,.616),(.616,1.723),(1.723,2.843),(2.843,3.983),(3.983,5.135)])
  for a,b in ranges:
   x=.5*(a+b)
   box('BusPaint',x,y-s*.027,.312,b-a,.054,.914)
   box('CoachSeal',x,y,.292,b-a,.014,.038)
   box('CoachFrame',x,y,.391,b-a,.016,.012)
   box('CoachSeal',b-.008,y,.318,.008,.008,.865)
  for i,(a,b) in enumerate(bays):
   x=(a+b)/2
   box('CoachFrame',a,y,1.192,.066,.049,1.579)
   box('CoachFrame',x,y,1.173,b-a,.049,.102)
   box('CoachFrame',x,y,2.131,b-a,.044,.041)
   box('CoachSeal',x,y,2.728,b-a,.042,.038)
   for z,h in [(1.269,.869),(2.147,.606)]:
    wall('CoachWindow',(x+s*((b-a)/2-.018),y),(x-s*((b-a)/2-.018),y),z,z+h)
   if i%2==0:box('CoachSeal',x,y,2.131,.018,.019,.612)
  for x in [-4.877,-2.286,2.207,3.779]:
   box('CoachFrame',x,y+s*.009,.447,.157,.028,.082)
   box('Reflector',x,y+s*.03,.459,.129,.018,.062)
  for j in range(13):
   box('CoachFrame',-4.526,y+s*.012,.536+j*.046,.91,.019,.021)
  for x in [-3.96,1.22]:
   box('CoachSeal',x,y+s*.016,1.003,.134,.022,.035)
  if s<0:
   mark('ad271',(-2.394,y-.009),(2.366,y-.009),.355,.794,'BusPrint')
   mark('fleet271',(-3.564,y-.038),(-2.446,y-.038),1.322,.411,'BusPrint')
  else:
   mark('line271',(-.66,y+.008),(-2.373,y+.008),.616,.49,'BusPrint')
   mark('busLED',(3.885,y+.044),(2.249,y+.044),2.197,.384,'Destination')
   for x,w,key in [(0,.616,'leave271'),(4.56,.577,'entry271')]:
    box('CoachFrame',x,y,2.446,2*w,.058,.351)
    mark(key,(x+.5,y+.039),(x-.5,y+.039),2.474,.244,'BusPrint')
    box('Rubber',x,y,.295,2*w,.06,.121)
    box('Yellow',x,1.145,.454,2*w-.01,.119,.015)
    for d in (-1,1):
     box('CoachFrame',x+d*(w-.012),1.211,.371,.057,.066,2.114)
     parts.append(['BusLeafA' if d<0 else 'BusLeafB',x+d*.559,1.207,0,d])
  # Seats, handrails and hanging straps.
  for x in [-4.07,-3.24,-2.412,-1.591,-.81,.965,1.802,2.663,3.445]:
   if s>0 and -.95<x<1.2:continue
   z=1.087 if abs(abs(x)-3.03)<.77 else .915
   box('Steel',x,s*.85,.454,.074,.075,z-.436)
   box('CoachSeat',x,s*.848,z,.447,.483,.104)
   box('CoachSeat',x-.212,s*.848,z+.026,.096,.487,.651)
   bar('CoachPole',(x-.209,s*.641,z+.686),(x-.209,s*1.04,z+.686),.025)
  for x in [-4.09,-1.829,-.68,.694,1.723,3.89]:
   bar('CoachPole',(x,s*.55,.452),(x,s*.55,2.81),.019)
  bar('CoachPole',(-4.4,s*.55,2.369),(3.88,s*.55,2.369),.019)
  for j in range(14):
   x=-3.89+.546*j
   bar('Shade271',(x,s*.55,2.363),(x,s*.55,2.192),.012)
   A=(x,s*.55,2.196);B=(x-.069,s*.55,2.094);C=(x+.069,s*.55,2.094)
   for a,b in [(A,B),(B,C),(C,A)]:bar('CoachLiner',a,b,.011)
 # Front screen, rounded sidelights and vertical corner glazing.
 def nose(y,z):
  return (5.314-.056*y*y-.046*max(0.,z-1.14),y,z)
 def face(m,y0,y1,z0,z1,dx=0.):
  def q(y,z):
   x,_,_=nose(y,z)
   return x+dx,y,z
  for j in range(24):
   a=y0+j*(y1-y0)/24;b=a+(y1-y0)/24
   quad(m,q(a,z0),q(b,z0),q(b,z1),q(a,z1))
 face('BusPaint',-1.218,1.218,.361,1.158)
 face('CoachFrame',-1.194,1.194,1.146,1.329)
 face('CoachFront',-1.163,1.163,1.326,2.489)
 face('CoachFrame',-1.185,1.185,2.465,2.918)
 face('BusPaint',-1.167,1.167,2.914,3.001)
 box('CoachFrame',5.182,0,.217,.177,2.425,.173)
 box('CoachFrame',5.219,0,1.131,.081,2.25,.134)
 box('CoachFelt',4.975,-.287,.888,.413,1.643,.426)
 box('CoachSeal',5.047,-.48,1.329,.297,.563,.106)
 for j in range(17):
  box('CoachLiner' if j%4 else 'Reflector',5.108,-.737+j*.031,1.435,.042,.021,.029)
 mark('busLED',(5.284,-1.047),(5.284,1.047),2.496,.381,'Destination')
 wall('Plate20',(5.357,-.214),(5.357,.214),.21,.43)
 box('CoachSeal',5.297,0,.196,.103,.46,.253)
 mat('Bright271','d1d7db',.176,.72,.34)
 mark('dash271',(5.317,.445),(5.317,1.151),1.169,.163,'BusPrint')
 for s in [-1,1]:
  for j in range(16):
   def sweep(i,d):return (5.337-i*i*.000112,s*(.116+.037*i),.764+.00039*i*i+d*(.051-.0024*i))
   a,b,c,d=sweep(j,-1),sweep(j+1,-1),sweep(j+1,1),sweep(j,1)
   quad('CoachFrame',*([a,b,c,d] if s>0 else [b,a,d,c]))
   bar('Bright271',c,d,.016)
   bar('Bright271',a,b,.009)
  bar('CoachFrame',(4.383,s*.91,3.307),(4.287,s*.919,3.796),.009)
  bar('CoachSeal',(4.383,s*.91,3.307),(4.351,s*.913,3.48),.023)
  for j in range(12):
   def corner(t):
    y=s*(.976+.206*sin(t));z=1.322+.213*(1.-cos(t))
    return (nose(y,z)[0]+.008,y,z)
   a,b=corner(j*pi/24),corner((j+1)*pi/24)
   c=(5.236,s*1.183,1.321)
   tri('CoachFrame',*([a,c,b] if s>0 else [c,a,b]),[(0,0),(1,0),(1,1)])
 def badge(t):return (5.355,.134*cos(t),.763+.074*sin(t))
 for j in range(36):
  a,b=badge(j*pi/18),badge((j+1)*pi/18)
  tri('CoachSeal',(5.355,0,.763),a,b,[(0,0),(1,0),(1,1)])
  bar('Bright271',a,b,.012)
 for u in [-.056,.004,.064]:
  bar('Bright271',(5.36,u-.026,.729),(5.36,u+.016,.799),.009)
 for s in (-1,1):
  bar('CoachFrame',(5.17,s*1.185,1.143),(5.075,s*1.185,2.932),.075)
  box('CoachFrame',5.173,s*1.15,1.148,.142,.142,1.721)
  box('BusPaint',5.128,s*1.192,.33,.153,.074,.834)
  box('BusPaint',5.123,s*1.17,2.762,.16,.1,.21)
  # Triangular headlamps taper into the blue panel.
  def lamp(m,a,b,c,h,depth):
   pts=[(depth,s*a,b),(depth,s*1.202,b),(depth,s*1.202,h),(depth,s*c,h)]
   quad(m,*(pts if s>0 else pts[::-1]))
  lamp('CoachFrame',.747,.372,1.102,1.042,5.299)
  lamp('HeadGlass',.785,.393,1.121,1.011,5.305)
  lamp('BusBeam',.815,.438,.914,.614,5.314)
  lamp('Silver',.95,.661,1.096,.897,5.314)
  box('Reflector',5.319,s*1.178,.657,.022,.047,.253)
  for j in range(4):
   box('CoachRim',5.317,s*(.991+j*.043),.454,.008,.008,.146)
  for j in range(3):box('White',5.318,s*1.139,.428+j*.045,.027,.046,.013)
  for x,y,z in [(5.152,s*1.008,2.998),(-5.19,s*1.019,3.003)]:
   rod('Reflector',(x,y,z),(x,y,z+.055),.043,12,.026)
  # Bent outriggers, two mirror faces, paired pantograph wipers.
  bar('Steel',(5.087,s*1.188,2.638),(5.229,s*1.481,2.638),.027)
  bar('Steel',(5.229,s*1.481,2.638),(5.238,s*1.487,2.254),.028)
  box('CoachFrame',5.233,s*1.487,2.012,.138,.204,.467)
  for z,h in [(2.032,.129),(2.184,.266)]:box('Glass',5.158,s*1.485,z,.015,.171,h)
  for j in [0,.038]:
   bar('CoachSeal',(5.33,s*(.57+j),1.23),(5.301,s*(.245+j),1.811),.011)
  bar('CoachFrame',(5.316,s*.437,1.398),(5.283,s*.027,2.211),.014)
 # Rear service panel and tail clusters.
 box('BusPaint',-5.187,0,.346,.15,2.45,1.013)
 box('CoachFrame',-5.184,0,1.318,.131,2.44,1.466)
 box('BusPaint',-5.191,0,2.778,.12,2.405,.152)
 box('CoachFrame',-5.202,0,.23,.192,2.447,.173)
 wall('Glass',(-5.26,1.139),(-5.26,-1.139),1.42,2.37)
 mark('busLED',(-5.267,1.067),(-5.267,-1.067),2.389,.355,'Destination')
 mark('ad271',(-5.27,1.064),(-5.27,-1.064),1.57,.487,'BusPrint')
 wall('Plate20',(-5.301,.214),(-5.301,-.214),.477,.697)
 box('CoachSeal',-5.278,0,.461,.038,.468,.256)
 for z in [.79,1.213]:
  box('Bright271',-5.28,0,z,.02,1.643,.013)
 for j in range(8):box('CoachFrame',-5.273,0,.843+j*.045,.024,1.64,.023)
 for s in [-1,1]:
  box('CoachSeal',-5.268,s*1.038,.402,.063,.302,.86)
  for j in range(4):
   y=s*1.038;z=.539+j*.195
   rod('CoachRim',(-5.299,y,z),(-5.314,y,z),.095,16)
   rod(['White','Rear','Rear','Reflector'][j],(-5.312,y,z),(-5.333,y,z),.082,16,.075)
  for j in range(3):
   box('CoachSeal',-5.272,s*.675,.443+j*.072,.024,.58,.028)
 # Partial seated bodies are clipped below the seat cushion.
 for i,x,y,height in [(6,4.491,-.622,.91),(1,2.683,-.869,1.07),(0,-2.384,.845,1.07),(4,-3.207,-.834,1.07),(5,-1.544,-.866,.913)]:
  key='Local'+str(i)
  body=np.frombuffer(meshes[key][key],'<f4').reshape(-1,3,5)
  hip=.46*body[:,:,2].max()
  cabin=body[body[:,:,2].mean(1)>hip].copy()
  cabin[:,:,0]+=x;cabin[:,:,1]+=y;cabin[:,:,2]+=height-hip
  meshes[group][key].extend(cabin.tobytes())
 box('CoachSeat',4.26,-.612,.535,.142,.574,.981)
 box('CoachSeat',4.5,-.612,.8,.463,.532,.13)
 bar('Steel',(4.94,-.641,.614),(4.816,-.641,1.319),.041)
 rod('CoachFrame',(4.839,-.641,1.303),(4.829,-.641,1.361),.193,26)
 # Independent parts use the hinge or hub as mesh origin.
 for s in [-1,1]:
  group='BusWheelR' if s>0 else 'BusWheelL'
  def axle(m,a,b,r,n=48,r2=None):rod(m,(0,s*a,0),(0,s*b,0),r,n,r2)
  axle('Rubber',-.129,.133,.508)
  axle('Rubber',.133,.164,.508,48,.476)
  axle('CoachSeal',.164,.17,.432)
  axle('Rubber',.17,.172,.418)
  axle('CoachRim',.168,.183,.325)
  axle('Steel',.183,.186,.291)
  axle('CoachRim',.186,.197,.196)
  axle('Steel',.197,.211,.115)
  for i in range(10):
   a=i*pi*.2
   for r,w,m,u,v in [(.246,.036,'Rubber',.184,.19),(.148,.022,'Silver',.195,.21)]:
    p=r*cos(a);q=r*sin(a)
    rod(m,(p,s*u,q),(p,s*v,q),w,10)
  group='BusLeafA' if s<0 else 'BusLeafB'
  k=-s
  for z,h in [(.403,.127),(1.423,.059),(2.313,.128)]:
   box('CoachFrame',.279*k,0,z,.558,.044,h)
  for x in [.023,.531]:
   box('CoachFrame',k*x,0,.403,.048,.052,2.039)
  for z,h in [(.52,.918),(1.461,.863)]:
   wall('CoachWindow',(.275*k+.232,0),(.275*k-.232,0),z,z+h)
  bar('CoachPole',(.094*k,-.048,.794),(.094*k,-.048,1.904))
  box('Yellow',k*.279,.025,.425,.45,.012,.029)
 return parts
bus_parts=make_coach()

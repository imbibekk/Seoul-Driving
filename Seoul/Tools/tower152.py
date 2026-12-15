"""Daehwa Building and the adjoining FOLDER storefront, in the street grid."""
from nine_print import nine_print
def tower152():
 global group
 dest=root/'Content/Seoul/Data'
 tags=nine_print(dest)
 for j in range(3):mat('NineAd%d'%j,'ffffff',.276,.059,1.81,'NineAd%d.png'%j)
 mat('Letter152','ffffff',.291,.072,1.81,'NineStreet.png')
 mat('Print152','ffffff',.349,.043,.63,'NineStreet.png')
 mat('Basalt152','36383b',.39,.243)
 mat('Stone152','cfc8b6',.56,.043,.084,'granite_tile_Diffuse.jpg','granite_tile')
 mat('Rib152','aaa9a3',.325,.369,.091)
 mat('Sand152','b1a794',.485,.058,.12)
 mat('Ash152','b2a99a',.462,.057,.1)
 mat('RibLight152','aeada5',.345,.335,.08)
 mat('Blue152','636cf6',.29,.18,2.2)
 base,height=tower_heights[299767126]
 assert height==30 and math.dist(retail['10172773817']['local'],(-19.98,16.87))<.03
 z=elev(-16.065,14.96)+.164
 def east(m,x,y,a,w,h,t=None):
  wall(m,(x,y-w*.5),(x,y+w*.5),z+a,z+a+h,tags[t] if t else (0,0,1,1))
 def north(m,x,y,a,w,h,t=None):
  wall(m,(x-w*.5,y),(x+w*.5,y),z+a,z+a+h,tags[t] if t else (0,0,1,1))
 group='Frontage_299767126'
 # Slim granite bays on the boulevard. The 30 m roof stays on its mapped datum.
 top=base+height-z
 pitch=(top-7.11)/6
 for j in range(6):
  h=7.11+pitch*j
  box('Frame',-24,9.972,z+h,15.85,.44,pitch)
  for k in range(8):
   x=-30.92+k*1.976
   for r in range(2):
    xx=x-.487+r*.976
    wall(['Glass','Pane','Office','Curtain','Glass','Glass','Room','Glass','Pane'][(13*j+k*5)%9],(xx-.484,9.731),(xx+.484,9.731),z+h+.122,z+h+pitch-1.13,uv((j*3+k)%9))
    box('Steel',xx-.48,9.697,z+h,.041,.11,pitch-1.1)
   box('Sand152',x,9.712,z+h+pitch-1.19,1.952,.324,1.176)
   box('Silver',x,9.595,z+h+pitch-1.242,1.964,.14,.057)
   box('Steel',x,9.661,z+h+.61,1.981,.118,.053)
   if k%2==0:box('Stone152',x-.981,9.595,z+h,.189,.39,pitch-.017)
  # The wall facing the square has asymmetric horizontal window bands.
  box('Stone',-16.28,14.951,z+h,.404,10.522,pitch)
  for r in range(4):
   for q in range(7):
    if r in (1,2) and q<4:continue
    box('Sand152' if (q+2*r+j)%7 else 'Ash152',-16.02,10.45+1.505*q,z+h+r*pitch/4,.185,1.484,pitch/4-.021)
  for k in range(6):
   y=10.203+k*1.014
   east('Pane' if (j+k)%3 else 'Glass',-16.044,y,h+.938,1.004,1.938)
   box('Steel',-15.99,y-.504,z+h+.904,.128,.064,2.029)
  box('Frame',-15.945,12.746,z+h+.858,.17,6.194,.109)
  box('ElandChrome',-15.938,12.746,z+h+2.842,.166,6.19,.053)
 box('Frame',-24.02,9.676,z+top-.099,16.05,.491,.156)
 # Deep cabinet, ventilation slots, attachment members, upper drip edge.
 for j in range(9):
  box('Frame',-15.71,10.133+1.203*j,z+13.755,.723,.14,14.92)
 box('Rubber',-15.386,14.966,z+13.664,.828,11.236,15.094)
 for k in range(27):
  box('Frame',-15.393,9.314,z+13.733+k*.553,.63,.091,.17)
 for h in (13.731,28.647):
  box('Steel',-15.012,14.966,z+h,.163,11.357,.076)
 group='Nine152'
 east('NineAd0',-14.946,14.966,13.808,10.97,14.8)
 group='Frontage_299767126'
 east('Print152',-15.803,13.53,9.307,6.659,1.113,'dir')
 box('Frame',-15.916,13.53,z+9.292,.206,6.69,1.148)
 for j in range(3):box('ElandChrome',-15.86,18.204,z+8.658+j*.102,.217,2.704,.05)
 # Retail base and recessed office entrance.
 box('Basalt152',-24.04,14.951,z-.91,15.92,10.51,.967)
 for h in [3.021,6.935]:
  box('Basalt152',-24,14.951,z+h,16.46,10.95,1.05 if h<5 else .635)
 for x in [-31.897,-26.09,-20.814,-16.113]:
  box('Basalt152',x,9.765,z-.65,.476,.737,7.708)
 for y in [9.748,17.029,19.946]:box('Basalt152',-16.168,y,z-.43,.706,.482,7.461)
 for x in [-29.02,-23.59,-18.46]:
  w=5.26 if x<-22 else 4.17
  for i in range(4):
   a=x-w/2+w*(i+.5)/4
   north('ShopGlass',a,9.827,.096,w/4,2.97)
   north('ShopGlass',a,9.827,4.042,w/4,2.927)
   box('Frame',a-w/8,9.801,z+.078,.06,.151,6.95)
  box('Steel',x,9.751,z+.076,w,.21,.124)
  box('Steel',x,9.81,z+2.609,w,.145,.063)
 for k in range(7):
  y=10.477+k*1.019
  if k in [2,3,4]:
   x=-16.44
   for side in [-1,1]:
    pos=y+.438*side
    rod('Silver',(x+.138,pos,z+.68),(x+.138,pos,z+1.78),.022)
    for h in [.733,1.72]:rod('Silver',(x,pos,z+h),(x+.144,pos,z+h),.016)
  else:x=-16.023
  east('ShopGlass',x,y,.073,1.017,2.982)
  for h in [.081,2.579,2.969]:box('Steel',x+.029,y,z+h,.109,1.018,.063)
  for j in range(4):box('Pearl',x+.005,y-.411+.236*j,z+1.029,.009,.082,.034)
  for p in ((x,-16.083) if k in (2,5) else (x,)):
   box('Frame',p,y-.51,z+.06,.124,.059,2.977)
  if k in [2,5]:box('Steel',-16.239,y-.51,z+.04,.531,.091,3.067)
  east('ShopGlass',-16.074,y,4.026,1.019,2.956)
  box('Steel',-16.021,y-.51,z+4.014,.113,.059,3.012)
 # Convex corner trim and metal kick plates.
 box('Steel',-15.794,9.768,z-.227,.061,.61,3.24)
 box('Steel',-16.073,9.403,z-.227,.566,.058,3.24)
 for y in (10.997,16.091):
  box('Steel',-15.976,y,z+.09,.12,1.949,.217)
 for j in range(22):
  box('Rubber',-16.87,12.113+j*.129,z+.067,1.167,.065,.008)
 for x in [-18.075,-22.3,-26.52,-30.232]:
  for y in (11.014,14.05):
   light(x,y,z+2.713,121,'ffe7c9',.668,5.84)
   light(x,y,z+6.379,86,'f9f4ed',.708,6.13)
 box('Dark',-24.05,17.312,z,15.77,.191,7.033)
 box('Frame',-16.492,18.516,z,.126,2.679,7.195)
 for j in [0,1]:
  y=17.967+j*1.029
  east('Glass',-16.38,y,.032,1.025,2.657)
  box('Silver',-16.293,y-.493,z,.124,.055,2.728)
  box('Silver',-16.274,18.488+(j-.5)*.156,z+.73,.082,.028,1.051)
 # Recessed lobby, downlights and two dark glazed panes above the doors.
 east('Pane',-16.371,18.523,4.006,2.326,2.718)
 for k in range(3):
  box('Steel',-16.31,17.432+1.109*k,z+3.984,.153,.07,2.788)
 for h in (4.012,4.635,6.62):box('Steel',-16.271,18.527,z+h,.181,2.258,.072)
 for dy in [-.512,.512]:
  rod('LED',(-16.062,18.523+dy,z+3.019),(-16.062,18.523+dy,z+3.036),.096)
 box('White',-16.33,18.52,z+.069,1.18,2.424,.069)
 box('Rubber',-15.958,18.52,z+.139,.694,1.881,.014)
 light(-15.944,18.526,z+2.769,74,'ffe7d0',.46,4.67)
 east('Print152',-15.706,18.53,3.32,2.364,.568,'info')
 east('Letter152',-15.723,13.45,3.081,6.846,.951,'gs')
 east('Print152',-15.782,16.983,2.11,.504,.198,'address')
 north('Letter152',-21.252,9.456,3.08,6.864,.928,'gs')
 north('Print152',-28.362,9.452,3.169,3.944,.784,'nav')
 for j in range(24):box('Rib152',-15.852,16.649-.063*j,z+3.969,.324,.027,2.962)
 # Second-storey media window and return.
 box('Frame',-16.045,12.347,z+4.134,.192,4.063,2.698)
 for j,key in enumerate(['sport','club','night']):
  east('Print152',-15.937,11.021+1.326*j,4.208,1.284,2.526,key)
 group='Stage152'
 for j in range(2):
  h=.053+4.01*j
  box('ShopTile',-24,13.49,z+h-.166,15.88,7.496,.178)
  box('Shadow',-24,13.51,z+h+2.986,15.78,7.46,.193)
  for y in [10.624,12.836,14.68,16.54]:
   box('Steel',-24.088,y,z+h+2.914,15.5,.077,.072)
   for k in range(14):
    x=-31.26+k*1.121
    rod('Frame',(x,y,z+h+2.92),(x+.042,y-.054,z+h+2.756),.083,8,.103)
    rod('LED',(x+.042,y-.054,z+h+2.756),(x+.044,y-.056,z+h+2.748),.088,8)
  for k in range(12):
   x=-31.132+k*1.289
   box('Rib152',x,16.991,z+h,1.247,.071,2.713)
   box('LED',x,16.712,z+h+2.553,1.223,.06,.038)
   for q in range(6):
    a=h+.447+q*.33
    box('Frame',x,16.732,z+a,1.274,.41,.033)
    for r in range(3):
     display_shoe(x+(r-1)*.407,16.726,z+a+.036,-.414,['Blue','White','Sole','Glaze153','Frame'][(j*2+k+q+r)%5],False)
  for x in [-29.831,-25.535,-21.369,-18.608]:
   for i in [0,1]:
    y=11.28+i*2.715
    box('Frame',x,y,z+h,1.622,.798,.234)
    for k in range(3):
     a=h+.25+k*.39
     box('Satin',x,y,z+a,1.761,.832,.045)
     for jx in range(4):
      display_shoe(x-.645+jx*.423,y-.138,z+a+.054,-.764,['Sole','White','Rubber','MintWall','Glaze153','Blue','LightStone'][(k+jx+round(-x)+i*2)%7],False)
 for y in [10.717,11.576,15.662,16.377]:
  for i in range(2):
   x=-16.707-.433*i
   h=.422+.299*i
   box('Frame',x,y,z+.05,.391,.618,h)
   box('LED',x,y,z+h+.05,.387,.613,.018)
   display_shoe(x,y,z+h+.076,1.11,'White' if i else 'Glaze153',True)
  box('Frame',-16.886,y,z+1.313,.048,.665,1.247)
  east('Print152',-16.852,y,1.33,.651,1.216,['club','sport','night','club'][[10.717,11.576,15.662,16.377].index(y)])
  for dy in [-.241,.241]:rod('Steel',(-16.91,y+dy,z+2.455),(-16.91,y+dy,z+3.086),.006,5)
 light(-14.772,13.54,z+3.21,169,'fee7cd',1.34,7.65)
 light(-13.147,13.19,z+12.826,231,'ff9373',2.53,17)
 # 152-6. Pale aluminium rainscreen and a double-height display wall.
 group='Frontage_299767125'
 z=elev(-17.22,28.944)+.17
 top=elev(-23.065,29.217)+.14+art_height[299767125]-z
 box('Shadow',-17.483,29.25,z+6.076,.437,11.76,top-6.07)
 for j in range(14):
  y=23.776+.841*j
  for k in range(10):
   dz=(top-6.04)/10
   box('Rib152' if (j+k)%7 else 'RibLight152',-17.197,y,z+6.04+k*dz,.18,.829,dz-.013)
  for a in range(10):
   box('AlumMat',-17.095,y-.385+a*.084,z+6.076,.024,.024,top-6.07)
 box('Rib152',-17.026,29.247,z+5.807,.729,11.864,1.139)
 box('Blue152',-16.693,29.24,z+6.955,.084,11.81,.028)
 box('Frame',-16.944,29.187,z+9.442,.35,3.193,1.427)
 east('Letter152',-16.758,29.187,9.465,3.146,1.391,'folder')
 east('Print152',-16.647,24.93,6.18,2.723,.432,'sub')
 box('ShopTile',-20.135,29.243,z-.427,5.989,11.723,.494)
 box('Frame',-20.255,29.243,z+5.8,6.236,11.751,.25)
 for j in range(9):
  y=24.02+j*1.304
  box('Rib152',-17.23,y-.652,z-.34,.512,.092,6.202)
  east('ShopGlass',-17.204,y,.072,1.304,5.74)
  box('Rib152',-17.22,y,z+2.91,.349,1.316,.087)
  if j in [0,1,5,6]:box('Rib152',-16.957,y,z-.234,.555,.123,6.115)
  if j in [3,4]:
   box('Steel',-17.158,y,z+.072,.062,1.312,.054)
   box('Steel',-17.117,y,z+2.44,.07,1.326,.053)
   rod('Silver',(-17.02,y,z+.63),(-17.02,y,z+1.776),.019)
  for k in range(2):
   wall('WarmRoom',(-22.91,y-.648),(-22.91,y+.648),z+.011+2.88*k,z+2.91+2.88*k,uv(3))
  box('LED',-17.705,y,z+5.588,.051,1.209,.041)
  box('White',-20.41,y,z+2.793,4.451,1.305,.086)
  if j not in (3,4):box('White',-18.547,y,z+.083,.535,1.271,.173)
  for i in range(0 if j in (3,4) else 4):
   a=.268+i*.481
   box('ShopTile',-18.547,y,z+a,.543,1.286,.039)
   for r in [-1,0,1]:
    display_shoe(-18.561,y+r*.387,z+a+.045,1.273,['Sole','Frame','White','Blue'][(i+j+r)%4],False)
  if j%2==0:
   light(-18.706,y,z+2.487,106,'f9faff',.62,5.23)
   light(-18.831,y,z+5.147,123,'fcf3e0',.672,6.25)
 box('Rib152',-17.186,35.111,z-.42,.552,.297,6.438)
tower152()

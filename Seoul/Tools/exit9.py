# Hongik Univ. 9. The OSM node is at (0,0) in the local station frame.
# The rise, roof and construction details are estimated from street photographs.
group='Exit9'
mat('Granite','d3d3d6',.38,0,0,'granite_tile_Diffuse.jpg','granite_tile')
mat('Charcoal','696a6b',.49,0,0,'granite_tile_Diffuse.jpg','granite_tile')
mat('AshGranite','eeeeea',.58,0,.34,'granite_tile_Diffuse.jpg','granite_tile')
mat('GreenTile','708c79',.32,.09);mat('MossTile','66816f',.32,.08)
mat('Aluminium','828489',.27,.72);mat('Enamel','d0cfc3',.32,.09,.18)
mat('Metro','ffffff',.41,.04,.76,'station.png');mat('Wayfinding','ffffff',.35,.13,.118,'station.png')
mat('Screen','ffffff',.28,.04,2.2,'station.png')
def mark(name,a,b,z,h,m='Metro'):wall(m,a,b,z,z+h,tiles[name])
# Granite sills, ribs on step edges and tactile warning band
for j in range(39):
 x=.004+.299*j;z=.468-j*.154
 box('Granite',x,2.3,z-.191,.30,4.14,.19)
 box('Charcoal',x-.114,2.30,z,.034,4.10,.003)
for j in range(7):
 y=.515+j*.594
 box('Charcoal',-1.57,y,.025,.43,.588,.315)
 box('Granite',-.766,y,.021,1.226,.588,.453)
 for k in range(3):
  box('Stone',-1.375+k*.029,y,.474,.014,.574,.003)
for y in [.24,4.36]:
 box('Charcoal',5.77,y,-6.08,11.87,.25,7.38)
 box('Granite',5.77,y,1.294,11.88,.312,.073)
 for x in [1.6,5.67,10.65]:
  box('Aluminium',x,y,1.35,.219,.162,2.19)
  box('Steel',x,y,1.32,.247,.195,.18)
  for dx in [-.069,.069]:box('Frame',x+dx,y,1.49,.009,.174,2.04)
 # Split polished wall tiles with real recesses and offset metal rail.
 k=1 if y<2 else -1
 for i in range(56):
  x=.008+i*.208
  for j in range(19):
   z=1.293-.293*(j+1)
   if z < .17-x*.529:break
   box('GreenTile' if (i+13*j)%7 else 'MossTile',x,y+k*.133,z,.205,.022,.288)
 rod('Silver',(-.057,y+.212*k,1.29),(10.63,y+.212*k,-4.175),.036,16)
 for i in range(9):
  x=.29+i*1.153
  rod('Steel',(x,y+.14*k,1.259-x*.511),(x,y+.21*k,1.259-x*.511),.028,8)
 for j in range(11):
  box('Steel',.16+j,y,1.365,.012,.31,.006)
 for j in range(16):
  box('AshGranite',.223+j*.74,y-k*.148,-.218,.731,.053,1.503)
 for j in range(9):
  rod('Steel',(.09+1.42*j,y,1.36),(.09+1.42*j,y,1.744),.021,12)
 rod('Silver',(-.12,y,1.732),(11.62,y,1.732),.042,16)
 rod('Steel',(-.12,y,1.565),(11.62,y,1.565),.017,10)
 for i in range(8):
  box('ShopGlass',6.12+i*.725,y,1.409,.713,.073,1.964)
  box('Silver',5.762+i*.725,y,1.409,.053,.095,1.964)
box('Stone',11.67,2.3,-6,.27,4.31,7.15)
box('ShopGlass',11.65,2.3,1.13,.072,4.11,2.31)
for y in [.46,1.64,2.92,4.14]:box('Aluminium',11.587,y,1.14,.061,.065,2.34)
# The head sign is integrated into the leading edge, with a reflecting soffit.
box('Aluminium',5.18,2.30,3.427,13.42,5.27,.568)
box('Frame',5.18,2.30,3.425,13.439,5.29,.044)
box('Frame',5.18,2.30,3.694,13.439,5.289,.021)
box('Silver',5.18,2.30,3.968,13.46,5.307,.041)
for i in range(15):
 for j in range(6):box('Enamel',-1.042+i*.887,.114+j*.873,3.385,.879,.864,.043)
for x in [-.65,2.92,6.47,10.03]:
 for y in [1.,3.62]:
  rod('Aluminium',(x,y,3.348),(x,y,3.386),.157,20)
  rod('LED',(x,y,3.34),(x,y,3.354),.126,20)
 light(x,2.3,2.927,43,'fff7d9',.35,5.6)
box('Frame',-1.551,2.3,3.389,.068,4.24,.594)
mark('transit9',(-1.591,4.39),(-1.591,.21),3.406,.565)
for y in [-.349,4.949]:
 for x in np.arange(-1.4,11.89,1.88):box('Frame',x,y,3.444,.01,.006,.522)
 if y>2:
  mark('transit9',(5.54,y+.005),(1.71,y+.005),3.44,.51)
 else:
  mark('transit9',(1.45,y-.002),(5.41,y-.002),3.44,.51)
box('Frame',-.078,4.352,.307,.342,.64,1.106)
mark('lift',(-.252,4.62),(-.252,4.097),.94,.401,'Wayfinding')
light(4.2,2.36,-.02,119,'ffebc4',.7)
light(8.65,2.36,-2,183,'fff6d4',.8)
for j in range(21):
 x=.09+j*.53
 for y in [.4,4.2]:
  if j%3==0:box('LED',x,y,-.4-.27*j,.5,.026,.044)
# Accessible route on the sidewalk. The yellow studs are on the top landing.
for j in range(-38,115):
 for y in [5.38,5.68]:
  x=j*.30;z=elev(x,y)+.16
  box('Yellow',x,y,z,.295,.294,.014)
  for i in [-.094,-.031,.031,.094]:box('Yellow',x,y+i,z+.014,.251,.031,.008)
for x in [-.52,-.82]:
 for j in range(13):
  y=.511+j*.295;z=.476
  box('Yellow',x,y,z,.295,.29,.015)
  for k in [-.095,0,.095]:
   for l in [-.095,0,.095]:rod('Yellow',(x+k,y+l,z+.015),(x+k,y+l,z+.023),.021,6,.017)
# Freestanding upright city guide next to the entrance.
# Slight turn toward the through pedestrian route
def guide(t,offset):
 return (-3.68+t*.411-offset*.912,.315+t*.912+offset*.411)
box('Aluminium',-3.68,.315,-.013,.234,1.072,2.585,-.424)
box('Frame',-3.705,.315,.912,.259,1.084,1.691,-.424)
from kiosk import build as district_guide
district_guide(osm,root/'Content/Seoul/Data')
mat('StreetGuide','ffffff',.43,.04,.22,'District.png')
wall('StreetGuide',guide(.505,.166),guide(-.505,.166),.982,2.531)
mark('info',guide(.176,.122),guide(-.176,.122),.386,.389,'Wayfinding')
box('Steel',-3.684,.315,2.581,.289,1.095,.047,-.424)
box('Steel',-3.68,.315,.085,.385,1.21,.176,-.424)
# Yanghwa-ro street blade and arrow end.
rod('Steel',(-3.68,.315,2.6),(-3.68,.315,3.36),.044)
box('Silver',-3.689,.315,3.335,.091,2.04,.543)
mark('avenue',(-3.635,-.704),(-3.635,1.331),3.344,.527,'Wayfinding')
wall('StreetGuide',guide(-.505,-.166),guide(.505,-.166),.982,2.531)
mark('info',guide(-.176,-.122),guide(.176,-.122),.386,.389,'Wayfinding')
mark('avenue',(-3.742,1.331),(-3.742,-.704),3.344,.527,'Wayfinding')

"""156 Yanghwa-ro. Street-level reconstruction of the front of way 298530907.
Coordinates are in metres in the Exit 9 frame. The interior is an original plan."""
mat('RetailLetter','ffffff',.37,0,1.15,'Palace.png')
mat('RetailPrint','ffffff',.54,0,.095,'Palace.png')
mat('ShopGlass','7192a1',.064,.68)
mats['ShopGlass']['opacity']=.157
mat('Limestone','c9c6bd',.58,0,0,'granite_tile_Diffuse.jpg','granite_tile')
mat('Ivory','f4f0e8',.35,.038)
mat('BeautyMint','b4cf49',.37,.01)
mat('WarmWhite','fff0d9',.29,.02,4.5)
mat('DisplayStrip','fff9e7',.23,.03,9.)
mat('Rose','d68485',.32,.07)
mat('SkyMilk','79b0b9',.31,.11)
mat('Honey','aa5d2e',.216,.36)
mat('Seafoam','7f9786',.25,.18)
mat('Clay','d7b390',.48,.09)
# Preserve a compact set of render batches for offline study. Mark semantic
# boundaries inside them for separate UE static meshes using the same bytes.
engine_cuts={}
def end_mesh(tag):
 group_parts=meshes[group]
 engine_cuts.setdefault(group,[]).append((tag,{key:len(value)//60 for key,value in group_parts.items()}))
def place156():
 global group
 group='PalaceFront'
 rng156=random.Random(156)
 F=1.84;top=elev(35.97,27.3)+.14+12.309
 def banner(key,x,y,z,w,h,m='RetailLetter'):
  wall(m,(x-w*.5,y),(x+w*.5,y),z,z+h,tiles[key])
 def stone(x,y,z,w,d,h):
  box('Limestone',x,y,z,w,d,h)
 def pier(x,y,w,bottom,high,deep):
  n=max(1,round((high-bottom)/.805));h=(high-bottom)/n
  box('Stone',x,y,bottom,w-.03,deep-.03,high-bottom)
  for i in range(n):stone(x,y,bottom+h*i,w,deep,h-.009)
 # Keep the surveyed front edge of the upper wall. The projecting glass and
 # column lines below it are estimated from the street-level entrance view.
 box('Shadow',35.98,10.67,5.94,62.31,1.16,top-5.94)
 box('Granite',35.95,10.95,5.77,62.26,3.17,.19)
 edges=[4.89,12.38,19.65,27.65,35.48,43.24,51.23,59.01,67.12]
 for j,(a,b) in enumerate(zip(edges,edges[1:])):
  mid=.5*(a+b);w=b-a
  for k in range(3):
   for q in range(5):
    stone(a+(q+.5)*w/5,9.88,5.945+k*.685,w/5-.013,.84,.672)
  high=top-8.01
  setback=9.33 if j==2 else 9.801
  for k in range(5):
   x=a+(k+.5)*w/5
   for t in range(4):
    z=8.004+t*high/4
    if (j,t//2) in [(0,1),(3,0),(6,0),(5,1)]:
     u,v,U,V=uv(6 if j in (3,5) else 4)
     a=1-(k+1)*.2;dz=(1-t%2)*.5
     wall('Office' if j in (0,5,6) else 'Room',(x-w/10,setback-.077),(x+w/10,setback-.077),z,z+high/4,(u+a*(U-u),v+dz*(V-v),u+(a+.2)*(U-u),v+(dz+.5)*(V-v)))
    else:box('Curtain' if (k+t+j)%8 else 'Glass',x,setback,z,w/5-.014,.158,high/4-.009)
    box('Aluminium',x,setback-.091,z,w/5,.051,.048)
   box('Steel',x+w/10,setback-.096,8.007,.057,.093,high)
  box('Frame',mid,setback-.055,7.962,w,.29,.106)
  if j in (2,5):
   for k in range(5):
    x=a+(k+.5)*w/5
    box('Glass',x,setback,5.954,w/5-.033,.29,2.)
    box('Frame',x+w/10,setback-.149,5.962,.05,.119,2.06)
   box('Frame',mid,setback-.16,5.903,w,.18,.139)
  if j in (2,4,6):banner('care',mid,setback-.125,9.48,4.56,.75,'RetailPrint')
 for x in edges:
  pier(x,9.685,.84,.28,top,1.01)
  for z in [6.41,7.33]:
   stone(x,9.123,z,.48,.11,.46)
 # Neighboring recessed retail bays. Infill backs and a covered walkway.
 for j in [0,1,5,6,7]:
  a,b=edges[j:j+2];mid=(a+b)*.5;w=b-a
  box('Frame',mid,12.9,.3,w,.38,5.66)
  for k in range(3):
   l=a+k*w/3
   wall('Shop',(l,12.69),(l+w/3,12.69),1.,5.75,uv([1,3,2,4,0,5,7,3][j]))
   box('Satin',l,12.59,1.,.075,.09,4.78)
   box('Lamp',l+w/6,11.2,5.72,.26,.26,.062)
  box('Granite',mid,11.045,.24,w,3.27,1.46)
  for k in range(4):
   box('Granite',mid,9.24+k*.317,.35,w-.84,.32,.861+k*.163)
  if j==1:
   banner('aimer',mid,9.38,6.11,5.82,.91)
   banner('lgc',mid,9.388,7.01,3.63,.81,'RetailPrint')
  else:
   box('Steel',mid,9.411,5.998,w-.46,.17,.983)
   panel(str({0:14,5:4,6:13,7:10}[j]),(a+.32,9.31),(b-.32,9.31),6.047,.88)
  light(mid,11.1,5.3,92,'ffdeb6',.57,5)
 for x in (5.2,12.38,19.65,27.65,35.48,43.24,51.23,59.01,66.78):
  box('Limestone',x,11.377,.46,.59,3.12,5.305)
 # The LG corner returns into the existing western wall.
 box('Granite',5.09,9.83,.42,.41,.81,5.47)
 # Door canopy has metal fascia, translucent panels and hangers.
 for i in range(6):
  x=20.37+1.31*i
  box('Steel',x,10.813,F+3.35,.068,4.37,.114)
  if i<5:
   for j in range(4):box('ShopGlass',x+.655,9.21+1.077*j,F+3.43,1.27,1.04,.038)
 for j in range(5):box('Satin',23.643,8.673+j*1.077,F+3.35,6.66,.057,.056)
 box('Silver',23.64,8.615,F+3.325,6.74,.091,.153)
 for x in (20.47,26.8):
  rod('Satin',(x,8.79,F+3.43),(x,9.24,6.58),.029)
 # Exposed stone joints, stair lights and edge protection.
 for side in (-1,1):
  x=23.65+side*2.353
  for j in range(4):
   box('Steel',x,9.205+j*.398,1.57+j*.137,.054,.15,.071)
   box('WarmWhite',x-.03*side,9.205+j*.398,1.587+j*.137,.021,.114,.033)
  light(23.65+1.935*side,9.465,2.116,13,'ffdeb5',.213,2.6)
 # Lobby identification and blue road number plate on the right pier.
 for key,z,w,h in [('ten',3.73,.793,.26),('street156',3.12,.48,.314),('tax',2.89,.479,.121)]:
  box('Aluminium',19.65,9.136,z-.02,w+.04,.12,h+.04)
  banner(key,19.65,9.067,z,w,h,'RetailPrint')
 # Actual treads and landings, with return walls behind each planting box.
 group='PalaceEntry'
 for k in range(5):
  y=9.18+k*.335;z=F-.155*(4-k)
  box('Granite',23.65,y,.74,4.684,.335,z-.74)
  for t in [0,.038]:box('Charcoal',23.65,y-.125+t,z,4.63,.017,.003)
 box('Granite',23.65,11.768,.67,7.98,2.162,F-.67)
 for side in (-1,1):
  x=23.65+side*2.23
  for j in range(5):
   y=9.22+.492*j;z=1.23+min(1.,j*.492/1.34)*.61
   rod('Silver',(x,y,z-.09),(x,y,z+.815),.031)
  rod('Silver',(x,9.05,1.961),(x,10.56,2.655),.042,12)
  rod('Silver',(x,10.56,2.655),(x,11.47,2.655),.042,12)
  xb=23.65+side*3.16
  box('Granite',xb,9.925,.57,1.62,1.986,1.54)
  box('Wood',xb,9.931,2.112,1.44,1.799,.044)
  for i in range(68):
   x0=xb+rng156.uniform(-.64,.64);y0=rng156.uniform(9.18,10.61)
   rod(rng156.choice(['Leaf','Leaf2','Seafoam']),(x0,y0,2.15),(x0+rng156.uniform(-.18,.18),y0+.097,2.18+rng156.random()*.34),.064,4,.006)
 for i in range(12):
  x=21.995+i*.30
  y=8.743;z=elev(x,y)+.164
  box('Yellow',x,y,z,.294,.307,.014)
  for a in range(4):
   for b in range(4):
    rod('Yellow',(x+a*.067-.1,y+b*.067-.1,z+.013),(x+a*.067-.1,y+b*.067-.1,z+.021),.018,6)
 # Near side of the storefront. Fixed glass and the two open sliding leaves.
 group='PalaceShop'
 box('Granite',31.48,16.417,.62,23.49,7.29,F-.62)
 end_mesh('PalaceFloor')
 box('Ivory',31.48,16.417,5.599,23.48,7.3,.23)
 end_mesh('PalaceCeiling')
 for x in (19.84,43.08):
  box('Ivory',x,16.412,F,.23,7.32,3.83)
  end_mesh('PalaceEnd_'+str(round(x)))
 box('Ivory',31.48,19.995,F,23.52,.175,3.84)
 end_mesh('PalaceRear')
 for a,b in [(19.92,22.37),(24.93,27.52),(27.69,35.37),(35.57,43.21)]:
  n=round((b-a)/1.77);w=(b-a)/n
  for i in range(n):
   x=a+i*w
   wall('ShopGlass',(x,12.851),(x+w,12.851),F+.09,5.547)
   box('Frame',x,12.847,F,.062,.124,3.814)
   box('Satin',x+w/2,12.836,F+.066,w,.109,.105)
   if (a<27 or i==2):banner('tax',x+w*.5,12.805,F+1.412,.513,.121,'RetailPrint')
  box('Frame',b,12.847,F,.072,.135,3.73)
 for x in (22.37,24.93):
  box('Silver',x,12.747,F,.093,.187,2.56)
  rod('Silver',(x,12.601,F+.82),(x,12.601,F+1.52),.024,12)
 box('Shadow',23.65,12.86,F+2.48,7.34,.37,1.274)
 banner('door',23.65,12.664,F+2.673,5.43,.843)
 end_mesh('PalaceShop')
 for x in (31.56,39.31):
  box('Shadow',x,9.404,6.34,6.99,.297,.898)
  banner('store',x,9.248,6.36,6.961,.861)
  box('Granite',x,11.08,.28,7.83,3.6,1.546)
  box('Steel',x,9.339,1.84,7.6,.041,.06)
  for dx in (-2.8,0,2.8):
   rod('Satin',(x+dx,9.833,1.82),(x+dx,9.833,5.77),.289,18)
   rod('Charcoal',(x+dx,9.833,1.72),(x+dx,9.833,2.),.31,18)
   box('LED',x+dx,10.85,5.708,.24,.24,.063)
 end_mesh('PalaceColonnade')
 for j in range(4):
  y=13.35+j*1.88
  for i in range(7):
   x=21.55+i*3.29
   box('Frame',x,y,5.464,3.22,.143,.124)
   box('DisplayStrip',x,y,5.451,3.128,.105,.026)
   for sign in (-1,1):box('Satin',x+1.36*sign,y,5.55,.012,.049,.061)
 for x in [22.72,26.76,31.18,35.68,40.33]:
  for y in (14.64,18.23):light(x,y,5.13,67,'fff5e8',.72,6.13)
 light(23.56,11.65,4.73,113,'fff0c9',.518,5.84)
 end_mesh('PalaceLighting')
 group='PalaceShelves'
 def promo(i,x,y,z,w,m='RetailLetter'):
  box('Frame',x,y,z-.032,w+.06,.074,w*1.48+.062)
  banner('promo'+str(i),x,y-.041,z,w,w*1.48,m)
  # Double-sided merchandising cards face the window and the aisle.
  wall('RetailPrint',(x+w*.5,y+.041),(x-w*.5,y+.041),z,z+w*1.48,tiles['promo'+str((i+2)%4)])
 def range156(key,x,y,z,w):
  box('Frame',x,y,z-.008,w+.026,.109,w*.223+.018)
  banner('range'+str(key),x,y-.061,z,w,w*.223)
 def products(x,y,z,n,palette,side,dense):
  # Rows of boxed skincare and pump bottles. Price lips sit outside the row.
  for t in range(n):
   idx=(t//3+palette+math.floor(x*2)+round(z*22))%8
   if n>10 and rng156.random()<.089:continue
   h=[.182,.169,.132,.211,.224,.171,.148,.18][idx]*rng156.uniform(.929,1.05)
   col=['Ivory','Rose','SkyMilk','Honey','Seafoam','BeautyMint','Clay','White'][idx]
   cx=x+(t-.5*(n-1))*.109+rng156.uniform(-.003,.003)
   if dense and idx in (2,3,4,7):
    rod(col,(cx,y,z),(cx,y,z+h*.8),.042,8)
    rod('Silver' if idx==3 else 'White',(cx,y,z+h*.8),(cx,y,z+h),.026,8)
    if idx==4:box('Frame',cx+.014,y,z+h,.064,.026,.015)
   else:box(col,cx,y,z,.095,.092,h)
   a=cx-.043*side;b=cx+.043*side
   wall('RetailPrint',(a,y-.047*side),(b,y-.047*side),z+.038,z+.105,tiles['box'+str(idx)])
   if t%3==0:box('Ivory',cx+.094,y-.164*side,z-.029,.12,.017,.027)
 def shelf(x,y,index,high=False):
  level=7 if high else 4
  w=2.36
  box('Ivory',x,y,F,w,.764,.235)
  box('Granite',x,y,F+.049,w+.035,.79,.118)
  box('Ivory',x,y,F+.232,w,.093,.301*level)
  for j in range(level+1):
   z=F+.253+j*.301
   box('Ivory',x,y,z-.042,w,.72,.042)
   if j:box('WarmWhite',x,y-.247,z-.053,w-.045,.034,.014)
   if j<level:
    products(x,y-.206,z,21,(j+index)%8,1,not high and j in [1,3])
    if not high:products(x,y+.184,z,21,(j+index+1)%8,-1,False)
  for side in [-1,1]:
   box('Ivory',x+side*1.176,y,F+.182,.045,.774,.301*level+.105)
   box('Satin',x+side*1.176,y-.39,F+.197,.036,.032,.301*level+.064)
  z=F+.26+level*.301
  if high:
   range156(index%8,x,y-.24,z+.112,2.28)
  else:
   range156(index%8,x,y-.197,z+.016,1.461)
   for j in range(3):
    products(x-.734+j*.72,y+.083,z+.02,4,j+index,1,True)
 for j,x in enumerate([21.54,24.12,26.7,29.28,31.86,34.44,37.02,39.6,42.16]):
  if j in [3,7]:
   promo((j//3)%3+1,x,19.628,F+.286,1.947)
  else:shelf(x,19.494,j,True)
  end_mesh('PalaceBackBay_'+str(j))
 for j,x in enumerate([21.51,26.43,29.02,33.4,36.03,40.82]):
  shelf(x,17.43,j+2)
  if j in [0,2,4]:promo(j//2+1,x+1.19,17.008,F+.146,.868,'RetailPrint')
  end_mesh('PalaceIsland_'+str(j))
 for j,x in enumerate([27.43,31.57,35.71,39.85]):
  shelf(x,14.05,j)
  promo((j+1)%4,x-.033,13.52,F+.22,1.31)
  end_mesh('PalaceWindow_'+str(j))
 # Slatted end panels and a darker rebate below the display counters.
 for x in [21.51,26.43,29.02,33.4,36.03,40.82]:
  for side in (-1,1):
   for j in range(13):
    box('Clay',x+side*1.209,17.101+.055*j,F+.136,.03,.049,1.248)
 for xx in (23.41,30.05,36.57,41.43):
  for j in range(14):
   box('Stone',xx,16.1+(j-6.5)*.045,5.568,1.208,.024,.035)
 for j in range(9):
  for y in (14.289,16.287,18.427):
   rod('Satin',(21.34+j*2.47,y,5.548),(21.34+j*2.47,y,5.61),.101,12)
   rod('WarmWhite',(21.34+j*2.47,y,5.538),(21.34+j*2.47,y,5.548),.081,12)
 end_mesh('PalaceTrim')
 # A lit perimeter wall faces the aisle at its eastern end.
 for j in range(64):
  box('Clay',42.925,12.94+j*.109,F,.064,.095,3.73)
 def endcard(key,y,z,w,h):
  box('Frame',42.836,y,z-.036,.127,w+.072,h+.072)
  wall('RetailLetter',(42.766,y+w*.5),(42.766,y-w*.5),z,z+h,tiles[key])
 endcard('store',16.216,F+2.64,5.58,.68)
 for j in range(4):endcard('promo'+str(j),14.16+j*1.368,F+.553,1.286,1.91)
 # Suspended directional panels over the longer aisle.
 for x,key in [(29.4,0),(37.72,7)]:
  for s in (-1,1):
   box('Frame',x,15.76+s*.781,4.83,.016,.016,.765)
   wall('RetailLetter',(x-s*.061,15.76+s*1.05),(x-s*.061,15.76-s*1.05),4.394,4.85,tiles['range'+str(key)])
  box('Frame',x,15.76,4.363,.111,2.16,.502)
 end_mesh('PalaceMerchandising')
 # Cash desk, till, display tables and planters near the entrance.
 x=21.028
 box('Ivory',x,14.636,F,1.98,1.002,1.03)
 box('Clay',x,14.636,F+.982,2.04,1.133,.064)
 box('BeautyMint',x,14.117,F+.829,1.94,.033,.073)
 box('Steel',x,14.674,F+1.03,.147,.107,.41)
 box('Frame',x,14.624,F+1.236,.531,.077,.322)
 banner('tax',x,14.565,F+1.306,.45,.102)
 range156(6,x,14.912,F+2.452,1.581)
 for xx in (-.68,.68):box('Steel',x+xx,14.912,F+2.81,.018,.019,.811)
 end_mesh('PalaceCheckout')
 for x,y,j in [(25.681,14.378,1),(30.942,17.667,2),(38.25,17.967,3)]:
  for z,r,h,m in [(0,.456,.115,'Silver'),(.115,.419,.664,'Clay'),(.779,.473,.086,'Ivory')]:
   rod(m,(x,y,F+z),(x,y,F+z+h),r,24)
  for t in range(3):products(x,y+(t-1)*.197,F+.866,6,j+t,1,True)
  promo(j,x,y+.136,F+1.116,.411)
  box('Steel',x,y+.132,F+.865,.031,.028,.321)
  end_mesh('PalaceTable_'+str(j))
 # Warm pools on the risers and the face of the stone piers.
 for x in [21.49,25.9]:
  box('WarmWhite',x,9.867,5.159,.431,.119,.042)
  light(x,9.514,4.918,68,'ffe5c3',.39,5)
 light(20.5,6.285,4.74,125,'fff4dd',.959,6)
 light(33.19,7.59,4.48,85,'ffe8c6',.66,6)
 for x in [28.41,35.64,42.51]:
  light(x,10.92,5.38,64,'fff7d8',.32,6)
 # Sidewalk sign stands on the landing. Keep the clear doorway 2.56 m wide.
 for x,j in [(22.013,0),(25.643,2)]:
  box('Yellow',x,11.255,F+.172,.652,.096,.958)
  for dx in (-.28,.28):
   rod('Yellow',(x+dx,11.581,F),(x+dx,11.255,F+1.066),.028,6)
   box('Yellow',x+dx,11.255,F,.058,.085,.213)
  banner('promo'+str(j),x,11.197,F+.227,.569,.854,'RetailPrint')
 # Two original product campaigns flank the doors.
 for x,j in [(20.983,2),(26.345,1)]:promo(j,x,12.698,F+.38,1.226,'RetailPrint')
 for x,y,model,rot in [(21,15.47,1,-89),(26.867,18.511,3,92),(32.61,16.608,2,80),(36.53,14.94,0,-77),(39.36,16.781,4,24)]:
  objects.append(['Local'+str(model),x,y,F,rot])
 end_mesh('PalaceShelves')
place156()

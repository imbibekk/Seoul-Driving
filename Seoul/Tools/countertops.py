"""Small retail sets, measured from the front edge and top of each counter."""
mat('Price','ffffff',.56,0,.145,'market.png')
mat('PaperLamp','ffd5a2',.45,.04,1.52)
mat('Ink','272432',.77)
mat('Cotton','ecd8b3',.83)
mat('Honey','b86428',.48)
mat('SaltBread','e29e4f',.48)
mat('Gochu','ad2610',.265)
mat('Cider','df9831',.22,.06)
mat('Herb','83af42',.48)
mat('Kraft','bb804b',.69)
def counter(i,x0,y0,z0):
 seed=random.Random(2904+i)
 def pt(dx,y,h):return (x0-1.8+dx,y0+y,z0+1.034+h)
 def cub(m,x,y,z,d,w,h):box(m,*pt(x,y,z),d,w,h)
 def pin(m,x,y,z,r,h,s=None,n=12):rod(m,pt(x,y,z),pt(x,y,z+h),r,n,s)
 def sign(key,x,y,h,w,H):
  wall('Price',pt(x,y+w*.5,h)[:2],pt(x,y-w*.5,h)[:2],z0+1.034+h,z0+1.034+h+H,tiles[key])
 def roundel(m,x,y,h,D,W,H,n=14):
  def spot(a,b):
   az=2*pi*a/n;lat=pi*(b/7.-.5)
   return pt(x+D*cos(az)*cos(lat),y+W*sin(az)*cos(lat),h+H*sin(lat))
  for j in range(7):
   for k in range(n):quad(m,spot(k,j),spot(k+1,j),spot(k+1,j+1),spot(k,j+1))
 def tray(y,z,w,d=.49):
  cub('Wood',.315,y,z,d,w,.022)
  cub('Parchment',.315,y,z+.022,d-.035,w-.04,.006)
  for s in [-1,1]:
   cub('Kraft',.315+s*(d-.018)*.5,y,z+.02,.018,w,.039)
   cub('Honey',.315,y+s*(w-.02)*.5,z+.02,d-.025,.018,.039)
 def rack(y,w):
  for t in [-.5,.5]:
   for v in [.095,.54]:pin('Bronze',v,y+t*w,0,.012,.76)
   rod('Bronze',pt(.095,y+t*w,.76),pt(.54,y+t*w,.76),.013)
  cub('Espresso',.32,y,.345,.476,w+.031,.029)
  cub('Wood',.32,y,.76,.476,w+.031,.035)
  for h in [.32,.74]:cub('Lamp',.29,y,h,.015,w-.042,.012)
 def handles(x,y,z,w):
  for j in range(12):
   def arch(k):return pt(x,y+w*cos(pi*k/12),z+.135*sin(pi*k/12))
   rod('Cotton',arch(j),arch(j+1),.006,5)
 def tote(x,y,z,w=.283):
  cub('Kraft',x,y,z,.098,w,.333)
  cub('Cotton',x-.052,y,z,.01,w,.33)
  sign('card4',x-.059,y,z+.06,.16,.205)
  for t in [-1,1]:handles(x+t*.04,y,z+.321,w*.27)
 def stack(x,y,z):
  for j in range(5):
   cub(['Ink','GreenTile','Cotton','Blue','Feldspar'][(int(abs(y)*11)+j)%5],x+seed.uniform(-.016,.016),y+seed.uniform(-.008,.008),z+j*.052,.308,.38,.052)
   cub('Enamel',x-.165,y-.117,z+.01+j*.052,.013,.067,.023)
 def bread(x,y,z,kind):
  m=['Honey','SaltBread','Kraft'][kind%3]
  roundel(m,x,y,z+.046,.078,.104,.047)
  for t in [-1,0,1]:
   rod('SaltBread' if kind%3==0 else 'Parchment',pt(x-.032,y+t*.038-.01,z+.085),pt(x+.033,y+t*.038+.01,z+.085),.0042,6)
  for j in range(6):
   a,b=seed.uniform(-.024,.024),seed.uniform(-.038,.038)
   cub('Cotton',x+a,y+b,z+.089,.006,.004,.003)
 def sleeve(x,y,z,w,j):
  cub('Ink',x,y,z,.024,w,w)
  sign('album'+str(j%8),x-.014,y,z+.002,w-.004,w-.004)
 def turntable(x,y):
  cub('Frame',x,y,.01,.35,.45,.074)
  pin('Silver',x,y,.084,.157,.01,n=32)
  pin('Rubber',x,y,.094,.149,.01,n=32)
  pin('Red',x,y,.104,.043,.003,n=24)
  pin('Silver',x,y,.107,.008,.019)
  pin('Steel',x+.11,y+.168,.084,.029,.062)
  rod('Aluminium',pt(x+.11,y+.168,.146),pt(x-.085,y+.078,.116),.008)
 def cup(x,y,h):
  pin('Parchment',x,y,h,.031,.125,.053)
  pin('Red',x,y,h+.042,.04,.051,.049)
  pin('White',x,y,h+.119,.057,.009)
  pin('Cider',x,y,h+.127,.049,.004)
 # Color-coded laminated prices and a dark metal sandwich board below the valance.
 for j,y in enumerate([-.86,.66]):
  cub('Frame',-.011,y,-.159,.036,.327,.141)
  sign('ticket'+str(2*i+j),-.034,y,-.151,.307,.124)
 for s in [-1,1]:
  cub('Bronze',.228,-1.5+s*.163,0,.061,.029,.635)
 cub('Wood',.229,-1.5,.051,.061,.398,.619)
 sign('stand'+str(i),.196,-1.5,.067,.361,.582)
 cub('Espresso',.38,1.528,.01,.265,.342,.113)
 cub('Espresso',.35,1.528,.122,.059,.303,.191)
 cub('LED',.317,1.528,.189,.008,.203,.054)
 # Separate preparation shelf and a seller behind each service opening.
 cub('Wood',2.079,0,-.38,.596,3.481,.273)
 cub('Granite',2.079,0,-.106,.63,3.489,.041)
 for j in range(14):
  y=-1.538+.236*j
  pin(['Kraft','MintWall','Parchment','Cider','GreenTile'][(i+j)%5],1.94,y,-.064,.064,.176)
  pin('Silver',1.94,y,.112,.065,.023)
 if i==0:
  rack(-.72,1.044)
  for y in [-.954,-.492]:
   for z in [.01,.38]:stack(.31,y,z)
  for j in range(3):tote(.29,.21+j*.36,0)
  stack(.28,1.201,.007)
  tote(.305,-.73,.795)
  for j in range(4):tote(2.158,-1.17+.71*j,-.062,.326)
 elif i==1:
  # A compact printer, camera and lit contact-sheet display.
  cub('Parchment',.293,-.992,0,.406,.546,.428)
  cub('Rubber',.087,-.992,.145,.012,.387,.039)
  cub('Blue',.057,-.992,.123,.123,.303,.009)
  pin('Go',.139,-.835,.427,.016,.012)
  for j in range(3):
   y=-.324+j*.355
   cub('Feldspar',.25,y,0,.16,.257,.028)
   cub('Dark',.29,y,.025,.038,.23,.329)
   sign('card'+str(j+1),.269,y,.05,.215,.288)
  pin('Steel',.32,.922,0,.028,.328)
  cub('Steel',.322,.922,.306,.195,.332,.186)
  rod('Rubber',pt(.229,.922,.399),pt(.11,.922,.399),.077,24)
  rod('Glass',pt(.109,.922,.399),pt(.102,.922,.399),.058,24)
  for j in range(2):
   h=.76+.38*j
   rod('Ink',pt(1.525,-1.77,h+.06),pt(1.525,1.77,h+.06),.006)
   for l in range(10):
    y=-1.495+l*.331
    cub('Cotton',1.521,y,h-.234,.013,.249,.291)
    sign('card'+str((l+3*j)%8),1.51,y,h-.225,.229,.276)
    cub('Kraft',1.509,y,h+.012,.022,.022,.085)
 elif i==2:
  rack(-.526,1.367)
  for j,z in enumerate([.004,.376,.796]):
   tray(-.526,z,1.308,.435)
   for a in range(2):
    for l in range(6):bread(.224+a*.177,-1.059+.213*l,z+.029,j)
  tray(.744,.007,1.063)
  for j in range(4):
   for k in range(2):bread(.199+.215*k,.397+.234*j,.034,0)
  for j in range(4):
   y=.388+j*.233
   cub('Kraft',.487,y,.113,.088,.181,.257)
   sign('ticket4',.441,y,.238,.146,.063)
   cub('Honey',.49,y,.368,.099,.184,.018)
 elif i==3:
  rack(-.712,1.124)
  for j,z in enumerate([.004,.376,.795]):
   for l in range(3):sleeve(.191,-1.07+.354*l,z,.318,j*3+l)
  turntable(.32,.357)
  tray(.957,0,.441)
  for j in range(12):sleeve(.139+j*.031,.957,.037,.33,j+4)
 else:
  # Stainless warming trays, rice cakes, skewered fish cakes and paper cups.
  for j in range(2):
   y=-.856+j*.818
   cub('Steel',.328,y,.002,.49,.787,.173)
   cub('Silver',.328,y,.172,.518,.796,.021)
   cub('Gochu' if not j else 'Cider',.328,y,.193,.473,.74,.008)
   if not j:
    for l in range(57):
     u=seed.uniform(.143,.508);v=y+seed.uniform(-.315,.315);a=seed.random()*pi
     rod('Honey' if l%5 else 'SaltBread',pt(u-.042*cos(a),v-.042*sin(a),.203),pt(u+.042*cos(a),v+.042*sin(a),.213),.017,8)
     cub('Herb',u,v,.227,.016,.01,.003)
   else:
    for k in range(3):
     for l in range(6):
      u=.162+k*.159;v=y-.294+.119*l
      rod('Cotton',pt(u,v,.195),pt(u+.025,v+(l-2)*.02,.527+seed.uniform(-.06,.062)),.005,6)
      for n in range(3):roundel('Kraft' if n%2 else 'SaltBread',u,v,.207+.042*n,.04,.047,.027,8)
  for j in range(4):
   for k in range(3):cup(.155+k*.159,.474+.207*j,.001)
  for j in range(2):
   pin(['Red','Yellow'][j],.44,1.212-j*.146,.132,.042,.146)
   pin('White',.44,1.212-j*.146,.278,.047,.069,.009)
 # A warm globe and original menu panel in the awning's shade.
 pin('Steel',-.329,1.465,.988,.013,.602)
 roundel('PaperLamp',-.329,1.465,.841,.131,.129,.19)
 for h in [.645,1.018]:pin('Frame',-.329,1.465,h,.083,.031)
 cub('Frame',-.063,-1.415,.822,.034,.518,.557)
 sign('splash'+str(i),-.082,-1.415,.831,.5,.539)
 for j in [-1,1]:pin('Silver',-.063,-1.415+j*.19,1.366,.006,.287)
 objects.append(['Local'+str([1,4,0,1,0][i]),*pt(1.162,[.118,.541,.862,.51,-.327][i],-.904),[170,205,181,153,193][i]])
 light(*pt(.47,.12,1.327),34,'ffe0ba' if i!=1 else 'e6eeff',.46,3.6)

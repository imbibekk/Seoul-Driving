# Site-specific frontages, expressed in the ground plan's local basis. Glazing
# reveals, signs and window frames are independent from the shop backdrop.
retail=json.loads((out/'frontage.json').read_text())
mat('ShopSign','ffffff',.35,.03,.62,'redroad.png')
mat('FlagSign','ffffff',.28,.06,.99,'redroad.png')
mat('RoadMark','e3d8cd',.58,0,.045,'redroad.png')
mat('Espresso','33271f',.41,.16)
mat('Parchment','ffedcb',.73)
mat('MintWall','319277',.32,.18)
mat('Blush','f67999',.36,.07)
mat('Cobalt','264795',.29,.43)
mat('Feldspar','aa8775',.54,.15,0,'granite_tile_Diffuse.jpg','granite_tile')
mat('WarmRoom','d1b698',.27,.11,.47,'shops.png')
mat('Amber','ffd28d',.32,.1,5.1)
mat('Porcelain','eadcca',.32,.19)
mat('R2','e3554e',.366,0,0,'square_concrete_pavers_Diffuse.jpg','worn_asphalt')
# Shop assignment for each OSM way. Where coordinates refer to a shared
# building they identify a tenant, not the exact doorway or suite.
venues={
 358991856:('fashion','crema','coffee',3,1,6411666016),
 358995050:('green','brown','coffee',7,1,6411665658),
 358991857:('food','eros','eros',5,2,13946953068),
 358995049:('studio','coffee','coffee',3,1,6411666500),
 358989652:('pop','pop','photo',8,3,11747581884),
 358989654:('tea','pie','food',1,2,13946954469),
 358991859:('vinyl','night','music',8,2,None),
 358991860:('fashion','photo','shop',3,3,None),
 358991862:('food','music','food',5,6,None),
 358991863:('photo','club','club',6,1,None),
 358991864:('bake','night','food',7,2,None),
 358989653:('fashion','hotel','shop',3,1,None),
 358989658:('bake','music','music',7,2,None),
 358989659:('food','club','club',2,6,None),
 358989660:('photo','night','photo',3,1,None),
 358989661:('vinyl','pie','food',8,5,None),
 299767126:('mart','mart','mart',3,3,10172773817),
 299767125:('fashion','photo','shop',3,1,None),
 298530930:('food','music','food',5,6,None)}
def mall_side(i,u,v):
 if i in (299767126,299767125,298530930):return v>.8
 if i in (358991856,358991857):return v<-.65 or u<-.8
 if i in (358995049,358995050):return v>.65 or u<-.8
 return i in venues and (u<-.72 if i>358990000 else u>.72)
def facade(i,L,base,height,n,at,trim,face):
 lower,upper,flag,shop,room,node=venues[i]
 if node:
  pos=retail[str(node)]['local']
  assert math.dist(at(.5*L),pos)<18
 glint='MintWall' if lower=='green' else 'Blush' if lower=='studio' else 'Cobalt' if lower=='photo' else 'Espresso'
 style='Frame' if upper in ('crema','music','club','night','pie') else 'Porcelain' if upper in ('brown','eros','hotel') else 'Feldspar'
 # Solid backing behind recessed glass and a deep fascia.
 face('Shadow',0,L,-.69,-2,height)
 trim('Charcoal',L/2,-.195,-.55,L,.95,.675)
 trim(glint,L/2,.076,3.129,L,.61,1.05)
 span=max(1,round(L/4.56))
 w=L/span
 def glazing(material,s,t,d,h,H,tile):
  x,y,X,Y=uv(tile)
  face(material,s,t,d,h,H,(x+.004,y+.095,X-.004,Y-.008))
 for j in range(span):
  s=j*w;t=(j+1)*w;c=(s+t)*.5
  glazing('WarmRoom' if j%2 else 'Shop',s,t,-.61,.055,3.21,shop)
  trim('Stone',c,-.19,.037,w,.94,.06)
  trim('Steel',c,-.25,3.03,w,1.26,.079)
  trim('Lamp',c,.061,3.019,w*.81,.083,.025)
  for h in [.145,2.61,2.99]:trim('Aluminium',c,.078,h,w,.118,.04)
  for q in [0,.266,.507,.764,1]:
   trim('Frame',s+w*q,.071,.08,.052,.141,2.972)
  for q in [-.068,.068]:
   trim('Silver',c+q,.21,.846,.025,.022,.712)
   for h in [.86,1.53]:trim('Satin',c+q,.163,h,.024,.096,.021)
  # Round side tables in the recessed cafe bays.
  if shop in (1,2,5,7):
   for dx in [-.31,.31]:
    px,py=at(c+w*dx,-.273)
    rod('Espresso',(px,py,base+.095),(px,py,base+.916),.039,8)
    rod('Wood',(px,py,base+.88),(px,py,base+.953),.266,18)
    rod('Parchment',(px,py,base+.958),(px,py,base+1.131),.059,12,.078)
    rod('Frame',(px,py,base+2.49),(px,py,base+3.056),.013,6)
    rod('Amber',(px,py,base+2.309),(px,py,base+2.51),.153,12,.051)
  if j%2==0:
   light(*at(c,.49),base+2.91,67,'ffc499' if shop in (5,7,1,2) else 'e2f4ff',.82,6)
 for j in range(max(1,round(L/9))):
  width=L/max(1,round(L/9));c=(j+.5)*width
  a=min(width*.474,3.95)
  face('ShopSign',c-a,c+a,.39,3.157,4.145,tiles['mall_'+lower])
 trim('Aluminium',L/2,.163,4.18,L,.5,.118)
 # Tall windows with lamps behind the frames, separate floor and spandrel.
 rise=(height-4.34)/max(1,n-1)
 for floor in range(max(n-1,1)):
  h=4.32+floor*rise
  trim(style,L/2,-.096,h,L,.82,.402)
  trim('Shadow',L/2,-.24,h+rise-.35,L,.84,.36)
  for j in range(span):
   s=j*w;c=s+w/2
   if floor<2 or upper=='crema':
    glazing('WarmRoom',s,s+w,-.528,h+.39,h+rise-.285,room)
   else:face('Pane' if (j+floor)%3 else 'Office',s,s+w,-.529,h+.34,h+rise-.28,uv(4))
   for f in [0,.333,.667,1]:
    trim(style if f in (0,1) else 'Steel',s+w*f,.012,h+.36,.143 if f in (0,1) else .062,.412,rise-.45)
   for off in [.41,1.17,rise-.37]:trim('Steel',c,.062,h+off,w,.173,.065)
   if floor<2:
    px,py=at(c,-.178)
    rod('Steel',(px,py,base+h+rise-.345),(px,py,base+h+rise-.849),.014,6)
    rod('Amber',(px,py,base+h+rise-.976),(px,py,base+h+rise-.789),.145,12,.058)
  if floor==0:
   trim(style,L*.5,.16,h+rise-.945,L,.54,.982)
   a=min(L*.476,3.949)
   face('FlagSign',L*.5-a,L*.5+a,.468,h+rise-.921,h+rise+.017,tiles['mall_'+upper])
   if upper in ('crema','brown'):
    for idx in range(5):trim('Silver',L/2,.227,h+rise+.355+idx*.089,L,.284,.031)
 for q in [0,L]:trim(style,q,.03,-.45,.219,1.47,height+.75)
 trim(style,L/2,.095,height-.07,L+.29,.799,.32)
 for k in range(1,6):trim('Steel',L/2,.051,height+.28+k*.145,L,.069,.025)
 for j in range(round(L/1.08)+1):trim('Frame',j*L/round(L/1.08),.03,height+.11,.037,.035,.95)
 if L>5 and upper not in ('crema','brown'):
  q=L-.65;trim('Frame',q,.954,4.45,.248,1.316,3.996)
  for h in [4.81,7.85]:trim('Steel',q,.48,h,.101,1.22,.074)
  for s in [-1,1]:
   A=at(q+.129*s,.338);B=at(q+.129*s,1.575)
   if s>0:A,B=B,A
   wall('FlagSign',A,B,base+4.527,base+8.355,tiles['flag_'+flag])

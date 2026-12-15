"""Build the City heritage layer from matched footprints. Units are east/south metres.
The roof profile, joinery, stair dimensions and colour schemes are interpretations.
The engine keeps each original polygon for collision and attaches its mesh at the local grade.
"""
from court_sites import root,metro,Polygon,struct,json,math,zlib,hashlib,np,Counter
from PIL import ImageFont,Image,ImageDraw
import shapely as sh
from shapely.affinity import affine_transform
from itertools import groupby
from math import floor,ceil,pi,sin,cos,hypot,dist
src=root/'Reference/Courts'
rows=json.loads((src/'Sites.json').read_bytes())['sites']
dest=metro/'Courts'
dest.mkdir(exist_ok=True)
stone=0xbdb5a5; light=0xd1cbbd; grey=0x938f88; charcoal=0x33383b; edge=0x63656a
red=0x963c29; black=0x382322; jade=0x246050; green=0x337562; turquoise=0x549d86
ochre=0xd59d45; coral=0xb35b3b; cream=0xe3d3a7
main={'근정전','인정전'}
big=main|{'숭정전','중화전','명정전','경회루'}
double=main|{'근정문','흥례문','돈화문','홍화문','석어당'}
featured=big|double|{'수정전','대한문','교태전','강녕전','사정전','영휘원 정자각','삼릉공원 재실'}
record=struct.Struct('<I9f')
def triangle(shade,a,b,c):
 global triangles
 triangles+=record.pack(shade,*a,*b,*c)
def face(col,a,b,c,d):
 triangle(col,a,b,c);triangle(col,a,c,d)
def prism(col,x,y,z,w,d,h):
 if min(w,d,h)<=0:return
 a=x-w/2;b=x+w/2;c=y-d/2;e=y+d/2;q=z+h
 face(col,(a,c,q),(b,c,q),(b,e,q),(a,e,q))
 for i,j,k,l in [(a,c,b,c),(b,c,b,e),(b,e,a,e),(a,e,a,c)]:
  face(col,(i,j,z),(k,l,z),(k,l,q),(i,j,q))
def post(col,x,y,z,r,h,n=8):
 for i in range(n):
  a=i*2*pi/n;b=a+2*pi/n
  l=x+r*cos(a);m=y+r*sin(a);p=x+r*cos(b);q=y+r*sin(b)
  face(col,(l,m,z),(p,q,z),(p,q,z+h),(l,m,z+h))
def line(col,a,b,r,h):
 dx=b[0]-a[0];dy=b[1]-a[1];w=hypot(dx,dy)
 if w<.001:return
 x=dy*r/w;y=-dx*r/w
 def pt(v,k):return v[0]+k*x,v[1]+k*y,v[2]+(0 if k else h)
 face(col,pt(a,1),pt(b,1),pt(b,0),pt(a,0))
 face(col,pt(a,0),pt(b,0),pt(b,-1),pt(a,-1))
def roof(w,d,z,h,skirt=False):
 # Intersect four curved sheets along hips. Above the hip, stop shortening
 # the ridge and close the vertical gable with painted tympana.
 A=w/2;B=d/2
 rise=min(1.45,B*.16)
 limit=.51 if not skirt else 1.
 cut=min(B*limit,A*.65)
 samples=10 if high else 5
 steps=8 if high else 4
 def section(s):return A-cut*min(1.,s/limit),B*(1.-s*(.68 if skirt else 1.))
 def point(s,k,j):
  x,y=section(s)
  u,v=((k,1),(-1,k),(-k,-1),(1,-k))[j]
  return x*u,y*v,z+h*(.29*s+.71*s*s)+rise*(abs(k)**4)*(1.-s)**2
 for j in range(4):
  count=2*samples
  def band(s,k):return point(s,k,j)
  def ht(v,t):return v[0],v[1],v[2]+t
  for i in range(count):
   a=i/samples-1;b=(i+1)/samples-1
   p,q=band(0,a),band(0,b)
   # Exposed rafter edges, two fascia strips, and a deep painted soffit.
   face(0x312d2d,ht(p,-.20),ht(q,-.20),q,p)
   face(jade,ht(p,-.36),ht(q,-.36),ht(q,-.20),ht(p,-.20))
   face(0x3b493a,ht(q,-.36),ht(p,-.36),(p[0]*.66,p[1]*.66,z-.68),(q[0]*.66,q[1]*.66,z-.68))
   for r in range(steps):
    s=r/steps;t=(r+1)/steps
    if j%2 and not skirt and s>=limit:break
    if j%2 and not skirt:t=min(t,limit)
    face((0x35383e,0x383b41,0x353940,0x383c42)[(i*3+j+r//4)%4],band(s,a),band(s,b),band(t,b),band(t,a))
  if high:
   # The black tile courses fan gently toward the ridge.
   n=int((w if j%2==0 else d)/.255)
   for i in range(1,n):
    k=2*i/n-1
    for r in range(steps if j%2==0 or skirt else steps//2):
     a=band(r/steps,k);b=band((r+1)/steps,k)
     line(0x505159,a,b,.052,.069)
    p=band(0,k);q=band(.20,k)
    line(0xb0ac93,ht(p,-.37),(p[0]*.86,p[1]*.86,z-.58),.055,.062)
  for r in range(steps):
   s=r/steps;t=(r+1)/steps
   if not skirt and s>=limit:break
   if not skirt:t=min(t,limit)
   line(0x646469,band(s,-1),band(t,-1),.18,.28)
  if j%2 and not skirt:
   x=section(limit)[0]*(-1 if j==1 else 1)
   y=section(limit)[1];crest=z+h;low=z+h*(.29*limit+.71*limit**2)
   triangle(0xd4c9ad,(x,-y,low),(x,y,low),(x,0,crest))
   for sign in [-1,1]:
    for r in range(4):
     a=limit+(1-limit)*r/4;b=limit+(1-limit)*(r+1)/4
     def end(t):return x,sign*section(t)[1],z+h*(.29*t+.71*t*t)+rise*(1.-t)**2
     line(edge,end(a),end(b),.165,.22)
     face(0x653127,end(a),end(b),(x,sign*section(b)[1],low),(x,sign*section(a)[1],low))
   prism(jade,x,0,low-.18,.19,2*y,.23)
 if not skirt:
  length=2*(A-cut)
  prism(0x545257,0,0,z+h-.06,length+.32,.45,.40)
  for s in [-1,1]:
   prism(edge,s*length*.5,0,z+h+.23,.39,.43,.37)
   if high:
    for i in range(4):prism(0x45474a,s*(length*.5+i*.087),0,z+h+.56+i*.094,.34,.32-.032*i,.104)
def terrace(w,d,z,h,fancy):
 # Each terrace has independent railings with an opening at the central stairs.
 prism(grey,0,0,z-1.5,w,d,h+1.5)
 prism(stone,0,0,z+h*.12,w+.06,d+.06,h*.72)
 prism(light,0,0,z+h-.18,w+.39,d+.39,.18)
 if not fancy:return
 for side in [-1,1]:
  N=int(w/1.8)
  for i in range(N+1):
   x=w*(i/N-.5)
   if abs(x)<3.5:continue
   y=side*(d/2-.15)
   prism(light,x,y,z+h,.23,.23,1.03)
   prism(stone,x,y,z+h+1.03,.3,.3,.13)
   if abs(x-w/N)>=3.5 and i:
    for top in [.21,.77]:prism(light,x-w/N*.5,y,z+h+top,w/N,.17,.15)
    for m in [.25,.5,.75]:prism(stone,x-w/N*m,y,z+h+.34,.12,.12,.46)
  N=int(d/1.8)
  for i in range(N+1):prism(light,side*w/2,d*(i/N-.5),z+h,.22,.22,1.06)
  for top in [.22,.77]:prism(light,side*w/2,0,z+h+top,.17,d,.17)
  for i in range(7):
   top=(i+1)*h/7
   prism(light,0,side*(d/2+(6.5-i)*.32),z-.17,7.7,.33,top+.17)
def plaque(y,z,width,label):
 # Render raised lettering as horizontal runs so it remains legible at grazing angles.
 font=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',38,index=1)
 text=label[::-1];mask=Image.new('L',(len(text)*43,56));draw=ImageDraw.Draw(mask)
 draw.text((mask.width/2,mask.height/2),text,font=font,fill=255,anchor='mm')
 mask=mask.crop(mask.getbbox())
 scale=width/(mask.width+20);height=(mask.height+12)*scale
 prism(ochre,0,y,z-height/2,width,.15,height)
 prism(0x201f20,0,y+.07,z-height/2+.043,width-.09,.06,height-.086)
 for j,row in enumerate(np.asarray(mask)>90):
  ends=np.flatnonzero(np.diff(np.r_[False,row,False]))
  for a,b in zip(ends[::2],ends[1::2]):
   x=(a-mask.width*.5)*scale;u=(b-mask.width*.5)*scale;t=z+(mask.height*.5-j)*scale
   face(0xefd998,(x,y+.102,t),(u,y+.102,t),(u,y+.102,t-scale),(x,y+.102,t-scale))
def gallery(w,d,z,h,n,m,openway=False,upper=False):
 radius=min(.32,w*.038,h*.062)
 for side in range(4):
  length,depth,N=(w,d,n) if side%2==0 else (d,w,m)
  def xy(a,b):return [(a,b),(-b,a),(-a,-b),(b,-a)][side]
  def strip(col,x,y,low,l,t,ht):
   a,b=xy(x,depth/2+y)
   if side%2:l,t=t,l
   prism(col,a,b,z+low,l,t,ht)
  def panel(col,x,y,low,wide,tall):
   a,b=xy(x+wide/2,depth/2+y);c,e=xy(x-wide/2,depth/2+y)
   face(col,(a,b,z+low),(c,e,z+low),(c,e,z+low+tall),(a,b,z+low+tall))
  for i in range(N):
   x=length*(i/N-.5);l=length/N;mid=x+l*.5
   a,b=xy(x,depth/2)
   post(red,a,b,z,radius,h,10 if high else 6)
   if high:
    prism(stone,a,b,z-.05,.78,.78,.23)
    post(0x702e22,a,b,z+.19,radius*1.08,.2)
   passage=name in ['근정문','흥례문'] and not upper and side%2==0 and i==N//2
   if passage:
    for sign in [-1,1]:
     strip(0x7a3022,mid+sign*l*.428,0,0,.28,2.64,h*.7)
     for j in range(6):panel(ochre,mid+sign*l*.428,1.33,.3+j*.44,.12,.13)
   elif not openway:
    panel(0x59322b,mid,-.095,0,l,h)
    panel(0x17302c,mid,-.075,h*.15,l*.93,h*.6)
    if high:
     for i2 in range(1,16):panel(0x4e8171,mid+l*(i2/16-.5),-.046,h*.16,.044 if i2%4 else .099,h*.55)
     for i2 in range(1,11):panel(0x447263,mid,-.041,h*(.14+.054*i2),l*.93,.048)
     panel(green,mid,-.021,.1,l*.92,h*.13)
     for f in [-.34,-.115,.115,.34]:panel(0x225147,mid+f*l,.002,.15,l*.188,h*.093)
    else:
     for i2 in range(1,6):panel(green,x+l*i2/6,-.05,.27,.062,h*.65)
   elif pavilion or upper:
    strip(red,mid,.04,.76,l,.135,.14)
    for k in range(1,6):panel(red,x+l*k/6,.06,0,.105,.79)
   if high:
    for k in (0,.5):
     q=x+l*k
     for j in range(3):
      strip([jade,red,green][j],q,.17+j*.18,h-1.36+j*.28,1.2-j*.27,.57+j*.45,.23)
      panel([turquoise,cream,ochre][j],q,.47+j*.408,h-1.309+j*.28,.63-j*.16,.114)
    for k in range(1,10):
     panel(0x78ab86,x+l*k/10,.23,h-.8,.158,.17)
  for col,low,deep,ht in [(jade,h*.71,.28,h*.18),(red,h-.43,.39,.42)]:
   strip(col,0,deep*.21,low,length+.2,deep,ht)
  if high:
   for j,col in enumerate((turquoise,ochre,green,cream)):
    panel(col,0,.313,h-.38+.085*j,length+.2,.052)
   for k in range(N*4):
    panel(0xb77346,length*((k+.5)/(4*N)-.5),.21,h*.72,.115,.12)
def build_hall():
 w,d=site['width'],site['depth']
 if pavilion:
  # The supplied polygon measures the pavilion platform. Orient the long axis east.
  w,d=site['depth'],site['width']
  u,v=site['u'];site['u']=[-v,u]
  terrace(w,d,.01,.51,False)
  w*=.91;d*=.695
  for i in range(8):
   for j in range(6):
    x=(i/7-.5)*w;y=(j/5-.5)*d
    if i in [0,7] or j in [0,5]:prism(0xc1bcad,x,y,.45,.78,.78,4.9)
    else:post(stone,x,y,.45,.48,4.9,12)
  prism(0x6a3527,0,0,5.32,w+1.4,d+1.4,.6)
  gallery(w,d,5.92,5.69,7,5,True,True)
  roof(w+6.4,d+6.4,11.85,6.93)
  return 19.8
 royal=name in main
 gate=name.endswith('문') or name.endswith('건춘문')
 podium=3.1 if royal else 1.48 if name in big else .42 if gate else .70
 if royal:
  terrace(w+8.1,d+8.1,-.02,1.55,True)
  terrace(w+3.25,d+3.25,1.53,1.57,True)
  # Two rows of rank stones and a three-part central path.
  for sign in [-1,1]:
   for k in range(12):
    y=d/2+8+k*4.12
    if y>=(78 if name=='근정전' else 63):break
    x=sign*6.35
    prism(grey,x,y,-1.1,.84,.71,1.4)
    prism(light,x,y,.29,.47,.22,.79)
    prism(stone,x,y,1.08,.41,.22,.085)
  if name=='근정전':
   # Sandstone flagstones. Closely spaced joints break up the broad approach.
   rng=np.random.default_rng(1395)
   for i in range(98):
    y=-31.+1.164*i
    x=-47.4
    while x<47.3:
     length=min(rng.uniform(1.05,1.97),47.4-x)
     tone=int(rng.integers(0,6))
     tint=(0xaca698,0xb5afa1,0xbcb4a4,0xaaa397,0xaea797,0xb2ac9f)[tone]
     face(tint,(x,y,.154),(x+length-.014,y,.154),(x+length-.014,y+1.148,.154),(x,y+1.148,.154))
     x+=length
   for i in range(54):
    y=21.35+i*1.16
    for x in range(-4,5):
     tint=(0xc3baac,0xbab6ad,0xc6c2bb,0xbcb9b0,0xc8bcaa)[(x*47+i*i+11*x*i)%5]
     prism(tint,x*1.04,y,.13,1.028,1.149,.106 if abs(x)<=1 else .058)
 else:terrace(w,d,-.12,podium+.12,name in big)
 w*=.82 if high else .86;d*=.8 if high else .85
 h=6.6 if royal else 5.7 if name in big else 4.52 if name in double else min(4.53,max(2.82,d*.48))
 n=5 if name in main or name=='돈화문' else 3 if gate or name in big else max(1,round(w/3.6))
 m=5 if royal else max(1,round(d/4))
 gallery(w,d,podium,h,n,m,name in ['하향정','창경궁 함인정','함인정'])
 z=podium+h+.195
 if name in double:
  eave=min(d*.45,6.15)
  roof(w+eave,d+eave,z,2.7 if royal else 1.85,True)
  prism(0x442921,0,0,z-.45,w*.835,d*.785,2.07 if royal else 1.26)
  z+=1.58 if royal else .78
  w*=.84;d*=.79
  h=5.31 if royal else 3.84
  gallery(w,d,z,h,n,3,False,True)
  z+=h+.16
 billboard={'근정전':'勤政殿','인정전':'仁政殿','중화전':'中和殿','명정전':'明政殿','근정문':'勤政門','흥례문':'興禮門','돈화문':'敦化門','홍화문':'弘化門','수정전':'修政殿','교태전':'交泰殿','강녕전':'康寧殿','사정전':'思政殿','대한문':'大漢門','숭정전':'崇政殿'}
 if name in billboard:plaque(d*.5+1.62,z-1.44,min(w*.31,4.85 if royal else 3.16),billboard[name])
 pitch=min(7.1,max(1.64,d*.35))
 eave=min(6.3 if high else 3.1,d*.51)
 roof(w+eave,d+eave,z,pitch)
 return z+pitch+.91
def bend():
 # Concave galleries and detached wings. Triangulate the inward contours,
 # keeping the actual courts open and all eave loops continuous.
 u,v=site['u'];x,y=site['center']
 p=affine_transform(Polygon(site['outline'],site['holes']),[u,v,-v,u,-u*x-v*y,v*x-u*y]).buffer(0)
 low=3.41 if site['fill']<.5 else 4.35
 if site['id']=='279961010':low=2.86
 h=low+2.7
 for ring in [p.exterior,*p.interiors]:
  for a,b in zip(ring.coords,list(ring.coords)[1:]):
   width=dist(a,b)
   if width<.001:continue
   for bottom,top,tint in [(-1.,.61,stone),(.61,low-.61,0x5c372b),(low-.61,low,jade)]:
    face(tint,(*a,bottom),(*b,bottom),(*b,top),(*a,top))
   n=max(1,round(width/3.))
   for j in range(n):
    x=a[0]+(b[0]-a[0])*j/n;y=a[1]+(b[1]-a[1])*j/n
    prism(red,x,y,.56,.28,.28,low-.56)
    if width/n>1.:
     dx=(b[0]-a[0])/n;dy=(b[1]-a[1])/n
     for side in [-.041,.041]:
      def pt(t,z):return x+t*dx+side*dy,y+t*dy-side*dx,z
      face(0x2b483f,pt(.1,.86),pt(.9,.86),pt(.9,low-.68),pt(.1,low-.68))
 surface=p.buffer(.64,join_style='mitre',mitre_limit=2)
 def height(coord):return low+min(2.7,surface.boundary.distance(sh.Point(coord))*.49)
 for ring in [surface.exterior,*surface.interiors]:
  for a,b in zip(ring.coords,list(ring.coords)[1:]):
   face(black,(*a,low-.22),(*b,low-.22),(*b,low),(*a,low))
 # Sample distance from the whole eave on a regular grid, including concave corners.
 a,b,c,d=surface.bounds
 xx,yy=np.meshgrid(np.arange(a,c+1.05,1.05),np.arange(b,d+1.05,1.05))
 cells=sh.intersection(surface,sh.box(xx.ravel(),yy.ravel(),xx.ravel()+1.05,yy.ravel()+1.05))
 tris=sh.get_parts(sh.constrained_delaunay_triangles(cells[~sh.is_empty(cells)]))
 xyz=sh.get_coordinates(tris).reshape(-1,4,2)[:,:3,:]
 heights=low+np.minimum(2.7,.49*sh.distance(sh.points(xyz),surface.boundary))
 for vs,zz in zip(xyz,heights):
  triangle(0x3b3c42,*[(pt[0],pt[1],z) for pt,z in zip(vs,zz)])
 return h
visits=[]
targets={'근정전':(1,73,2.45,10.4,49),'경회루':(29,52,6,9,58),'흥례문':(4,36,2.3,7,56),'근정문':(-4,36,2.6,7,58),'수정전':(9,34,2.1,5,57),'강녕전':(-5,29,7,5,68),'인정전':(-10,54,3.2,10.8,65),'돈화문':(8,40,3.2,7,56),'명정전':(5,37,3.7,6.4,58),'중화전':(8,44,3,6.5,56),'영휘원 정자각':(-13,21,4,4.5,59),'숭정전':(3,37,5.2,6.4,64)}
summary=[]
for key,group in groupby(rows,lambda r:r['key']):
 parts=[]
 for site in group:
  name=site['name'];high=name in featured;pavilion=name=='경회루'
  if name in ['명정전','홍화문']:site['u']=[-v for v in site['u']]
  if name=='숭정전':site['en']='Sungjeongjeon Hall'
  triangles=bytearray()
  method='gallery' if site['fill']<.84 and not high else 'hall'
  top=bend() if method=='gallery' else build_hall()
  site.update(roof=method,tiers=1+int(name in double),model_top=round(top,2))
  u,v=site['u'];x,y=site['center']
  array=np.frombuffer(triangles,dtype=[('paint','<u4'),('p','<f4',(3,3))])
  q=array['p'];normal=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);valid=np.linalg.norm(normal,axis=1)>.00001
  # Give upward facing normals to both sides of irregular roof panels.
  if method=='gallery':
   rev=(normal[:,2]<0)&(array['paint']==0x3b3c42)
   q[rev]=q[rev,::-1]
  X=q[:,:,0].copy();Y=q[:,:,1].copy()
  q[:,:,0]=x+X*u-Y*v;q[:,:,1]=y+X*v+Y*u
  data=array[valid].tobytes()
  site['triangles']=len(data)//40
  bounds=Polygon(site['outline']).bounds
  parts.append(struct.pack('<ii6f',site['index'],site['triangles'],x,y,top,site['height'],bounds[0],bounds[1])+data)
  if name in targets:
   dx,dy,z,t,angle=targets[name]
   visits.append(dict(name=name,title=site['en'] or name,key=key,index=site['index'],eye=[round(x+dx*u-dy*v,3),round(y+dx*v+dy*u,3),z],aim=[round(x,3),round(y,3),t],angle=angle))
 raw=struct.pack('<ii',0x47574731,len(parts))+b''.join(parts)
 print(key,len(parts),len(raw)//40,'triangles')
 (dest/(key+'.bin')).write_bytes(raw)
 summary.append(dict(key=key,count=len(parts),sha256=hashlib.sha256(raw).hexdigest()))
visits.sort(key=lambda v:list(targets).index(v['name']))
assert len(visits)==12
with (root/'Source/Seoul/Private/MetroPalaceViews.inl').open('w') as out:
 for row in visits:
  print(' {TEXT("'+row['title'].split(';')[0]+'"),'+','.join(map(str,[*map(int,row['key'].split('_')),row['index'],*row['eye'],*row['aim'],row['angle']]))+'},',file=out)
(src/'Models.json').write_text(json.dumps(dict(sites=rows,tiles=summary,views=visits),ensure_ascii=False,separators=(',',':')))
print(Counter(r['roof'] for r in rows),sum(r['triangles'] for r in rows))
# Collision and stair paths are compiled in the same coordinates as the modeled stonework.
with (root/'Source/Seoul/Private/MetroPalaceGround.inl').open('w') as out:
 for r in rows:
  name=r['name']
  if name not in (big-{'경회루'})|{'근정문','흥례문'}:continue
  offset=Polygon(r['outline']).bounds
  fields=[*map(int,r['key'].split('_')),r['index'],2 if name in main else (0 if name.endswith('문') else 1),*r['center'],*r['u'],r['width']/2,r['depth']/2,(offset[0]+offset[2])/2,(offset[1]+offset[3])/2]
  print(' {'+','.join(map(str,fields))+'},',file=out)

"""Street-facing envelope on OSM 691173601 and displays on Yanghwa-ro.
Overall heights and offsets estimated from street photos. Panel sizes in metres."""
for k in range(3):mat('Media%d'%k,'ffffff',.31,.045,2.35,'Media%d.png'%k)
mat('CafePrint','ffffff',.44,.02,.95,'Media0.png')
mat('BlueBlack','334353',.055,.36,.077)
mat('Lip','c23333',.41,.23,.23)
def opposite151():
 global group
 group='Yanghwa151'
 x=-19.83; y=-40.74; z=elev(x,y)+.13
 exec((root/'Tools/flagship.py').read_text(),globals())
 group='Yanghwa151'
 for side in (-1,1):
  for j in range(23):
   box('Limestone',x+side*7.37,y+.014,z+4.33+j*.7,1.44,.595,.694)
  for a in [x+side*6.61,x+side*8.07]:box('Satin',a,y+.23,z+4.33,.038,.12,16.1)
 for j in range(11):
  a=x-6+j*1.2
  for i in range(9):
   h=z+4.33+i*1.78
   box('BlueBlack' if i<7 else 'Curtain',a,y+.068,h,1.19,.15,1.771)
   box('Steel',a-.599,y+.152,h,.032,.07,1.78)
   box('Steel',a,y+.155,h,1.192,.044,.044)
   if (i in [3,4] and j in [2,3,4]) or (i==5 and j in [8,9]):
    u,v,U,V=uv(6)
    u0=(j-2)/3 if i<5 else (j-8)/2;w=1/3 if i<5 else .5
    t=.5 if i==3 else 0
    wall('Office',(a+.567,y+.158),(a-.567,y+.158),h+.05,h+1.73,(u+(U-u)*u0,v+t*(V-v),u+(U-u)*(u0+w),v+(t+.5)*(V-v)))
    wall('ShopGlass',(a+.567,y+.169),(a-.567,y+.169),h+.05,h+1.73)
   if i==7:box('Steel',a,y+.16,h+.18,1.2,.27,.34)
 for j in range(13):
  a=-41.56-1.78*j
  for i in range(9):
   h=z+4.33+i*1.78
   box('Curtain' if j<10 else 'Stone',-11.433,a,h,.16,1.766,1.766)
  box('Steel',-11.33,a-.888,z+4.3,.068,.051,16.1)
  box('Limestone',-11.39,a,z-.87,.19,1.762,5.18)
  if j<5:box('Porcelain151',-11.24,a,z-.87,.17,1.765,5.29)
 for h,w,key in [(5.02,10.43,'hana'),(6.38,13.74,'clinic')]:
  box('Steel',x,y+.264,z+h-.051,w+.093,.303,1.061)
  mark(key,(x+w*.5,y+.422),(x-w*.5,y+.422),z+h,.955,'CafePrint')
 for j in range(4):
  xj=x-6.15+4.1*j
  light(xj,-39.63,z+3.29,58,'fff1ea',.66,6)
 box('Lip',x,y-.16,z+20.35,16.32,1.32,1.69)
 box('Steel',x,y-.57,z+21.78,13.52,1.82,15.4)
 for j in range(8):
  a=x-6.44+1.84*j
  box('Steel',a,y-1.6,z+20.2,.15,.28,16.91)
  rod('Steel',(a,y-1.69,z+33),(a,y-8,z+20.3),.102,8)
 box('Frame',x,y-.51,z+37.15,13.88,2.26,.18)
 group='Vega151'
 mark('Vega',(x+6.55,y+.407),(x-6.55,y+.407),z+22.06,14.9,'Media0')
 group='H1Screen'
 z=elev(12,-40)+.15+9.96
 box('Frame',7.2,-39.41,z-.17,12.08,.47,19.34)
 mark('H1',(13.10,-39.166),(1.30,-39.166),z,19,'Media0')
opposite151()
# Flexible reflective delineators between the two marked centre lines.
group='CentrePosts'
for j in range(34):
 x=-38.25+2.5*j;y=-14.325;z=elev(x,y)
 rod('Rubber',(x,y,z-.03),(x,y,z+.052),.122,12)
 rod('Frame',(x,y,z+.05),(x,y,z+.958),.066,12,.052)
 for t in (.29,.61,.804):
  rod('Yellow',(x,y,z+t),(x,y,z+t+.094),.069,12)

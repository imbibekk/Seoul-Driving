# Original station lettering, overhead pattern and municipal information panels.
W,H=2048,2048
def label(name,x,y,w,h,bg):
 tile(name,x,y,w,h,bg)
 u,v,U,V=tiles[name];tiles[name]=u+.001,v+.001,U-.001,V-.001
im=Image.new('RGB',(W,H),'#22232b');d=ImageDraw.Draw(im)
label('transit8',0,0,2048,331,'#282934')
for j,(name,code,c) in enumerate([('2호선','239','#258044'),('경의중앙','K314','#54afa9'),('공항철도','A03','#3462ad')]):
 x=63+202*j
 d.ellipse((x,71,x+186,257),fill=c,outline='#ced7df',width=4)
 text(code,x+13,105,160,52,'#ffffff',4);text(name,x+9,159,168,58,'#fffefd',6)
text('홍대입구',709,43,534,247,'#fcfbfd',5)
text('Hongik Univ.',1275,66,495,118,'#fcfbfd',5)
text('弘益大学  ホンデイック',1263,194,533,76,'#faf9fd',4)
text('8',1860,39,124,161,'#fdb93e')
text('출입구',1854,203,135,42,'#ffc441');text('Entrance',1856,247,130,30,'#f9e9d9')
label('dots8',0,340,2048,820,'#d1d36e')
import math
for i in range(24):
 for j in range(10):
  v=(i*3+j*7)%9
  color=['#317467','#235951','#43786a','#dedd9e','#80a499','#496948','#507066','#464d51','#648973'][v]
  x=i*85+45;y=j*81+384
  if (i-1.4*j)%13>10:continue
  d.ellipse((x-39,y-39,x+39,y+39),fill=color)
label('wave8',0,1170,1460,490,'#e8eadf')
for j,c in enumerate(['#82bd62','#2d95b4','#295b86','#163b62']):
 y0=1215+j*83
 d.polygon([(i,y0+int(64*math.sin(.005*i+2+j*.46))) for i in range(1460)]+[(1459,1659),(0,1659)],fill=c)
text('서울의 오늘, 홍대의 밤',71,1401,802,122,'white',6)
text('HONGDAE    •    MAPO-GU    /    SEOUL',84,1532,689,60,'white',4)
for j in range(5):d.ellipse((998+76*j,1444-31*j,1036+76*j,1482-31*j),fill='#c8eae2')
label('watch8',1470,1170,568,730,'#eae5d6')
rect(1484,1185,540,103,'#fcc93a')
text('안전 안내',1511,1195,483,88,'#161a22')
d.polygon([(1750,1307),(1580,1582),(1920,1582)],fill='#f6c041',outline='#242526',width=13)
text('!',1691,1388,117,172,'#343334',8)
text('계단 주의',1488,1610,523,117,'#282b2f')
text('Watch your step',1492,1741,511,70,'#282b2f',5)
text('서울교통공사',1492,1835,511,36,'#354b74')
label('line8',0,1671,1458,366,'#ebe7db')
text('홍대입구역   |   열차 이용 안내',34,1682,850,84,'#162439',6)
for i,c in enumerate(['#297944','#53a8a2','#235f98']):
 rect(32,1811+i*87,1390,15,c)
 for j in range(9):
  x=61+166*j
  d.ellipse((x,1799+i*87,x+36,1835+i*87),fill='#ffffff',outline=c,width=7)
text('2호선  •  경의중앙선  •  공항철도',927,1691,484,53,'#37494a')
im.save(out/'entrance8.png')

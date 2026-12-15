# Original multilingual signage. Coordinates are local to the second atlas.
im=Image.new('RGB',(W,H),'#111926');d=ImageDraw.Draw(im)
def label(name,x,y,w,h,bg):
 tile(name,x,y,w,h,bg)
 u,v,U,V=tiles[name];tiles[name]=u+.001,v+.0006,U-.001,V-.0006
label('transit9',0,0,2048,284,'#20212a')
for j,(name,code,c) in enumerate([('2호선','239','#2b9450'),('경의중앙','K314','#3caea9'),('공항철도','A03','#2266b1')]):
 x=26+161*j
 d.ellipse((x,64,x+152,216),fill=c,outline='#cadbd9',width=4)
 text(name,x+12,91,128,43,'white',5);text(code,x+12,137,128,56,'white',6)
text('홍대입구',558,39,593,206,'#f3f4f8',6)
text('Hongik Univ.',1184,26,541,137,'#f4f4f4',5)
text('弘大入口  ホンデイック',1178,162,557,82,'#f4f4f4',3)
text('9',1838,8,157,170,'#ffb82f')
text('출입구',1839,174,151,55,'#ffb82f');text('Entrance',1826,227,176,42,'#fff5df')
label('avenue',0,284,1232,335,'#113d99')
d.polygon([(10,295),(1127,295),(1218,447),(1127,608),(10,608)],outline='#f4f7ff',width=10)
text('양화로',220,311,652,112);text('Yanghwa-ro',213,433,670,87)
text('152',42,386,185,105);text('156',885,380,230,109)
text('杨花路     |     ヤンファロ',240,531,616,67,'#fcfcff',4)
label('info',1232,284,320,335,'#333947')
d.ellipse((1301,339,1481,519),outline='#e9efef',width=8);text('i',1312,333,158,172)
text('관광 안내',1255,526,271,75)
label('lift',1552,284,496,335,'#23335a')
text('↗',1668,297,240,145);text('엘리베이터',1578,453,443,84);text('ELEVATOR    •    8',1590,539,422,57)
label('shoopen',0,619,1280,249,'#261c21')
text('S H O O P E N',24,631,1231,222,'#fffcef',7)
label('open',1280,619,768,249,'#15181a')
text('24',1294,627,266,220);text('HOURS',1570,635,416,80);text('OPEN',1566,713,450,141,'#ffbf27')
label('palais',0,868,1280,252,'#26303c')
text('LG   PALAIS',12,893,1252,187,'#fff6e9',5)
label('busstop',1280,868,768,252,'#1a3b77')
text('홍대입구역',1299,871,712,145);text('Hongik Univ. Station',1293,1010,732,88,'#d0ebfd')
for i,(bg,fg,main,sub) in enumerate([
 ('#24345b','white','외국어학원','LANGUAGE   SCHOOL    7F'),('#f7d140','#b31526','1층 약국','PHARMACY    1F'),
 ('#223249','white','세무 사무소','TAX   SERVICES    6F'),('#14766c','white','법무 사무소','LEGAL    OFFICE    9F'),
 ('#b02543','#fff8af','건강 클리닉','HEALTH   CLINIC    3F'),('#fad049','#2e251c','팰리스부동산','LG   PALAIS    1F'),
 ('#27285a','#ffd14a','푸드코트','FOOD    COURT    B1'),('#31353f','white','LG 팰리스','156    YANGHWA-RO')]):
 x=i%2*1024;y=1120+i//2*205
 label('ring'+str(i),x,y,1024,205,bg)
 text(main,x+34,y+13,956,124,fg);text(sub,x+35,y+140,952,59,fg,4)
# Two original panels for Hongdae, drawn in a local music-poster style.
label('echo',0,1940,1024,2156,'#181427')
import math
for y in range(2156):
 q=y/2156
 d.line((0,1940+y,1023,1940+y),fill=(int(15+61*q),int(22+14*q),int(54+85*q)))
for i in range(32):
 q=i/31;a=33+i*12
 c=(int(248-109*q),int(85+126*q),int(156+95*q))
 d.ellipse((-96+a,2390+i*22,1360-a,3750-i*16),outline=c,width=10)
text('서울의 밤',54,2010,915,213,'#fff0cc',7)
text('SEOUL   AFTER   DARK',36,2244,952,94,'#b4f1f5')
text('홍대',73,2712,880,393,'#ffdbde')
text('LIVE',74,3076,875,373,'#fcf5e1')
text('NIGHT  SESSIONS',53,3755,918,115,'#94f8f3')
text('FRI   —   SAT     /     23 : 00',69,3909,889,79,'#e2c6ff',4)
label('posterB',1024,1940,1024,2156,'#ec533b')
for j in range(25):
 r=724-j*26
 d.ellipse((1551-r,2977-r,1551+r,2977+r),outline='#eeb576' if j%2 else '#ff8560',width=11)
text('밤의',1070,2436,932,469);text('소리',1070,2889,932,469)
text('HONGDAE',1070,1989,932,171,'#fff1dc')
text('SOUND  WALK',1062,3720,943,166)
text('SEOUL    •    MAPO-GU',1062,3918,944,89)
im.save(out/'station.png')
H=2048
im=Image.new('RGB',(2048,2048),'#171a20');d=ImageDraw.Draw(im)
label('dash271',0,498,2048,503,'#11191e')
text('271',27,518,1122,456,'white',10)
rect(1183,535,403,430,'#0e6db8')
d.ellipse((1316,565,1390,639),fill='white')
d.arc((1236,690,1456,910),-5,252,fill='white',width=31)
d.line([(1356,659),(1374,782),(1478,782),(1522,881),(1560,868)],fill='white',width=37)
d.line([(1370,705),(1460,705)],fill='white',width=29)
rect(1616,535,396,430,'#115aa6')
text('저상',1619,536,388,219)
text('버스',1619,745,388,210)
label('stop',0,1001,2048,218,'#163959')
text('홍대입구역',20,1009,872,189);text('Hongik Univ. Station',920,1027,1100,159)
label('routes',0,1219,1024,829,'#164f81')
text('BUS',29,1231,229,119);text('홍대입구역',291,1225,722,139)
for i,n in enumerate(['271','273','602','603','604','760','5712','5714','6712','6716','7016','7711']):
 x=22+i%3*330;y=1382+i//3*162
 rect(x,y,314,146,'#1b4fbe' if i<6 else '#27834d')
 text(n,x+12,y+7,289,130)
from route271_art import route_art
route_art(tiles,im,d,text,rect,label,out)

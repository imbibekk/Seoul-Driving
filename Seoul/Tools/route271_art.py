"""Original destination matrix, stop identifiers and civic notices."""
def route_art(tiles,im,d,text,rect,label,out):
 # This area of the 2048-square transit sheet was unused.
 label('fleet271',1024,1220,509,160,'#161d22')
 text('271',1040,1227,208,148,'white',8)
 text('경 성 여 객',1256,1243,261,59)
 text('SEOUL',1256,1306,261,50)
 label('line271',1536,1220,512,160,'#16478e')
 text('271',1545,1224,213,148,'white',8)
 text('간선버스',1776,1231,255,68)
 text('B L U E',1776,1303,255,64)
 label('ad271',1024,1381,1024,219,'#f1ede4')
 text('우리 동네',1035,1387,216,105,'#104775',8)
 text('MAPO',1040,1494,205,83,'#6f8b80',6)
 text('홍대 앞 음악 산책',1255,1396,695,120,'#133353',8)
 text('YANGHWA–RO     •     HONGDAE     •     LIVE    20:00',1260,1518,670,49,'#215185')
 for j in range(8):
  h=[17,31,49,34,63,38,21,14][j]
  rect(1944+j*11,1490-h,7,2*h,'#ea6455' if j<4 else '#19679d')
 label('entry271',1024,1603,510,125,'#175cb3')
 text('↑   타는 문     IN',1036,1608,476,113)
 label('leave271',1535,1603,513,125,'#175cb3')
 text('↓   내리는 문    OUT',1540,1608,493,113)
 for i,(stop,way,en) in enumerate([('14-015','동교동삼거리 방면','Donggyo-dong'),('14-016','서교동 방면','Seogyo-dong')]):
  y=1729+i*158
  label('station'+str(i),1024,y,1024,157,'#1c344a')
  rect(1034,y+9,225,137,'#15619f')
  text(stop,1039,y+15,218,116,'white',7)
  text('홍대입구역',1272,y+9,355,79)
  text('Hongik Univ. Station',1271,y+90,357,55)
  text(way,1646,y+9,383,79,'#ffefb5')
  text(en,1646,y+90,383,56,'#ffe3a3')
 # Rebuild the destination panel with colour groups, and pixel pitch.
 label('busLED',0,0,2048,498,'#04080a')
 text('271',56,54,554,385,'#ff3815',8)
 for x,kr,en in [(630,'면목동','Myeonmok'),(1426,'상암동','Sangam')]:
  text(kr,x,67,547,209,'#fff496',7)
  text(en,x,286,547,124,'#ffe890',6)
 d.polygon([(1177,243),(1240,185),(1240,220),(1350,220),(1350,185),(1412,243),(1350,301),(1350,265),(1240,265),(1240,301)],fill='#ff340e')
 for x in range(0,2048,12):rect(x,0,3,496,'#11171a')
 for y in range(0,496,12):rect(0,y,2048,3,'#11171a')
 im.save(out/'transit.png')

"""Typeset local menu boards, price tickets, album sleeves and display posters."""
W=2048;H=2048
im=Image.new('RGB',(W,H),'#232127');d=ImageDraw.Draw(im)
menus=[
 ('오늘의 추천','홍대 한정','에코백','후드티','12,000','29,000','#253445','#f2d7ae'),
 ('네 컷 사진','셀프 촬영','기본 2장','추가 1장','4,000','2,000','#155590','#f4f4fc'),
 ('오늘의 빵','당일 생산','소금빵','단팥빵','2,800','2,500','#ab4d25','#fff0c0'),
 ('금주의 음반','LP  RECORDS','중고 음반','신보','12,000~','22,000~','#202525','#ecb059'),
 ('마포 분식','포장 가능','떡볶이','어묵 1개','4,500','1,000','#ac2c21','#fff2d7')]
for k,(title,sub,item,other,price,cost,bg,fg) in enumerate(menus):
 x=400*k
 label('stand'+str(k),x,0,400,650,bg)
 d.rounded_rectangle((x+10,10,x+390,640),radius=18,outline=fg,width=4)
 text(title,x+24,37,352,110,fg,8);text(sub,x+26,151,348,56,fg,4)
 rect(x+39,222,322,2,fg)
 for j,(food,val) in enumerate(((item,price),(other,cost))):
  y=243+j*153
  text(food,x+25,y,350,59,fg,7);text('₩ '+val,x+28,y+62,344,60,fg,5)
 text('HONGDAE   •   SEOUL',x+34,558,332,54,fg,7)
 for j,(food,val) in enumerate(((item,price),(other,cost))):
  y=658+j*172
  label('ticket'+str(k*2+j),x,y,400,164,'#fff1ce')
  text(food,x+5,y+9,390,63,'#292117',7)
  text('₩ '+val,x+5,y+74,390,78,bg,8)
 label('splash'+str(k),x,1010,400,432,bg)
 text(item,x+18,1035,364,125,fg,8);text('₩ '+price,x+15,1176,370,98,fg,7)
 rect(x+29,1297,342,3,fg);text(sub,x+25,1314,350,90,fg,5)
for k,(album,bg,fg) in enumerate([('blue hour','#062f54','#ddccaa'),('옥상','#c1564c','#eee099'),('NEON','#27202e','#e66279'),('Sunday','#d1c8a5','#162430'),('한강','#225855','#a1c9b1'),('5:30','#182440','#dd9861'),('sounds','#dad6ce','#162455'),('산책','#882533','#edce9c')]):
 x=k*256;y=1450
 label('album'+str(k),x,y,256,256,bg)
 d.ellipse((x+22,y+15,x+198,y+191),fill=fg)
 for j in range(7):rect(x+28+j*13,y+83+j*11,196-j*12,3+j*2,bg)
 text(album,x+16,y+195,224,46,fg,6)
 x=k*256;y=1712
 label('card'+str(k),x,y,256,320,fg)
 rect(x+11,y+12,234,216,bg)
 d.ellipse((x+125,y+28,x+204,y+107),fill=fg)
 for j in range(9):
  t=38+(9+(j-k)**2*19+j*32)%113
  rect(x+14+25*j,y+226-t,21,t,fg)
  for h in range(t//18):rect(x+18+25*j,y+218-t+18*h,10,6,bg)
 text('마포  /  서울',x+9,y+244,238,48,bg)
im.save(out/'market.png')

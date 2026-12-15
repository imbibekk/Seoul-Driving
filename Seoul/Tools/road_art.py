# Original lettering and vector symbols for the boulevard.
W=2048;H=1024
im=Image.new('RGB',(W,H),'#153452');d=ImageDraw.Draw(im)
for i,(ko,en) in enumerate([('신촌','Sinchon'),('합정역','Hapjeong Stn.')]):
 x=i*1024
 label('direction'+str(i),x,0,1024,512,'#12654e')
 d.rounded_rectangle((x+14,13,x+1009,497),radius=25,outline='#eff5f1',width=9)
 d.ellipse((x+115,140,x+348,307),fill='#134695',outline='white',width=9)
 text('6',x+142,154,177,134)
 text(ko,x+398,54,556,221)
 text(en,x+387,288,564,117,'white',4)
 for j in [x+70,x+948]:
  d.polygon([(j,333),(j-33,394),(j-10,394),(j-10,468),(j+10,468),(j+10,394),(j+33,394)],fill='white')
label('restriction',0,512,864,512,'#104193')
d.rounded_rectangle((13,526,850,1011),radius=15,outline='white',width=7)
d.rounded_rectangle((289,549,565,666),radius=27,fill='white')
rect(310,565,234,47,'#15489b')
for x in (325,525):
 d.ellipse((x-13,626,x+13,652),fill='#15489b')
 rect(x-16,655,32,22,'white')
text('양화로 전일제',155,688,550,106)
text('중앙차로 버스전용',41,808,780,138)
for x in (94,766):d.polygon([(x,970),(x-36,906),(x-13,906),(x-13,816),(x+13,816),(x+13,906),(x+36,906)],fill='white')
for i,(k,e) in enumerate([('홍대입구역사거리','Hongik Univ. Stn. Intersection'),('양화로','Yanghwa-ro')]):
 label('streetName'+str(i),864,512+i*256,1184,256,'#125099')
 d.rounded_rectangle((878,523+i*256,2035,756+i*256),radius=11,outline='white',width=6)
 text(k,941,530+i*256,1034,130);text(e,942,663+i*256,1031,74,'#f3f4ff',4)
im.save(out/'Directions.png')

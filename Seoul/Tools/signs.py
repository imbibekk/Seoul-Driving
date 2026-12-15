"""Typeset original signs in a single atlas. The generated pixels are included."""
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
from functools import lru_cache
out=Path(__file__).resolve().parents[1]/'Content/Seoul/Data'
W=2048; H=4096
im=Image.new('RGB',(W,H),'#182330')
d=ImageDraw.Draw(im); tiles={}
def rect(x,y,w,h,fill):d.rectangle((x,y,x+w-1,y+h-1),fill=fill)
@lru_cache(None)
def font(size,index):
 return ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',size,index=index)
def text(msg,x,y,w,h,color='white',bold=6):
 n=int(h)
 while n>8:
  f=font(n,bold);a,b,c,e=d.textbbox((0,0),msg,font=f)
  if c-a<w and e-b<h:break
  n-=2
 d.text((x+(w-c-a)/2,y+(h-b-e)/2),msg,font=f,fill=color)
def tile(name,x,y,w,h,color):
 tiles[name]=(x/W,y/H,(x+w)/W,(y+h)/H);rect(x,y,w,h,color)
tile('exit',0,0,2048,384,'#152327')
rect(0,0,2048,24,'#25b953')
rect(0,24,136,360,'#ffce1b')
text('M',4,87,128,126,'#151c23');text('지하철',0,220,136,56,'#151c23');text('Subway',0,276,136,42,'#151c23')
d.ellipse((196,94,420,318),fill='#21ad4d');text('239',209,122,195,155)
text('홍대입구',458,25,584,205)
text('Hongik Univ.',454,225,600,127)
text('弘大入口',1147,55,438,141)
text('ホンデイック',1147,224,434,84)
rect(1664,24,6,360,'#576067')
d.ellipse((1712,49,2025,362),fill='#ffd235')
text('9',1720,54,294,306,'#15171b')
tile('road',0,384,1024,256,'#12469b')
d.rounded_rectangle((8,392,1016,632),30,outline='white',width=6)
text('양화로',20,399,700,124);text('Yanghwa-ro',20,514,700,102);text('156',732,436,243,150,'#ffeead')
tile('red',1024,384,1024,256,'#b71832')
text('홍대 레드로드',1032,400,995,125);text('HONGDAE   RED   ROAD',1035,530,986,75)
signs=[
('LG  팰리스','LG PALACE   •   156 YANGHWA-RO','#263642','white'),
('K F C','CHICKEN   &   BURGERS','#ba1524','white'),
('ABC–MART','GRAND  STAGE','#ffcb20','#c51821'),
('하나은행','HANA BANK','#006c68','white'),
('HOLLYS','COFFEE    |    2F','#6e1524','white'),
('BUTTER','STUDIO   •   B1','#f7bd21','#111521'),
('C G V','HONGDAE    4F','#281b28','#fb4939'),
('파라다이스텔','PARADISE TEL','#2c4357','white'),
('홍대역  약국','PHARMACY   +','#f7f4e5','#b81419'),
('스튜디오  하루','SELF  PHOTO   3F','#14223a','#ffe7ca'),
('노래연습장','MUSIC   ROOM','#3b0d56','#ff75d4'),
('김밥과 라면','연중무휴    ·    24시','#8c2423','#f7e3b8'),
('홍대안경','EYEWEAR  •  2F','#1c4663','white'),
('홍익피부과','DERMATOLOGY    5F','#f7ede4','#283f4b'),
('카페  여름','COFFEE    ROASTERS','#21282a','#e7d7c6'),
('동교동  부동산','02  •  333  •  0156','#113858','#fff38a')]
for i,(main,sub,bg,fg) in enumerate(signs):
 x=i%2*1024;y=640+i//2*256
 tile(str(i),x,y,1024,256,bg)
 text(main,x+18,y+4,988,171,fg);text(sub,x+28,y+177,968,64,fg,3)
for i,(s,bg,fg) in enumerate([('약국','#fff8e6','#ce0f28'),('노래방','#321241','#ff5db6'),('사진관','#232536','#fce8c7'),('안경','#113576','#f5fbff'),('부동산','#ffb51e','#141820'),('치과','#f9ffee','#115575'),('피부과','#fffbee','#a72b32'),('카페','#252523','#ffedcf')]):
 x=i*256;tile('v'+str(i),x,2688,256,896,bg)
 for j,c in enumerate(s):text(c,x+8,2700+870*j//len(s),240,870//len(s),fg)
tile('plate',512,3584,1024,256,'#c4c8c4');text('327 가  0724',523,3595,1002,234,'#1a2225')
tile('bus',512,3840,1024,256,'#151922');text('271     홍대입구역',520,3850,1008,232,'#ffb340')
# Compact copy of the bilingual sign in the remaining atlas space.
tile('exit8',1536,3584,512,96,'#152327')
rect(1536,3584,512,7,'#25b953');text('239',1536,3604,77,55,'#4ade80')
text('홍대입구',1615,3592,301,49);text('Hongik Univ.',1615,3641,301,34)
d.ellipse((1947,3594,2027,3674),fill='#ffd235');text('8',1948,3593,78,79,'#15171b')
im.save(out/'lettering.png')
exec((out.parents[2]/'Tools/station8_art.py').read_text())
W,H=2048,4096
exec((out.parents[2]/'Tools/architecture_signs.py').read_text())
exec((out.parents[2]/'Tools/redroad_signs.py').read_text())
exec((out.parents[2]/'Tools/market_print.py').read_text())
exec((out.parents[2]/'Tools/road_art.py').read_text())
exec((out.parents[2]/'Tools/palace_print.py').read_text())
exec((out.parents[2]/'Tools/media_art.py').read_text())
